#include <QtTest>
#include <QTemporaryDir>
#include <QLocalServer>
#include <QSignalSpy>
#include <QFile>
#include <QJsonDocument>
#include "../cast.h"
#include "../deviceconfig.h"

class CastTests:public QObject {
    Q_OBJECT
    QTemporaryDir directory;
    void enabled(bool on){QFile file(directory.filePath("device.json"));QVERIFY(file.open(QIODevice::WriteOnly));file.write(QJsonDocument(QJsonObject{{"modules",QJsonObject{{"cast",on}}}}).toJson());file.close();DeviceConfig::reload();}
    void message(QLocalSocket *socket,const QJsonObject &value){socket->write(QJsonDocument(value).toJson(QJsonDocument::Compact)+'\n');socket->flush();}
private slots:
    void initTestCase(){
        qputenv("THINKSMART_DEVICE_CONFIG",directory.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",directory.filePath("no-layout.json").toUtf8());qputenv("THINKSMART_CAST_SOCKET",directory.filePath("cast.sock").toUtf8());qputenv("XDG_RUNTIME_DIR",directory.path().toUtf8());qputenv("THINKSMART_CAST_TEST_NO_VIDEO","1");
    }
    void init(){enabled(true);QLocalServer::removeServer(ScreenCast::socketPath());}
    void disabledDoesNothing(){enabled(false);ScreenCast cast;QSignalSpy audio(&cast,&ScreenCast::audioRequested);cast.start();QVERIFY(!cast.enabled());QVERIFY(!cast.busy());QVERIFY(!cast.available());QVERIFY(!cast.m_player.running());QCOMPARE(cast.m_socket.state(),QLocalSocket::UnconnectedState);QVERIFY(!cast.m_heartbeat.isActive());QCOMPARE(audio.size(),0);}
    void missingReceiverDoesNotReleaseAudio(){ScreenCast cast;QSignalSpy audio(&cast,&ScreenCast::audioRequested);cast.start();QCOMPARE(cast.state(),QString("error"));QVERIFY(!cast.busy());QCOMPARE(audio.size(),0);}
    void streamFormatGuard_data(){
        QTest::addColumn<int>("width");QTest::addColumn<int>("height");QTest::addColumn<QString>("format");QTest::addColumn<QString>("pixels");QTest::addColumn<double>("fps");QTest::addColumn<bool>("accepted");
        QTest::newRow("720p30")<<1280<<720<<QString("h264")<<QString("yuv420p")<<30.<<true;
        QTest::newRow("vga60")<<640<<480<<QString("h264")<<QString("yuv420p")<<60.<<true;
        QTest::newRow("1080p")<<1920<<1080<<QString("h264")<<QString("yuv420p")<<30.<<false;
        QTest::newRow("720p60")<<1280<<720<<QString("h264")<<QString("yuv420p")<<60.<<false;
        QTest::newRow("10bit")<<1280<<720<<QString("h264")<<QString("yuv420p10le")<<30.<<false;
        QTest::newRow("hevc")<<1280<<720<<QString("hevc")<<QString("yuv420p")<<30.<<false;
    }
    void streamFormatGuard(){
        QFETCH(int,width);QFETCH(int,height);QFETCH(QString,format);QFETCH(QString,pixels);QFETCH(double,fps);QFETCH(bool,accepted);
        VideoPlayer player;player.m_cast=player.m_castProbe=player.m_running=true;player.m_diagnostics={{"video-params/w",width},{"video-params/h",height},{"video-format",format},{"video-params/pixelformat",pixels},{"container-fps",fps}};
        player.inspectCastFormat();QCOMPARE(player.m_diagnostics.value("castFormatChecked").toBool(),accepted);QCOMPARE(player.m_running,accepted);QVERIFY(!player.handle());
    }
    void audioOwnershipPrecedesNetworking(){
        QLocalServer server;QVERIFY(server.listen(ScreenCast::socketPath()));ScreenCast cast;QSignalSpy audio(&cast,&ScreenCast::audioRequested);cast.start();QVERIFY(cast.busy());QCOMPARE(audio.size(),1);QVERIFY(!server.hasPendingConnections());cast.audioReady(false);QVERIFY(!cast.busy());QVERIFY(!server.hasPendingConnections());
    }
    void successfulSessionKeepsReceiverAndRestores(){
        QLocalServer server;QVERIFY(server.listen(ScreenCast::socketPath()));ScreenCast cast;cast.start();cast.audioReady(true);QTRY_VERIFY(server.hasPendingConnections());auto peer=server.nextPendingConnection();QTRY_VERIFY(peer->bytesAvailable());QVERIFY(peer->readAll().contains("start"));
        message(peer,{{"state","idle"}});QTest::qWait(20);QVERIFY(cast.busy());
        message(peer,{{"state","advertising"},{"port",7236},{"name","Demo Screen"},{"message","Waiting for your phone"}});QTRY_COMPARE(cast.state(),QString("advertising"));QCOMPARE(cast.name(),QString("Demo Screen"));QVERIFY(QFile::exists(cast.m_sdp));QVERIFY(!cast.m_player.running());
        message(peer,{{"state","streaming"},{"port",7236},{"message","Connected"}});QTRY_COMPARE(cast.state(),QString("connecting"));QVERIFY(!cast.streaming());
        emit cast.m_player.event({{"event","playback-restart"}});QTRY_VERIFY(cast.streaming());
        cast.stop();QCOMPARE(cast.state(),QString("restoring"));QTRY_VERIFY(peer->bytesAvailable());QVERIFY(peer->readAll().contains("stop"));QVERIFY(!QFile::exists(cast.m_sdp));
        message(peer,{{"state","idle"}});QTRY_VERIFY(!cast.busy());QVERIFY(!cast.m_heartbeat.isActive());QVERIFY(!cast.m_deadline.isActive());
    }
    void invalidPortNeverStartsMedia(){
        QLocalServer server;QVERIFY(server.listen(ScreenCast::socketPath()));ScreenCast cast;cast.start();cast.audioReady(true);QTRY_VERIFY(server.hasPendingConnections());auto peer=server.nextPendingConnection();message(peer,{{"state","advertising"},{"port",5555}});QTRY_COMPARE(cast.state(),QString("restoring"));QVERIFY(cast.m_sdp.isEmpty());QVERIFY(!cast.m_player.running());
    }
    void stalledStreamRestoresInsteadOfWaitingForever(){
        QLocalServer server;QVERIFY(server.listen(ScreenCast::socketPath()));ScreenCast cast;cast.start();cast.audioReady(true);QTRY_VERIFY(server.hasPendingConnections());auto peer=server.nextPendingConnection();
        message(peer,{{"state","streaming"},{"port",7236}});QTRY_COMPARE(cast.state(),QString("connecting"));QVERIFY(cast.m_deadline.isActive());
        emit cast.m_player.event({{"event","playback-restart"}});QVERIFY(cast.streaming());
        emit cast.m_player.event({{"event","property-change"},{"name","time-pos"},{"data",1.0}});QCOMPARE(cast.m_lastPosition,1.0);QVERIFY(cast.m_deadline.isActive());
        cast.m_deadline.start(25);QTRY_COMPARE(cast.state(),QString("restoring"));
        QTRY_VERIFY(peer->bytesAvailable());QVERIFY(peer->readAll().contains("stop"));message(peer,{{"state","idle"}});QTRY_VERIFY(!cast.busy());QVERIFY(!cast.m_deadline.isActive());
    }
    void lostDashboardSocketStopsMediaAndHeartbeat(){
        QLocalServer server;QVERIFY(server.listen(ScreenCast::socketPath()));ScreenCast cast;cast.start();cast.audioReady(true);QTRY_VERIFY(server.hasPendingConnections());auto peer=server.nextPendingConnection();message(peer,{{"state","advertising"},{"port",7236}});QTRY_COMPARE(cast.state(),QString("advertising"));peer->abort();QTRY_VERIFY(!cast.busy());QVERIFY(!cast.m_heartbeat.isActive());QVERIFY(!QFile::exists(cast.m_sdp));
    }
};
QTEST_MAIN(CastTests)
#include "cast-tests.moc"
