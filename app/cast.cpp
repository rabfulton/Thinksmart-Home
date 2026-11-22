#include "cast.h"
#include "deviceconfig.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

QString ScreenCast::socketPath(){return qEnvironmentVariable("THINKSMART_CAST_SOCKET","/run/thinksmart-cast/control.sock");}
ScreenCast::ScreenCast(QObject *parent):QObject(parent),m_player(this){
    m_enabled=DeviceConfig::enabled("cast");if(!m_enabled)return;
    m_state="idle";m_status="Ready to receive your phone screen";
    m_heartbeat.setInterval(2000);connect(&m_heartbeat,&QTimer::timeout,this,[this](){send("ping");});
    m_deadline.setSingleShot(true);connect(&m_deadline,&QTimer::timeout,this,[this](){
        if(m_state=="restoring")finish("Cast stopped. Wi-Fi recovery continues automatically.",true);
        else {stop();m_status="Connection timed out · restoring Wi-Fi…";emit changed();}
    });
    connect(&m_socket,&QLocalSocket::connected,this,[this](){send("start");m_heartbeat.start();});
    connect(&m_socket,&QLocalSocket::readyRead,this,&ScreenCast::read);
    connect(&m_socket,&QLocalSocket::disconnected,this,[this](){if(!m_closing&&busy())finish("Casting ended · normal Wi-Fi is being restored",true);});
    connect(&m_socket,&QLocalSocket::errorOccurred,this,[this](){if(!m_closing&&busy())finish("Receiver unavailable · normal Wi-Fi recovery is automatic",true);});
    connect(&m_player,&VideoPlayer::event,this,[this](const QJsonObject &event){
        if(!busy())return;
        if(event.value("event")=="playback-restart"&&m_state!="restoring"){setState("streaming","Receiving your phone screen");m_deadline.start(15000);}
        else if(event.value("event")=="property-change"&&event.value("name")=="time-pos"&&event.value("data").isDouble()&&(m_state=="connecting"||streaming())){
            const auto position=event.value("data").toDouble();
            if(qAbs(position-m_lastPosition)>.02){m_lastPosition=position;m_deadline.start(15000);}
        }
        else if(event.value("event")=="end-file"&&m_state!="restoring"){stop();m_status="The phone stream ended · restoring Wi-Fi…";emit changed();}
    });
}
ScreenCast::~ScreenCast(){m_closing=true;m_heartbeat.stop();m_deadline.stop();if(m_socket.state()==QLocalSocket::ConnectedState){send("stop");m_socket.flush();}m_socket.abort();if(!m_sdp.isEmpty())QFile::remove(m_sdp);}
bool ScreenCast::available()const{return m_enabled&&QFileInfo::exists(socketPath());}
void ScreenCast::setState(const QString &state,const QString &status){m_state=state;m_status=status;emit changed();}
void ScreenCast::start(){
    if(!m_enabled||busy())return;
    if(!available()){setState("error","Install the optional screen-casting receiver first");return;}
    m_input.clear();m_rootStarted=false;m_lastPosition=-1;setState("preparing","Releasing audio before screen casting…");m_deadline.start(6000);emit audioRequested();
}
void ScreenCast::audioReady(bool ready){
    if(m_state!="preparing"||m_socket.state()!=QLocalSocket::UnconnectedState)return;
    if(!ready){finish("The previous audio source could not stop",true);return;}
    m_closing=false;m_socket.connectToServer(socketPath());m_deadline.start(30000);
}
void ScreenCast::send(const QString &action){if(m_socket.state()==QLocalSocket::ConnectedState)m_socket.write(QJsonDocument(QJsonObject{{"action",action}}).toJson(QJsonDocument::Compact)+'\n');}
void ScreenCast::stop(){
    if(!busy())return;
    m_player.stop();if(!m_sdp.isEmpty())QFile::remove(m_sdp);
    if(m_socket.state()==QLocalSocket::ConnectedState){setState("restoring","Restoring normal Wi-Fi…");send("stop");m_deadline.start(40000);}
    else finish("Screen casting stopped");
}
void ScreenCast::finish(const QString &message,bool error){
    m_deadline.stop();m_heartbeat.stop();m_player.stop();m_closing=true;m_socket.abort();m_closing=false;m_input.clear();m_rootStarted=false;if(!m_sdp.isEmpty())QFile::remove(m_sdp);m_sdp.clear();setState(error?"error":"idle",message);
}
void ScreenCast::listen(){
    if(m_player.running())return;
    auto base=qEnvironmentVariable("XDG_RUNTIME_DIR","/run/thinksmart-ui")+"/cast";QDir().mkpath(base);QFile::setPermissions(base,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);m_sdp=base+"/screen.sdp";
    QSaveFile file(m_sdp);if(!file.open(QIODevice::WriteOnly)){stop();return;}
    file.setPermissions(QFile::ReadOwner|QFile::WriteOwner);
    file.write("v=0\r\no=- 0 0 IN IP4 127.0.0.1\r\ns=ThinkSmart Screen\r\nc=IN IP4 0.0.0.0\r\nt=0 0\r\nm=video 7236 RTP/AVP 33\r\na=rtpmap:33 MP2T/90000\r\n");
    if(!file.commit()){stop();return;}
#if defined(THINKSMART_CAST_TESTING) || defined(THINKSMART_VOICE_TESTING)
    if(qEnvironmentVariableIntValue("THINKSMART_CAST_TEST_NO_VIDEO"))return;
#endif
    m_player.startCast(QUrl::fromLocalFile(m_sdp));
}
void ScreenCast::read(){
    m_input+=m_socket.readAll();if(m_input.size()>16384){stop();return;}
    while(m_input.contains('\n')){const int at=m_input.indexOf('\n');const auto line=m_input.left(at);m_input.remove(0,at+1);QJsonParseError error;const auto document=QJsonDocument::fromJson(line,&error);if(error.error!=QJsonParseError::NoError||!document.isObject()){stop();return;}receive(document.object());}
}
void ScreenCast::receive(const QJsonObject &value){
    if(!busy())return;
    const auto state=value.value("state").toString();
    if(value.value("name").isString())m_name=value.value("name").toString().left(64);
    if(state=="idle"){if(m_rootStarted||m_state=="restoring")finish("Normal Wi-Fi restored");return;}
    if(state=="error"){finish(value.value("message").toString("Screen casting failed"),true);return;}
    if(!QStringList{"preparing","advertising","pairing","streaming","restoring"}.contains(state)){stop();return;}
    m_rootStarted=true;
    if(m_state=="restoring"&&state!="restoring")return;
    if(state=="restoring"){m_player.stop();setState(state,"Restoring normal Wi-Fi…");m_deadline.start(40000);return;}
    if(state=="preparing"){setState(state,"Preparing Wi-Fi Direct…");return;}
    m_deadline.stop();
    if(value.value("port").toInt()!=7236){stop();return;}
    listen();
    if(m_state=="restoring")return;
    if(!streaming())setState(state=="streaming"?"connecting":state,value.value("message").toString());
    if(state=="streaming")m_deadline.start(15000);
}
QJsonObject ScreenCast::snapshot()const{return {{"enabled",m_enabled},{"available",available()},{"busy",busy()},{"state",m_state},{"status",m_status},{"name",m_name},{"video",m_player.diagnostics()}};}
