#include <QtTest>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTcpServer>
#include <QJsonDocument>
#include <QFile>
#include <QCryptographicHash>
#include <QFileSystemWatcher>
#include "../calls.h"
#include "../deviceconfig.h"
#include "../callvideo.h"

class CallsTests: public QObject {
    Q_OBJECT
    QTemporaryDir directory;
    void write(const QString &name,const QJsonObject &value){QFile f(directory.filePath(name));QVERIFY(f.open(QIODevice::WriteOnly));f.write(QJsonDocument(value).toJson());}
    QJsonObject event(const QString &type,const QString &id="test-call",const QString &uri="sip:thinksmart@100.64.0.2:5060"){return {{"event",true},{"type",type},{"id",id},{"peeruri",uri}};}
    void enabled(bool enabled){write("device.json",{{"version",1},{"modules",QJsonObject{{"calls",enabled}}}});DeviceConfig::reload();}
    void connectMock(CallsClient &client,QTcpServer &server){QVERIFY(server.listen(QHostAddress::LocalHost));client.m_socket.connectToHost(QHostAddress::LocalHost,server.serverPort());QTRY_VERIFY(client.ready());}
private slots:
    void initTestCase(){
        QCoreApplication::setOrganizationName("ThinkSmartCallsTest");QCoreApplication::setApplicationName("Home");
        qputenv("THINKSMART_DEVICE_CONFIG",directory.filePath("device.json").toUtf8());
        qputenv("THINKSMART_DASHBOARD_CONFIG",directory.filePath("no-layout.json").toUtf8());
        qputenv("THINKSMART_CALLS_CONFIG",directory.filePath("calls.json").toUtf8());
        qputenv("XDG_RUNTIME_DIR",directory.path().toUtf8());qputenv("THINKSMART_CALLS_TEST_MANUAL","1");
    }
    void init(){
        enabled(true);qunsetenv("THINKSMART_CALLS_TEST_CAMERA");qputenv("THINKSMART_CALLS_TEST_FIREWALL",directory.filePath("firewall.json").toUtf8());QFile::remove(directory.filePath("firewall.json"));
        write("calls.json",{{"localAddress","100.64.0.1"},{"peers",QJsonArray{QJsonObject{{"id","other"},{"name","Other room"},{"address","100.64.0.2"}}}}});
    }
    void disabledIsInert(){enabled(false);CallsClient client;QSignalSpy mic(&client,&CallsClient::audioRequested);client.dial("other",true);client.answer();QVERIFY(!client.enabled());QVERIFY(!client.ready());QVERIFY(!client.busy());QVERIFY(client.peers().isEmpty());QCOMPARE(client.m_process.state(),QProcess::NotRunning);QCOMPARE(client.m_socket.state(),QAbstractSocket::UnconnectedState);QVERIFY(!client.m_connectTimer.isActive());QCOMPARE(mic.size(),0);}
    void rejectsNonTailnetConfiguration(){write("calls.json",{{"localAddress","0.0.0.0"},{"peers",QJsonArray{QJsonObject{{"id","bad"},{"name","Bad"},{"address","203.0.113.5"}}}}});CallsClient client;QVERIFY(!client.ready());QVERIFY(client.peers().isEmpty());QVERIFY(!client.m_connectTimer.isActive());}
    void customContactPortDialsAndAcceptsOnlySavedIdentity(){
        write("calls.json",{{"localAddress","100.64.0.1"},{"peers",QJsonArray{QJsonObject{{"id","phone"},{"name","Phone"},{"address","100.64.0.2"},{"port",50600}}}}});
        CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();
        QCOMPARE(client.peers()[0].toMap().value("port").toInt(),50600);
        client.dial("phone");client.audioReady(true);QTRY_VERIFY(socket->bytesAvailable()>0);QVERIFY(socket->readAll().contains("sip:thinksmart@100.64.0.2:50600"));client.finish("Done");
        client.receive(event("CALL_INCOMING","wrong-port","sip:thinksmart@100.64.0.2:5061"));QVERIFY(!client.busy());
        client.receive(event("CALL_INCOMING","phone-call","sip:thinksmart@100.64.0.2:50600"));QVERIFY(client.incoming());QCOMPARE(client.peerName(),QString("Phone"));
        client.finish("Done");client.receive(event("CALL_INCOMING","phone-account","sip:thinksmart@100.64.0.2:5060"));QVERIFY(client.incoming());QCOMPARE(client.peerName(),QString("Phone"));
    }
    void rejectsInvalidContactPorts(){
        for(const QJsonValue port:{QJsonValue(0),QJsonValue(65536),QJsonValue(-1),QJsonValue(5060.5),QJsonValue("5060"),QJsonValue(true),QJsonValue(QJsonValue::Null)}){
            write("calls.json",{{"localAddress","100.64.0.1"},{"peers",QJsonArray{QJsonObject{{"id","phone"},{"name","Phone"},{"address","100.64.0.2"},{"port",port}}}}});CallsClient client;QVERIFY(client.peers().isEmpty());QVERIFY(!client.ready());
        }
    }
    void outgoingWaitsForAudioOwnership(){
        CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();QVERIFY(socket);QSignalSpy mic(&client,&CallsClient::audioRequested);
        client.dial("unknown");QVERIFY(!client.busy());client.dial("other");QCOMPARE(mic.size(),1);QCOMPARE(client.state(),QString("preparing"));QCOMPARE(socket->bytesAvailable(),0);
        client.audioReady(true);QTRY_VERIFY(socket->bytesAvailable()>0);auto bytes=socket->readAll();QVERIFY(bytes.contains("dialdir"));QVERIFY(bytes.contains("video=inactive"));
        client.receive(event("CALL_OUTGOING"));client.receive(event("CALL_ESTABLISHED"));QVERIFY(client.connected());QVERIFY(!client.m_callTimeout.isActive());
        client.receive(event("CALL_CLOSED","old-call"));QVERIFY(client.connected());client.receive(event("CALL_CLOSED"));QVERIFY(!client.busy());QVERIFY(!client.muted());
    }
    void incomingRequiresExplicitAnswer(){
        CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();QSignalSpy attention(&client,&CallsClient::attentionRequested),mic(&client,&CallsClient::audioRequested);
        client.receive(event("CALL_INCOMING"));QVERIFY(client.incoming());QCOMPARE(attention.size(),1);QCOMPARE(mic.size(),0);QCOMPARE(socket->bytesAvailable(),0);
        client.answer();QCOMPARE(mic.size(),1);QVERIFY(!client.connected());client.audioReady(true);QTRY_VERIFY(socket->bytesAvailable()>0);auto bytes=socket->readAll();QVERIFY(bytes.contains("acceptdir"));QVERIFY(bytes.contains("video=inactive"));
        client.receive(event("CALL_ESTABLISHED"));client.toggleMute();QVERIFY(client.muted());client.hangup();QCOMPARE(client.state(),QString("ending"));client.receive(event("CALL_CLOSED"));QVERIFY(!client.busy());
    }
    void untrustedPeerNeverOpensMicrophone(){CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();QSignalSpy mic(&client,&CallsClient::audioRequested),attention(&client,&CallsClient::attentionRequested);client.receive(event("CALL_INCOMING","bad-call","sip:thinksmart@100.64.9.9:5060"));QVERIFY(!client.busy());QCOMPARE(mic.size(),0);QCOMPARE(attention.size(),0);QTRY_VERIFY(socket->bytesAvailable()>0);QVERIFY(socket->readAll().contains("hangup"));}
    void failedAudioNeverDials(){CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();client.dial("other");client.audioReady(false);QVERIFY(!client.busy());QTRY_VERIFY(socket->bytesAvailable()>0);QVERIFY(!socket->readAll().contains("dialdir"));}
    void fragmentedControlAndOversizedInput(){CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();auto data=QJsonDocument(event("CALL_INCOMING")).toJson(QJsonDocument::Compact);auto bytes=QByteArray::number(data.size())+':'+data+',';socket->write(bytes.left(7));socket->flush();QTest::qWait(20);QVERIFY(!client.incoming());socket->write(bytes.mid(7));QTRY_VERIFY(client.incoming());socket->write("9999999:");QTRY_VERIFY(!client.ready());QVERIFY(!client.busy());}
    void unansweredCallTimesOut(){CallsClient client;QTcpServer server;connectMock(client,server);client.receive(event("CALL_INCOMING"));QVERIFY(client.incoming());client.m_callTimeout.start(10);QTRY_VERIFY(!client.busy());QVERIFY(client.ready());}
    void cameraMustBeInstalledForVideo(){CallsClient client;QTcpServer server;connectMock(client,server);client.dial("other",true);QVERIFY(!client.busy());qputenv("THINKSMART_CALLS_TEST_CAMERA","1");client.dial("other",true);QVERIFY(client.busy());}
    void runtimeIsPrivateAndManual(){CallsClient client;QVERIFY(client.writeRuntime());QFile config(client.m_runtime+"/config");QVERIFY(config.open(QIODevice::ReadOnly));const auto bytes=config.readAll();QVERIFY(bytes.contains("ctrl_tcp_listen 127.0.0.1"));QVERIFY(bytes.contains("sip_listen 100.64.0.1:5060"));QVERIFY(bytes.contains("net_interface tailscale0"));QVERIFY(bytes.contains("video_size 1024x768"));QVERIFY(bytes.contains("video_bitrate 1200000"));QVERIFY(bytes.contains("videnc_format nv12"));QVERIFY(bytes.contains("avcodec_h264enc h264_v4l2m2m"));QVERIFY(bytes.contains("avcodec_h264dec h264_v4l2m2m"));QVERIFY(bytes.contains("avcodec_profile_level_id 42e020"));QVERIFY(!bytes.contains("stun"));QFile accounts(client.m_runtime+"/accounts");QVERIFY(accounts.open(QIODevice::ReadOnly));QVERIFY(accounts.readAll().contains("answermode=manual"));QVERIFY(!(accounts.permissions()&QFile::ReadOther));QVERIFY(bytes.contains("qtvideo_preview "+client.previewPath().toUtf8()));}
    void contactsAndPreferencesApplyOnlyAfterFirewallAcknowledgement(){
        CallsClient client;QCOMPARE(client.resolution(),QString("1024x768"));
        auto acknowledge=[&](){QFile file(directory.filePath("calls.json"));QVERIFY(file.open(QIODevice::ReadOnly));write("firewall.json",{{"configSha256",QString::fromLatin1(QCryptographicHash::hash(file.readAll(),QCryptographicHash::Sha256).toHex())}});};
        QVERIFY(!client.saveContact("","Public","203.0.113.1"));QVERIFY(!client.saveContact("","Duplicate","100.64.0.2"));QVERIFY(!client.saveContact("","Self","100.64.0.1"));
        QVERIFY(!client.saveContact("","Phone","100.64.0.3",0));QVERIFY(!client.saveContact("","Phone","100.64.0.3",65536));
        QVERIFY(client.saveContact("","Kitchen","100.64.0.3"));QVERIFY(client.saving());QVERIFY(!client.ready());QCOMPARE(client.peers().size(),1);
        write("firewall.json",{{"configSha256","old"}});QTest::qWait(150);QVERIFY(client.saving());acknowledge();QTRY_VERIFY(!client.saving());QCOMPARE(client.peers().size(),2);
        const QString newId=client.peers()[1].toMap().value("id").toString();QVERIFY(!newId.isEmpty());
        QVERIFY(client.saveContact(newId,"Dining room","100.64.0.4"));acknowledge();QTRY_VERIFY(!client.saving());QCOMPARE(client.peers()[1].toMap().value("name").toString(),QString("Dining room"));QVERIFY(!client.m_allowedUris.contains("sip:thinksmart@100.64.0.3:5060"));
        QVERIFY(client.configure("silent","640x480"));acknowledge();QTRY_VERIFY(!client.saving());QCOMPARE(client.ringtone(),QString("silent"));QVERIFY(client.writeRuntime());QFile runtime(client.m_runtime+"/config");QVERIFY(runtime.open(QIODevice::ReadOnly));auto bytes=runtime.readAll();QVERIFY(bytes.contains("video_size 640x480"));QVERIFY(bytes.contains("video_bitrate 600000"));
        QVERIFY(!client.configure("anything","1920x1080"));client.m_ready=true;client.setState("connected","In call");QVERIFY(!client.configure("soft","1024x768"));QVERIFY(!client.removeContact(newId));client.finish("Ended");
        QVERIFY(client.removeContact(newId));acknowledge();QTRY_VERIFY(!client.saving());QVERIFY(client.removeContact("other"));acknowledge();QTRY_VERIFY(!client.saving());QVERIFY(client.peers().isEmpty());QVERIFY(client.m_allowedUris.isEmpty());QVERIFY(!client.ready());
        QFile config(directory.filePath("calls.json"));QVERIFY(!(config.permissions()&QFile::ReadOther));
    }
    void firewallFailureLeavesBackendClosedAndAllowsRetry(){
        CallsClient client;QVERIFY(client.saveContact("other","Edited","100.64.0.2"));client.m_configAttempts=69;QTRY_VERIFY(!client.saving());QVERIFY(!client.settingsProblem().isEmpty());QVERIFY(!client.ready());QVERIFY(client.m_reconfiguring);QVERIFY(client.configure("soft","1280x960"));
        QFile file(directory.filePath("calls.json"));QVERIFY(file.open(QIODevice::ReadOnly));write("firewall.json",{{"configSha256",QString::fromLatin1(QCryptographicHash::hash(file.readAll(),QCryptographicHash::Sha256).toHex())}});QTRY_VERIFY(!client.saving());QVERIFY(client.settingsProblem().isEmpty());QCOMPARE(client.resolution(),QString("1280x960"));
    }
    void coalescedSaveIsRetriedWithoutClobberingExternalEdits(){
        CallsClient client;QVERIFY(client.configure("classic","1024x768"));
        QFileSystemWatcher watcher({directory.filePath("calls.json")});QSignalSpy rewritten(&watcher,&QFileSystemWatcher::fileChanged);
        client.m_configAttempts=9;QTRY_VERIFY(rewritten.size()>0);QVERIFY(client.saving());
        QFile file(directory.filePath("calls.json"));QVERIFY(file.open(QIODevice::ReadOnly));auto bytes=file.readAll();file.close();write("firewall.json",{{"configSha256",QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())}});QTRY_VERIFY(!client.saving());QCOMPARE(client.ringtone(),QString("classic"));
        QVERIFY(client.configure("soft","640x480"));QVERIFY(file.open(QIODevice::WriteOnly));const auto external=bytes+"\n";file.write(external);file.close();client.m_configAttempts=9;
        QTRY_VERIFY(!client.saving());QVERIFY(client.settingsProblem().contains("elsewhere"));QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),external);QVERIFY(!client.ready());
    }
    void endingRetiresBackendBeforeReturningMicrophoneOwnership(){
        CallsClient client;client.m_process.start("/bin/sleep",{"30"});QVERIFY(client.m_process.waitForStarted());
        client.m_ready=true;client.setState("connected","In call");client.finish("Call ended");
        QVERIFY(client.busy());QCOMPARE(client.state(),QString("ending"));QVERIFY(!client.ready());QVERIFY(client.m_endTimer.isActive());
        QTRY_COMPARE(client.m_process.state(),QProcess::NotRunning);QTRY_VERIFY(!client.busy());QVERIFY(!client.m_endTimer.isActive());QVERIFY(!client.m_reconfiguring);
    }
    void previewNeverOwnsMicrophoneAndStopsBeforeDial(){
        qputenv("THINKSMART_CALLS_TEST_CAMERA","1");CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();QSignalSpy mic(&client,&CallsClient::audioRequested);
        client.setPreviewActive(true);QVERIFY(client.previewActive());QCOMPARE(mic.size(),0);QTRY_VERIFY(socket->bytesAvailable()>0);QVERIFY(socket->readAll().contains("qtpreview"));
        client.dial("other",true);QVERIFY(!client.previewActive());QCOMPARE(mic.size(),1);QTRY_VERIFY(socket->bytesAvailable()>0);auto bytes=socket->readAll();QVERIFY(bytes.contains("stop"));QVERIFY(!bytes.contains("dialdir"));
        client.setPreviewActive(true);QVERIFY(!client.previewActive());client.audioReady(true);QTRY_VERIFY(socket->bytesAvailable()>0);QVERIFY(socket->readAll().contains("dialdir"));
    }
    void previewFailureDoesNotEndCallsOrCaptureAudio(){
        qputenv("THINKSMART_CALLS_TEST_CAMERA","1");CallsClient client;QTcpServer server;connectMock(client,server);auto socket=server.nextPendingConnection();QSignalSpy mic(&client,&CallsClient::audioRequested);
        client.setPreviewActive(true);const QString token=QString::number(client.m_token);client.receive(event("CALL_INCOMING"));QVERIFY(client.incoming());QVERIFY(!client.previewActive());
        client.receive({{"response",true},{"ok",false},{"token",token}});QVERIFY(client.incoming());QCOMPARE(mic.size(),0);QVERIFY(!client.previewProblem().isEmpty());
    }
    void videoFramesAreBoundedAndOnlyReadWhileActive(){
        CallVideo item;item.setPath(directory.filePath("frame.rgba"));QFile file(item.path());QVERIFY(file.open(QIODevice::WriteOnly));quint32 header[5]={0x31565354,2,2,8,1};file.write(reinterpret_cast<char*>(header),sizeof(header));file.write(QByteArray(16,'\xff'));file.close();
        QTest::qWait(100);QVERIFY(!item.hasFrame());item.setActive(true);QTRY_VERIFY(item.hasFrame());item.setActive(false);QVERIFY(!item.hasFrame());
        QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));header[1]=0xffffffff;file.write(reinterpret_cast<char*>(header),sizeof(header));file.close();item.setActive(true);QTest::qWait(150);QVERIFY(!item.hasFrame());item.setActive(false);
    }
};
QTEST_MAIN(CallsTests)
#include "calls-tests.moc"
