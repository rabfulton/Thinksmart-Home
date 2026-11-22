#include "calls.h"
#include "deviceconfig.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QUuid>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QHostAddress>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <sys/prctl.h>
#include <csignal>

namespace {
bool tailnetAddress(const QString &value){bool ok=false;quint32 ip=QHostAddress(value).toIPv4Address(&ok);return ok&&(ip&0xffc00000u)==0x64400000u;}
bool save(const QString &path,const QByteArray &bytes){QSaveFile f(path);if(!f.open(QIODevice::WriteOnly))return false;f.setPermissions(QFile::ReadOwner|QFile::WriteOwner);return f.write(bytes)==bytes.size()&&f.commit();}
}
CallsClient::CallsClient(QObject *parent):QObject(parent){
    m_enabled=DeviceConfig::enabled("calls");
    m_runtime=qEnvironmentVariable("XDG_RUNTIME_DIR","/run/thinksmart-ui")+"/calls";
    if(!m_enabled)return;
    m_state="offline";m_status="Configure a calling peer";
    load();
    // Camera udev probing may finish after the dashboard starts. One bounded
    // boot-time refresh, then view entry refreshes; no permanent discovery poll.
    QTimer::singleShot(30000,this,[this](){emit changed();});
    m_process.setChildProcessModifier([](){prctl(PR_SET_PDEATHSIG,SIGTERM);});
    // SIP diagnostics may contain user identities. No persistent call logging.
    connect(&m_process,&QProcess::readyReadStandardOutput,this,[this](){m_process.readAllStandardOutput();});
    connect(&m_process,&QProcess::readyReadStandardError,this,[this](){m_process.readAllStandardError();});
    connect(&m_process,&QProcess::errorOccurred,this,[this](){if(m_reconfiguring)return;m_connectTimer.stop();m_ready=false;finish("Calling backend is unavailable");});
    connect(&m_process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](){if(m_reconfiguring)return;m_ready=false;m_connectTimer.stop();m_socket.abort();finish("Calling backend stopped; restart the dashboard to reconnect");});
    m_connectTimer.setInterval(100);
    connect(&m_connectTimer,&QTimer::timeout,this,[this](){
        if(++m_attempts>100){m_connectTimer.stop();m_process.terminate();finish("Calling backend connection timed out");return;}
        if(m_socket.state()==QAbstractSocket::UnconnectedState)m_socket.connectToHost(QHostAddress::LocalHost,4444);
    });
    connect(&m_socket,&QTcpSocket::connected,this,[this](){m_connectTimer.stop();m_ready=true;setState("ready","Ready for calls");});
    connect(&m_socket,&QTcpSocket::readyRead,this,&CallsClient::read);
    connect(&m_socket,&QTcpSocket::disconnected,this,[this](){if(m_reconfiguring)return;m_ready=false;if(m_process.state()!=QProcess::NotRunning)m_process.terminate();finish("Calling connection closed");});
    m_endTimer.setInterval(100);
    connect(&m_endTimer,&QTimer::timeout,this,[this](){
        if(m_process.state()==QProcess::NotRunning){
            m_endTimer.stop();m_reconfiguring=false;completeFinish(m_finishStatus);
#ifdef THINKSMART_CALLS_TESTING
            if(qEnvironmentVariableIntValue("THINKSMART_CALLS_TEST_MANUAL"))return;
#endif
            QTimer::singleShot(0,this,&CallsClient::start);return;
        }
        if(++m_endAttempts==70){m_endTimer.setInterval(1000);setState("ending","Waiting for call audio to close…");}
    });
    m_configTimer.setInterval(100);
    connect(&m_configTimer,&QTimer::timeout,this,[this](){
        // The root path unit acknowledges the exact bytes it validated. Never
        // listen with contacts that disagree with the network allowlist.
        if(firewallMatches()&&m_process.state()==QProcess::NotRunning){
            m_configTimer.stop();m_reconfiguring=false;load();m_settingsProblem.clear();
            setState("offline",m_peers.isEmpty()?"Add a contact to get started":"Applying call settings…");
#ifdef THINKSMART_CALLS_TESTING
            if(qEnvironmentVariableIntValue("THINKSMART_CALLS_TEST_MANUAL"))return;
#endif
            start();return;
        }
        ++m_configAttempts;
        if(m_configAttempts==10||m_configAttempts==30){
            // systemd.path can coalesce a rename while its previous oneshot is
            // exiting. Re-notify it at most twice during this pending operation.
            // Never overwrite an intervening SSH/user edit.
            QFile current(configPath());
            if(!current.open(QIODevice::ReadOnly)||current.size()>16384||current.readAll()!=m_expectedConfig){
                m_configTimer.stop();m_settingsProblem="Call settings changed elsewhere. Reopen the editor and try again.";setState("offline","Call settings need attention");return;
            }
            if(!firewallMatches())save(configPath(),m_expectedConfig);
        }
        if(m_configAttempts>=70){m_configTimer.stop();m_settingsProblem="Settings saved, but the peer firewall could not be updated. Try Save again or restart Calls after checking its installation.";setState("offline","Call settings need attention");}
    });
    m_callTimeout.setSingleShot(true);
    connect(&m_callTimeout,&QTimer::timeout,this,[this](){send("hangup",m_callId);finish("Call was not answered");});
#ifdef THINKSMART_CALLS_TESTING
    if(qEnvironmentVariableIntValue("THINKSMART_CALLS_TEST_MANUAL"))return;
#endif
    QTimer::singleShot(0,this,&CallsClient::start);
}
CallsClient::~CallsClient(){m_connectTimer.stop();m_callTimeout.stop();m_socket.disconnect(this);m_process.disconnect(this);if(m_process.state()!=QProcess::NotRunning){m_process.terminate();if(!m_process.waitForFinished(700)){m_process.kill();m_process.waitForFinished(700);}}QFile::remove(framePath());QFile::remove(previewPath());}
QString CallsClient::configPath()const{return qEnvironmentVariable("THINKSMART_CALLS_CONFIG",QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)+"/calls.json");}
bool CallsClient::load(){
    m_peers.clear();m_allowedUris.clear();m_localAddress.clear();
    QFile file(configPath());
    if(!file.open(QIODevice::ReadOnly)||file.size()>16384)return false;
    auto object=QJsonDocument::fromJson(file.readAll()).object();m_localAddress=object.value("localAddress").toString();
    if(!tailnetAddress(m_localAddress)){m_status="Calls need this device’s Tailscale IPv4 address";return false;}
    m_ringtone=object.value("ringtone").toString("soft");if(!QStringList{"soft","classic","chime","silent"}.contains(m_ringtone))m_ringtone="soft";
    m_resolution=object.value("resolution").toString("1024x768");if(!QStringList{"640x480","1024x768","1280x960"}.contains(m_resolution))m_resolution="1024x768";
    const auto peers=object.value("peers").toArray();
    if(!object.value("peers").isArray()||peers.size()>16)return false;
    QSet<QString> ids,addresses;QVariantList parsed;QSet<QString> allowed;
    for(const auto &value:peers){auto p=value.toObject();QString id=p.value("id").toString(),address=p.value("address").toString(),name=p.value("name").toString().trimmed();
        if(id.isEmpty()||id.size()>64||ids.contains(id)||name.isEmpty()||name.size()>80||!tailnetAddress(address)||addresses.contains(address)||address==m_localAddress){m_status="Invalid saved calling peer";return false;}
        const auto portValue=p.value("port");const int port=portValue.isUndefined()?5060:portValue.toInt(-1);
        if(port<1||port>65535||(!portValue.isUndefined()&&(!portValue.isDouble()||portValue.toDouble()!=port))){m_status="Invalid saved calling port";return false;}
        // A phone's account identity can retain the default SIP port even when
        // its actual listening transport uses the saved destination port.
        ids.insert(id);addresses.insert(address);QString uri="sip:thinksmart@"+address+":"+QString::number(port);allowed.insert(uri);allowed.insert("sip:thinksmart@"+address);allowed.insert("sip:thinksmart@"+address+":5060");
        parsed.append(QVariantMap{{"id",id},{"name",name},{"address",address},{"port",port},{"uri",uri}});
    }
    m_peers=parsed;m_allowedUris=allowed;return true;
}
bool CallsClient::firewallMatches()const{
    QString path="/run/thinksmart-calls-firewall.ready";
#ifdef THINKSMART_CALLS_TESTING
    path=qEnvironmentVariable("THINKSMART_CALLS_TEST_FIREWALL",path);
#endif
    QFileInfo info(path);if(!info.exists())return false;
#ifndef THINKSMART_CALLS_TESTING
    if(info.ownerId()!=0)return false;
#endif
    QFile marker(path),config(configPath());if(!marker.open(QIODevice::ReadOnly)||marker.size()>1024||!config.open(QIODevice::ReadOnly)||config.size()>16384)return false;
    const auto bytes=config.readAll();if(!m_expectedConfig.isEmpty()&&bytes!=m_expectedConfig)return false;
    return QJsonDocument::fromJson(marker.readAll()).object().value("configSha256").toString().toLatin1()==QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex();
}
void CallsClient::stopBackend(){
    setPreviewActive(false);QFile::remove(previewPath());
    m_ready=false;m_connectTimer.stop();m_callTimeout.stop();m_pending.clear();m_input.clear();m_socket.abort();
    if(m_process.state()!=QProcess::NotRunning){m_process.terminate();QTimer::singleShot(1000,this,[this](){if(m_reconfiguring&&m_process.state()!=QProcess::NotRunning)m_process.kill();});}
    QFile::remove(framePath());
}
bool CallsClient::saveConfiguration(QJsonObject object){
    if(!m_enabled||busy()||saving())return false;
    if(!tailnetAddress(object.value("localAddress").toString())){m_settingsProblem="Configure this device’s Tailscale address first.";emit changed();return false;}
    const auto bytes=QJsonDocument(object).toJson();
    if(!save(configPath(),bytes)){m_settingsProblem="Could not save call settings.";emit changed();return false;}
    m_expectedConfig=bytes;m_reconfiguring=true;stopBackend();m_configAttempts=0;m_settingsProblem.clear();m_configTimer.start();setState("offline","Updating call settings…");return true;
}
bool CallsClient::saveContact(const QString &id,const QString &name,const QString &address,int port){
    if(!m_enabled||busy()||saving())return false;
    QFile file(configPath());if(!file.open(QIODevice::ReadOnly)||file.size()>16384)return false;auto object=QJsonDocument::fromJson(file.readAll()).object();
    auto peers=object.value("peers").toArray();const auto label=name.trimmed(),ip=address.trimmed();
    auto fail=[this](const QString &message){m_settingsProblem=message;emit changed();return false;};
    if(label.isEmpty()||label.size()>80)return fail("Enter a contact name (up to 80 characters).");
    if(!tailnetAddress(ip)||ip==m_localAddress)return fail("Use the other device’s Tailscale IPv4 address (100.x.x.x).");
    if(port<1||port>65535)return fail("Enter a SIP port from 1 to 65535 (normally 5060).");
    int found=-1;for(int i=0;i<peers.size();++i){auto peer=peers[i].toObject();if(peer.value("id").toString()==id&&!id.isEmpty())found=i;else if(peer.value("address").toString()==ip)return fail("That device is already in Contacts.");}
    if(!id.isEmpty()&&found<0)return fail("This contact no longer exists.");
    if(found<0&&peers.size()>=16)return fail("Up to 16 contacts can be saved.");
    QJsonObject peer=found>=0?peers[found].toObject():QJsonObject{};peer.insert("id",found>=0?id:QUuid::createUuid().toString(QUuid::WithoutBraces));peer.insert("name",label);peer.insert("address",ip);peer.insert("port",port);
    if(found>=0)peers[found]=peer;else peers.append(peer);object.insert("peers",peers);return saveConfiguration(object);
}
bool CallsClient::removeContact(const QString &id){
    if(!m_enabled||busy()||saving())return false;
    QFile file(configPath());if(!file.open(QIODevice::ReadOnly)||file.size()>16384)return false;auto object=QJsonDocument::fromJson(file.readAll()).object();auto peers=object.value("peers").toArray();
    for(int i=0;i<peers.size();++i)if(peers[i].toObject().value("id").toString()==id){peers.removeAt(i);object.insert("peers",peers);return saveConfiguration(object);}return false;
}
bool CallsClient::configure(const QString &ringtone,const QString &resolution){
    if(!QStringList{"soft","classic","chime","silent"}.contains(ringtone)||!QStringList{"640x480","1024x768","1280x960"}.contains(resolution))return false;
    QFile file(configPath());if(!file.open(QIODevice::ReadOnly)||file.size()>16384)return false;auto object=QJsonDocument::fromJson(file.readAll()).object();object.insert("ringtone",ringtone);object.insert("resolution",resolution);return saveConfiguration(object);
}
bool CallsClient::cameraAvailable()const{
#if defined(THINKSMART_CALLS_TESTING) || defined(THINKSMART_VOICE_TESTING)
    if(qEnvironmentVariableIntValue("THINKSMART_CALLS_TEST_CAMERA"))return true;
#endif
    return QFileInfo::exists("/sys/bus/i2c/drivers/s5kc505a")&&QFileInfo::exists("/usr/lib/aarch64-linux-gnu/gstreamer-1.0/libgstlibcamera.so");
}
bool CallsClient::writeRuntime(){
    if(!QDir().mkpath(m_runtime))return false;QFile::setPermissions(m_runtime,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QFile::remove(framePath());QFile::remove(previewPath());
    QByteArray config=("sip_listen "+m_localAddress+":5060\nsip_transports udp\nnet_interface tailscale0\n"
        "call_max_calls 1\ncall_local_timeout 45\nrtp_ports 40000-40015\nrtp_timeout 20\n"
        "audio_player alsa,thinksmart_voice\naudio_source alsa,plughw:0,1\naudio_alert alsa,thinksmart_voice\n"
        "ausrc_srate 48000\nauplay_srate 48000\nausrc_channels 1\nauplay_channels 1\naudio_txmode poll\n"
        "audio_buffer 40-160\naudio_level no\nvideo_source qtvideo,camera\nvideo_display qtvideo,"+framePath()+"\n"
        "qtvideo_preview "+previewPath()+"\nvideo_size "+m_resolution+"\nvideo_fps 15\nvideo_bitrate "+(m_resolution=="640x480"?"600000":m_resolution=="1280x960"?"2000000":"1200000")+"\nvideo_selfview window\n"
        "videnc_format nv12\n"
        "avcodec_profile_level_id 42e020\n"
        "avcodec_h264enc h264_v4l2m2m\navcodec_h264dec h264_v4l2m2m\n"
        "ctrl_tcp_listen 127.0.0.1:4444\nringback_disabled yes\nstatmode_default off\n"
        "module ctrl_tcp.so\nmodule alsa.so\nmodule opus.so\nmodule g711.so\nmodule auresamp.so\nmodule avcodec.so\nmodule webrtc_aec.so\nmodule qtvideo.so\nmodule_app account.so\nmodule_app menu.so\n").toUtf8();
    const QByteArray account=("<sip:thinksmart@"+m_localAddress+":5060>;regint=0;answermode=manual;audio_codecs=opus/48000/2,PCMU/8000/1;video_codecs=H264;call_transfer=no\n").toUtf8();
    return save(m_runtime+"/config",config)&&save(m_runtime+"/accounts",account);
}
void CallsClient::start(){
    if(!m_enabled||m_reconfiguring)return;
    if(m_peers.isEmpty()){setState("offline","Add a contact to get started");return;}
    if(!firewallMatches()){setState("offline","Install the private calling peer firewall first");return;}
    if(!writeRuntime()){setState("offline","Cannot prepare calling runtime");return;}
    setState("starting","Starting calls…");m_attempts=0;
    m_process.start("/usr/local/libexec/thinksmart-calls/baresip",{"-f",m_runtime});m_connectTimer.start();
}
void CallsClient::setState(const QString &state,const QString &status){m_state=state;m_status=status;if(busy())setPreviewActive(false);emit changed();}
void CallsClient::finish(const QString &status){
    if(m_endTimer.isActive())return;
    // Some ALSA/libcamera teardown paths retain descriptors beyond CALL_CLOSED.
    // Retire the unprivileged backend between human calls, and keep microphone
    // ownership until its actual process exit. Never resume wake against it.
    if(busy()&&m_process.state()!=QProcess::NotRunning){
        m_finishStatus=status;m_reconfiguring=true;m_ready=false;m_endAttempts=0;
        setState("ending","Finishing call…");stopBackend();m_endTimer.setInterval(100);m_endTimer.start();return;
    }
    completeFinish(status);
}
void CallsClient::completeFinish(const QString &status){m_callTimeout.stop();m_pending.clear();m_previewTokens.clear();m_callId.clear();m_peerUri.clear();m_peerName.clear();m_muted=false;m_waitingAnswer=false;m_video=false;QFile::remove(framePath());setState(m_ready?"ready":"offline",status);}
void CallsClient::dial(const QString &id,bool video){
    if(!m_ready||busy()||!m_enabled)return;
    if(video&&!cameraAvailable()){setState("ready","Camera setup is not installed yet; use an audio call");return;}
    for(const auto &value:m_peers){const auto peer=value.toMap();if(peer.value("id").toString()!=id)continue;
        m_peerName=peer.value("name").toString();m_peerUri=peer.value("uri").toString();m_video=video;m_waitingAnswer=false;
        setState("preparing","Preparing call…");m_callTimeout.start(45000);emit audioRequested();return;
    }
}
void CallsClient::answer(bool video){if(!incoming())return;m_video=video&&cameraAvailable();m_waitingAnswer=true;setState("preparing","Answering…");emit audioRequested();}
void CallsClient::audioReady(bool ok){
    if(m_state!="preparing")return;
    if(!ok){send("hangup",m_callId);finish("Microphone is busy; try again");return;}
    if(m_waitingAnswer){send("acceptdir","callid="+m_callId+" audio=sendrecv video="+(m_video?"sendrecv":"inactive"));setState("calling","Connecting…");}
    else {send("dialdir",m_peerUri+" audio=sendrecv video="+(m_video?"sendrecv":"inactive"));setState("calling","Calling "+m_peerName+"…");}
}
void CallsClient::hangup(){if(!busy())return;send("hangup",m_callId);setState("ending","Ending call…");m_callTimeout.start(2500);}
void CallsClient::toggleMute(){if(!connected())return;m_muted=!m_muted;send("mute",m_muted?"yes":"no");emit changed();}
void CallsClient::setPreviewActive(bool active){
    active=active&&m_enabled&&m_ready&&!busy()&&!m_reconfiguring&&cameraAvailable();
    if(active==m_previewActive)return;
    m_previewActive=active;m_previewProblem.clear();
    const auto token=send("qtpreview",active?"start":"stop");if(!token.isEmpty())m_previewTokens.insert(token);
    if(!active)QFile::remove(previewPath());emit previewChanged();
}
QString CallsClient::send(const QString &command,const QString &params){
    if(m_socket.state()!=QAbstractSocket::ConnectedState)return {};
    QString token=QString::number(++m_token);m_pending.insert(token);
    auto payload=QJsonDocument(QJsonObject{{"command",command},{"params",params},{"token",token}}).toJson(QJsonDocument::Compact);
    m_socket.write(QByteArray::number(payload.size())+':'+payload+',');return token;
}
void CallsClient::read(){
    m_input+=m_socket.readAll();
    if(m_input.size()>262144){m_input.clear();m_socket.abort();return;}
    while(!m_input.isEmpty()){
        int colon=m_input.indexOf(':');if(colon<0){if(m_input.size()>6)m_socket.abort();return;}
        bool ok=false;int size=m_input.left(colon).toInt(&ok);
        if(!ok||colon>6||size<2||size>65536){m_socket.abort();return;}
        if(m_input.size()<colon+size+2)return;
        if(m_input[colon+size+1]!=','){m_socket.abort();return;}
        auto object=QJsonDocument::fromJson(m_input.mid(colon+1,size)).object();m_input.remove(0,colon+size+2);receive(object);
    }
}
void CallsClient::receive(const QJsonObject &event){
    if(event.value("response").toBool()){
        const auto token=event.value("token").toString();
        if(!m_pending.remove(token))return;
        if(m_previewTokens.remove(token)){
            if(!event.value("ok").toBool()){m_previewActive=false;m_previewProblem="Open the camera cover, then retry preview.";QFile::remove(previewPath());emit previewChanged();}
            return;
        }
        if(!event.value("ok").toBool()){if(busy()&&m_state!="ending")send("hangup",m_callId);finish("Call command failed; try again");}return;
    }
    if(!event.value("event").toBool())return;
    const QString type=event.value("type").toString(),id=event.value("id").toString(),uri=event.value("peeruri").toString();
    static const QRegularExpression safeId("^[A-Za-z0-9_.@:+-]{1,256}$");
    if(type.startsWith("CALL_")&&!safeId.match(id).hasMatch())return;
    if(type=="CALL_INCOMING"){
        if(m_reconfiguring||!m_allowedUris.contains(uri)||busy()) {send("hangup",id);return;}
        m_peerUri=uri;m_callId=id;
        for(const auto &value:m_peers){auto peer=value.toMap();const auto base="sip:thinksmart@"+peer.value("address").toString();if(uri==peer.value("uri").toString()||uri==base||uri==base+":5060")m_peerName=peer.value("name").toString();}
        setState("ringing",m_peerName+" is calling");m_callTimeout.start(45000);emit attentionRequested();return;
    }
    if(!busy())return;
    if(!m_callId.isEmpty()&&id!=m_callId)return;
    if(type=="CALL_OUTGOING"){m_callId=id;return;}
    if(type=="CALL_ESTABLISHED"){m_callId=id;m_callTimeout.stop();setState("connected","In call");}
    else if(type=="CALL_CLOSED")finish("Call ended");
}
QJsonObject CallsClient::snapshot()const{
    bool encoder=false,decoder=false;
    // On-demand diagnostics prove active hardware descriptors, not just a codec
    // preference. No periodic sampling, packet logging or image inspection.
    if(connected()&&m_process.processId()>0){
        const QDir descriptors(QString("/proc/%1/fd").arg(m_process.processId()));
        for(const auto &entry:descriptors.entryInfoList(QDir::AllEntries|QDir::System|QDir::NoDotAndDotDot)){
            const QString node=QFileInfo(entry.symLinkTarget()).fileName();
            if(!node.startsWith("video"))continue;
            QFile name("/sys/class/video4linux/"+node+"/name");
            if(!name.open(QIODevice::ReadOnly))continue;
            const QByteArray kind=name.readAll().trimmed();
            encoder|=kind=="qcom-venus-encoder";decoder|=kind=="qcom-venus-decoder";
        }
    }
    return {{"previewActive",m_previewActive},{"previewProblem",m_previewProblem},{"enabled",m_enabled},{"ready",m_ready},{"busy",busy()},{"state",m_state},{"status",m_status},{"cameraAvailable",cameraAvailable()},
        {"configuredEncoder","h264_v4l2m2m"},{"configuredDecoder","h264_v4l2m2m"},
        {"hardwareEncoderOpen",encoder},{"hardwareDecoderOpen",decoder},{"videoWidth",m_resolution.section('x',0,0).toInt()},{"videoHeight",m_resolution.section('x',1,1).toInt()},{"videoFps",15}};
}
