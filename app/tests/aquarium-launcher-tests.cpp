#include "../aquarium.h"
#include "../deviceconfig.h"
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class AquariumLauncherTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void writeFile(const QString &path, const QByteArray &data, bool exec = false) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(data), data.size());
        f.close();
        if (exec)
            QVERIFY(f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    }
private slots:
    void initTestCase() {
        QVERIFY(dir.isValid());
        qputenv("THINKSMART_DEVICE_CONFIG", dir.filePath("device.json").toUtf8());
        qputenv("THINKSMART_DASHBOARD_CONFIG", dir.filePath("dashboard.json").toUtf8());
        qputenv("THINKSMART_AQUARIUM_ROOT", dir.filePath("aquarium-root").toUtf8());
        qputenv("THINKSMART_AQUARIUM_CONFIG_DIR", dir.filePath("aquarium-cfg").toUtf8());
    }
    void disabledModuleIsInactive() {
        writeFile(DeviceConfig::path(), R"({"version":1,"modules":{"aquarium":false}})");
        DeviceConfig::reload();
        AquariumClient client;
        QVERIFY(!client.enabled());
        QVERIFY(!client.installed());
        QSignalSpy audioSpy(&client, &AquariumClient::audioRequested);
        client.launch();
        QCOMPARE(audioSpy.size(), 0);
        QVERIFY(!client.busy());
    }
    void launchAudioHandoffAndStop() {
        writeFile(DeviceConfig::path(), R"({"version":1,"modules":{"aquarium":true}})");
        DeviceConfig::reload();
        writeFile(dir.filePath("aquarium-root/thinksmart-aquarium"),
                  "#!/bin/sh\ntrap 'exit 0' TERM\nwhile true; do sleep 0.05; done\n", true);
        AquariumClient client;
        QVERIFY(client.enabled());
        QVERIFY(client.installed());
        QSignalSpy audioSpy(&client, &AquariumClient::audioRequested);
        client.launch();
        QCOMPARE(audioSpy.size(), 1);
        QVERIFY(client.busy());
        client.audioReady(true);
        QTRY_VERIFY(client.status().contains("Running"));
        QVERIFY(QFileInfo::exists(dir.filePath("aquarium-cfg")));
        client.stop();
        QTRY_VERIFY(!client.busy());
        QVERIFY(client.problem().isEmpty());
    }
};

QTEST_GUILESS_MAIN(AquariumLauncherTests)
#include "aquarium-launcher-tests.moc"
