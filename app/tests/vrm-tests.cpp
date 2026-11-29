#include "../vrm.h"
#include <QtTest>
#include <QDateTime>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QProcess>
#include <QSslConfiguration>
#include "../deviceconfig.h"
#include "vrm-server.h"
class VrmTests:public QObject {
    Q_OBJECT
    QTemporaryDir root;
    QSslConfiguration originalSsl;
    QString caseRoot;
    bool configure(VrmServer &server,int site=7) {
        qputenv("THINKSMART_VRM_TEST_URL",server.url().toUtf8());
        qputenv("THINKSMART_VRM_TEST_DNS_PORT",QByteArray::number(server.dns.localPort()));
        QFile file(caseRoot+"/vrm.json");if(!file.open(QIODevice::WriteOnly))return false;
        file.setPermissions(QFile::ReadOwner|QFile::WriteOwner);
        file.write(QJsonDocument(QJsonObject{{"token","fixture-only-not-a-real-token"},{"installationId",site}}).toJson());file.close();
        server.measurement=QDateTime::currentSecsSinceEpoch()-90;
        if(site==0)return true;
        const auto folder=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if(!QDir().mkpath(folder))return false;
        QFile cache(folder+"/vrm-7.json");if(!cache.open(QIODevice::WriteOnly))return false;
        const auto old=QDateTime::currentSecsSinceEpoch()-19*3600;
        cache.write(QJsonDocument(QJsonObject{{"version",1},{"installationId",7},{"fetchedAt",old},
            {"readings",QJsonObject{{"soc",QJsonObject{{"value",65},{"timestamp",old}}}}}}).toJson());return true;
    }
    QJsonObject record(const QString &code,const QJsonValue &value,qint64 timestamp) {
        return {{"code",code},{"rawValue",value},{"timestamp",timestamp}};
    }
private slots:
    void initTestCase() {
        QVERIFY(root.isValid());
        QProcess openssl;
        openssl.start("openssl",{"req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=localhost",
            "-addext","subjectAltName=DNS:localhost","-keyout",root.filePath("key.pem"),"-out",root.filePath("cert.pem")});
        QVERIFY(openssl.waitForFinished(10000));QCOMPARE(openssl.exitCode(),0);
        QFile::setPermissions(root.filePath("key.pem"),QFile::ReadOwner|QFile::WriteOwner);
        QFile cert(root.filePath("cert.pem"));QVERIFY(cert.open(QIODevice::ReadOnly));
        originalSsl=QSslConfiguration::defaultConfiguration();auto trusted=originalSsl;
        trusted.addCaCertificate(QSslCertificate(cert.readAll()));QSslConfiguration::setDefaultConfiguration(trusted);
    }
    void init() {
        QCoreApplication::setOrganizationName("ThinkSmartFixture");
        QCoreApplication::setApplicationName(QUuid::createUuid().toString(QUuid::WithoutBraces));
        caseRoot=root.filePath(QCoreApplication::applicationName());QVERIFY(QDir().mkpath(caseRoot));
        qputenv("XDG_CACHE_HOME",(caseRoot+"/cache").toUtf8());qputenv("XDG_CONFIG_HOME",(caseRoot+"/config").toUtf8());
        qputenv("THINKSMART_VRM_CONFIG",(caseRoot+"/vrm.json").toUtf8());
        qputenv("THINKSMART_DEVICE_CONFIG",(caseRoot+"/device.json").toUtf8());
        qputenv("THINKSMART_DASHBOARD_CONFIG",(caseRoot+"/dashboard.json").toUtf8());DeviceConfig::reload();
    }
    void cleanup() {
        for(const auto key:{"THINKSMART_VRM_CONFIG","THINKSMART_VRM_TEST_URL","THINKSMART_VRM_TEST_DNS_PORT",
            "THINKSMART_DEVICE_CONFIG","THINKSMART_DASHBOARD_CONFIG"})qunsetenv(key);
        DeviceConfig::reload();
    }
    void cleanupTestCase(){QSslConfiguration::setDefaultConfiguration(originalSsl);}
    void recoversWithFreshDnsAndVerifiedHostname() {
        VrmServer server(root.path());QVERIFY(server.isListening());QVERIFY(configure(server));
        VrmClient client;QVERIFY(client.stale());
        QTRY_COMPARE(server.targets.size(),1);QVERIFY(client.stale());
        QTRY_COMPARE(client.metrics().value("soc").toMap().value("value").toDouble(),72.5);
        QVERIFY(!client.refreshing());QVERIFY(!client.stale());QVERIFY(client.problem().isEmpty());
        QCOMPARE(client.metrics().value("soc").toMap().value("timestamp").toLongLong(),server.measurement);
        QCOMPARE(server.questions.count(1),1);QCOMPARE(server.questions.count(28),1);
        QCOMPARE(server.targets.size(),2); // Unreachable first A record was skipped.
        for(const auto &host:server.hosts)QCOMPARE(host,"localhost:"+QByteArray::number(server.serverPort()));
        for(const auto &authorization:server.authorizations)QCOMPARE(authorization,QByteArray("Token fixture-only-not-a-real-token"));
        // Another failure must issue new DNS queries instead of recycling old answers.
        server.stallCount=server.targets.size()+1;
        server.answers={QHostAddress("127.0.0.3"),QHostAddress::LocalHost};
        server.measurement+=10;client.refresh();
        QTRY_COMPARE(client.metrics().value("soc").toMap().value("timestamp").toLongLong(),server.measurement);
        QCOMPARE(server.questions.count(1),2);QCOMPARE(server.questions.count(28),2);
        QVERIFY(client.problem().isEmpty());
        // An expired address hint must not override normal hostname resolution.
        client.m_preferredAddress=QHostAddress("127.0.0.2");client.m_preferredUntil=QDateTime::currentSecsSinceEpoch()-1;
        server.measurement+=10;client.refresh();
        QTRY_COMPARE(client.metrics().value("soc").toMap().value("timestamp").toLongLong(),server.measurement);
        QCOMPARE(server.questions.size(),4);
    }
    void retriesAreBoundedAndBackOffWithoutRefreshingOldData() {
        VrmServer server(root.path());server.stallCount=100;
        server.answers={QHostAddress("127.0.0.2"),QHostAddress("127.0.0.2"),QHostAddress("127.0.0.3")};
        QVERIFY(configure(server));VrmClient client;
        QTRY_VERIFY(!client.problem().isEmpty()&&!client.refreshing());
        QCOMPARE(server.targets.size(),1);QCOMPARE(server.questions.size(),2);
        QVERIFY(client.stale());QCOMPARE(client.metrics().value("soc").toMap().value("value").toDouble(),65.0);
        QVERIFY(client.m_retryAfter>=QDateTime::currentSecsSinceEpoch()+59);
        const auto fetched=client.m_fetchedAt;
        for(int n=0;n<20;++n)client.refresh();QTest::qWait(100);
        QCOMPARE(server.targets.size(),1);QCOMPARE(server.questions.size(),2);QCOMPARE(client.m_fetchedAt,fetched);
        // Simulate the backoff expiring; the next cycle resolves again and increases it.
        client.m_retryAfter=0;client.refresh();
        QTRY_VERIFY(!client.refreshing());
        QCOMPARE(server.targets.size(),2);QCOMPARE(server.questions.size(),4);
        QVERIFY(client.m_retryAfter>=QDateTime::currentSecsSinceEpoch()+119);
    }
    void freshDnsCanRecoverOverIpv6() {
        QTcpServer check;if(!check.listen(QHostAddress::LocalHostIPv6))QSKIP("IPv6 loopback unavailable");check.close();
        VrmServer server(root.path(),QHostAddress::Any);QVERIFY(server.isListening());
        server.answers.clear();server.ipv6Answers={QHostAddress::LocalHostIPv6};
        QVERIFY(configure(server));VrmClient client;
        QTRY_COMPARE(client.metrics().value("soc").toMap().value("value").toDouble(),72.5);
        QCOMPARE(client.m_preferredAddress,QHostAddress(QHostAddress::LocalHostIPv6));
        QCOMPARE(server.targets.size(),2);QCOMPARE(server.questions.count(28),1);
        for(const auto &host:server.hosts)QCOMPARE(host,"localhost:"+QByteArray::number(server.serverPort()));
    }
    void boundedCandidateListRotatesAndSuccessClearsBackoff() {
        VrmServer server(root.path());
        server.answers={QHostAddress("127.0.0.2"),QHostAddress("127.0.0.3"),QHostAddress("127.0.0.4"),QHostAddress("127.0.0.5"),QHostAddress::LocalHost};
        QVERIFY(configure(server));VrmClient client;
        QTRY_VERIFY(!client.problem().isEmpty()&&!client.refreshing());
        QCOMPARE(server.targets.size(),1);QVERIFY(client.stale());QVERIFY(client.m_retryAfter>0);
        server.stallCount=2;client.m_retryAfter=0;client.refresh();
        QTRY_COMPARE(client.metrics().value("soc").toMap().value("value").toDouble(),72.5);
        QCOMPARE(server.targets.size(),3);QCOMPARE(server.questions.size(),4);
        QCOMPARE(client.m_transportFailures,0);QCOMPARE(client.m_retryAfter,0);
    }
    void unresponsiveDnsAlsoFinishesAndPreservesSavedReadings() {
        VrmServer server(root.path());server.dnsBlackhole=true;QVERIFY(configure(server));VrmClient client;
        QTRY_VERIFY(!client.problem().isEmpty()&&!client.refreshing());
        QCOMPARE(server.targets.size(),1);QCOMPARE(server.questions.size(),2);QVERIFY(client.stale());
        QVERIFY(client.m_retryAfter>QDateTime::currentSecsSinceEpoch());
    }
    void tricklingResponseCannotHoldRefreshOpenForever() {
        VrmServer server(root.path());server.trickleStalls=true;QVERIFY(configure(server));
        QElapsedTimer elapsed;elapsed.start();VrmClient client;
        QTRY_COMPARE_WITH_TIMEOUT(client.metrics().value("soc").toMap().value("value").toDouble(),72.5,2000);
        QVERIFY(elapsed.elapsed()<2000);QCOMPARE(server.questions.size(),2);QCOMPARE(server.targets.size(),2);
    }
    void authenticationAndRateLimitsDoNotRetryByAddress_data() {
        QTest::addColumn<int>("status");QTest::newRow("unauthorised")<<401;
        QTest::newRow("forbidden")<<403;QTest::newRow("rate-limited")<<429;
    }
    void authenticationAndRateLimitsDoNotRetryByAddress() {
        QFETCH(int,status);VrmServer server(root.path());server.status=status;server.stallCount=0;
        QVERIFY(configure(server));VrmClient client;
        QTRY_VERIFY(!client.problem().isEmpty()&&!client.refreshing());
        QCOMPARE(server.targets.size(),1);QCOMPARE(server.questions.size(),0);QVERIFY(client.stale());
        if(status==429){QVERIFY(client.m_retryAfter>=QDateTime::currentSecsSinceEpoch()+119);client.refresh();QTest::qWait(100);QCOMPARE(server.targets.size(),1);}
    }
    void tlsHostnameMismatchNeverSendsCredentialsOrStartsDnsRetry() {
        VrmServer server(root.path());server.stallCount=0;QVERIFY(configure(server));
        qputenv("THINKSMART_VRM_TEST_URL",server.url().replace("localhost","127.0.0.1").toUtf8());
        VrmClient client;QTRY_VERIFY(!client.problem().isEmpty()&&!client.refreshing());
        QCOMPARE(server.targets.size(),0);QCOMPARE(server.questions.size(),0);QVERIFY(client.stale());
    }
    void disabledModuleCancelsDnsAndNeverStartsAnotherRequest() {
        VrmServer server(root.path());server.dnsBlackhole=true;QVERIFY(configure(server));VrmClient client;
        QTRY_COMPARE(server.questions.size(),2);QVERIFY(client.refreshing());
        QFile device(caseRoot+"/device.json");QVERIFY(device.open(QIODevice::WriteOnly));
        device.write(R"({"version":1,"modules":{"vrm":false}})");device.close();DeviceConfig::reload();client.refresh();
        QVERIFY(!client.refreshing());QTest::qWait(700);
        QCOMPARE(server.targets.size(),1);QCOMPARE(server.questions.size(),2);
    }
    void accountDiscoveryAlsoRecoversThroughDns() {
        VrmServer server(root.path());QVERIFY(configure(server,0));VrmClient client;
        QTRY_VERIFY(client.hasData()&&!client.refreshing());QCOMPARE(client.installationId(),7);
        QCOMPARE(server.targets.size(),4);QCOMPARE(server.questions.size(),2);
        QVERIFY(!client.stale());QVERIFY(client.problem().isEmpty());
    }
    void oversizedResponseDoesNotTriggerAddressRetries() {
        VrmServer server(root.path());server.stallCount=0;server.oversize=true;
        QVERIFY(configure(server));VrmClient client;
        QTRY_VERIFY(!client.problem().isEmpty()&&!client.refreshing());
        QCOMPARE(server.targets.size(),1);QCOMPARE(server.questions.size(),0);QVERIFY(client.stale());
    }
    void preservesZeroMissingAndIndependentTimes() {
        qint64 now=QDateTime::currentSecsSinceEpoch();
        auto r=VrmClient::normalize({record("bs",60.7,now),record("Pdc",0,now),record("OP1",1,now-86400),record("bc","invalid",now)});
        QCOMPARE(r["soc"].toObject()["value"].toDouble(),60.7);
        QCOMPARE(r["solar"].toObject()["value"].toDouble(),0.0);
        QCOMPARE(r["acLoad"].toObject()["timestamp"].toVariant().toLongLong(),now-86400);
        QVERIFY(!r.contains("current"));QVERIFY(!r.contains("dcLoad"));
    }
    void aggregatesWithoutRefreshingOlderMeasurements() {
        qint64 now=QDateTime::currentSecsSinceEpoch();
        auto r=VrmClient::normalize({record("PVP",100,now),record("PVP",200,now-3600),record("OP1",30,now),record("OP2",40,now),record("OP3",50,now-3600)});
        QCOMPARE(r["solar"].toObject()["value"].toDouble(),300.0);
        QCOMPARE(r["solar"].toObject()["timestamp"].toVariant().toLongLong(),now-3600);
        QCOMPARE(r["acLoad"].toObject()["value"].toDouble(),120.0);
        auto preferred=VrmClient::normalize({record("Pdc",80,now),record("PVP",999,now)});
        QCOMPARE(preferred["solar"].toObject()["value"].toDouble(),80.0);
    }
    void cachedPrimaryFreshness_data(){
        QTest::addColumn<qint64>("socAge");QTest::addColumn<bool>("includeSoc");QTest::addColumn<bool>("expectedStale");
        QTest::newRow("fresh-battery-retired-ac-load")<<qint64(60)<<true<<false;
        QTest::newRow("old-battery-fresh-solar")<<qint64(7200)<<true<<true;
        QTest::newRow("unknown-battery-time")<<qint64(-1)<<true<<true;
        QTest::newRow("no-battery-fresh-solar")<<qint64(0)<<false<<false;
    }
    void cachedPrimaryFreshness(){
        QFETCH(qint64,socAge);QFETCH(bool,includeSoc);QFETCH(bool,expectedStale);
        QTemporaryDir temporary;QVERIFY(temporary.isValid());qputenv("XDG_CACHE_HOME",temporary.filePath("cache").toUtf8());qputenv("THINKSMART_VRM_CONFIG",temporary.filePath("vrm.json").toUtf8());
        QFile config(temporary.filePath("vrm.json"));QVERIFY(config.open(QIODevice::WriteOnly));config.setPermissions(QFile::ReadOwner|QFile::WriteOwner);config.write(R"({"token":"fixture-only-not-a-real-token","installationId":7})");config.close();
        const qint64 now=QDateTime::currentSecsSinceEpoch();QJsonObject readings{{"solar",QJsonObject{{"value",0},{"timestamp",now-60}}},{"acLoad",QJsonObject{{"value",1},{"timestamp",now-20000000}}}};
        if(includeSoc)readings.insert("soc",QJsonObject{{"value",65},{"timestamp",socAge<0?0:now-socAge}});
        const auto directory=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);QVERIFY(QDir().mkpath(directory));QFile cache(directory+"/vrm-7.json");QVERIFY(cache.open(QIODevice::WriteOnly));cache.write(QJsonDocument(QJsonObject{{"version",1},{"installationId",7},{"readings",readings}}).toJson());cache.close();
        // No event loop is entered: the client is destroyed before its queued refresh.
        VrmClient client;QVERIFY(client.hasData());QCOMPARE(client.stale(),expectedStale);QVERIFY(client.metrics().value("acLoad").toMap().value("stale").toBool());QVERIFY(!client.metrics().value("solar").toMap().value("stale").toBool());
    }
    void rejectsPartialInvalidAggregatesAndImpossibleSoc() {
        qint64 now=QDateTime::currentSecsSinceEpoch();
        auto r=VrmClient::normalize({record("bs",101,now),record("OP1",30,now),record("OP2",QJsonValue::Null,now)});
        QVERIFY(!r.contains("soc"));QVERIFY(!r.contains("acLoad"));
        auto future=VrmClient::normalize({record("bs",50,now+10000)});
        QCOMPARE(future["soc"].toObject()["timestamp"].toInt(),0);
    }
};
QTEST_GUILESS_MAIN(VrmTests)
#include "vrm-tests.moc"
