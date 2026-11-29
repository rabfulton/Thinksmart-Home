#include "../puzzles.h"
#include "../deviceconfig.h"
#include <QtTest>
#include <QTemporaryDir>

class PuzzlesTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &path,const QByteArray &bytes){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(bytes),bytes.size());}
    QByteArray read(const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();}
private slots:
    void init(){
        QVERIFY(dir.isValid());QDir(dir.filePath("puzzles")).removeRecursively();
        qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());
        qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("dashboard.json").toUtf8());
        qputenv("THINKSMART_PUZZLES_DIR",dir.filePath("puzzles").toUtf8());
        write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();
    }
    void disabledStaysInert(){
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();
        PuzzlesClient client;client.setActive(true);client.selectGame("keen");client.newGame();client.tap(.1,.1);client.undo();client.redo();
        QVERIFY(!client.active());QVERIFY(!client.ready());QVERIFY(!client.busy());QVERIFY(!QFile::exists(dir.filePath("puzzles")));
    }
    void touchNotesHistoryAndSeparateResume(){
        QImage keenImage;QByteArray soloSave;
        {
            PuzzlesClient client;QVERIFY(!client.ready());client.setActive(true);QVERIFY(client.choosing());QVERIFY(!client.ready());client.selectGame("solo");
            QTRY_VERIFY_WITH_TIMEOUT(!client.busy()&&client.ready(),10000);QCOMPARE(client.order(),9);
            QVERIFY(!client.image().isNull());soloSave=read(dir.filePath("puzzles/solo.save"));QVERIFY(!soloSave.isEmpty());
            client.selectGame("keen");QTRY_VERIFY_WITH_TIMEOUT(!client.busy()&&client.ready(),10000);QCOMPARE(client.order(),6);
            const auto blank=client.image();client.setNumber(3);client.setPencil(true);client.tap(1./12,1./12);
            QVERIFY(client.canUndo());QVERIFY(client.image()!=blank);
            client.tap(1./12,1./12);QCOMPARE(client.image(),blank); // Repeated tap toggles this note off.
            client.setPencil(false);client.setNumber(2);client.tap(1./12,1./12);
            QVERIFY(read(dir.filePath("puzzles/keen.save")).contains("R0,0,2"));
            const auto ink=client.image();client.setNumber(0);client.tap(1./12,1./12);QCOMPARE(client.image(),blank);
            client.undo();QCOMPARE(client.image(),ink);QVERIFY(client.canRedo());
            client.redo();QCOMPARE(client.image(),blank);client.undo();keenImage=client.image();
            client.selectGame("solo");QVERIFY(!client.busy());QCOMPARE(read(dir.filePath("puzzles/solo.save")),soloSave);
            client.selectGame("keen");client.setNumber(4);client.setPencil(true);client.setActive(false);
            auto saved=read(dir.filePath("puzzles/keen.save"));client.tap(.4,.4);QCOMPARE(read(dir.filePath("puzzles/keen.save")),saved);
            QVERIFY(!QFileInfo(dir.filePath("puzzles/keen.save")).permissions().testFlag(QFile::ReadOther));
        }
        PuzzlesClient restored;restored.setActive(true);restored.selectGame("keen");QVERIFY(restored.ready());QVERIFY(!restored.busy());QCOMPARE(restored.gameId(),QString("keen"));QCOMPARE(restored.image(),keenImage);QCOMPARE(restored.number(),4);QVERIFY(restored.pencil());QVERIFY(restored.canUndo());QVERIFY(restored.error().isEmpty());
    }
    void recentPuzzleSelectionPersistsAndLockIsScoped(){
        QDir().mkpath(dir.filePath("puzzles"));write(dir.filePath("puzzles/state.json"),R"({"version":1,"game":"keen"})");
        PuzzlesClient client;client.setActive(true);QVERIFY(client.choosing());QVERIFY(!client.ready());QVERIFY(client.licence().contains("Kevin Atkinson"));QVERIFY(client.licence().contains("Simon Tatham"));
        QCOMPARE(client.games()[0].toMap().value("id").toString(),QString("keen")); // Upgrade retains the last game from the old save format.
        client.setKeepAwake(true);QVERIFY(!client.keepAwake());
        client.selectGame("2048");QVERIFY(client.ready());QVERIFY(!client.choosing());
        client.setKeepAwake(true);QVERIFY(client.keepAwake());client.showSelection();QVERIFY(!client.keepAwake());
        QCOMPARE(client.games()[0].toMap().value("id").toString(),QString("2048"));
        client.selectGame("keen");QTRY_VERIFY_WITH_TIMEOUT(!client.busy(),10000);QCOMPARE(client.order(),6);client.showSelection();
        QCOMPARE(client.games()[0].toMap().value("id").toString(),QString("keen"));
        client.selectGame("2048");client.setKeepAwake(true);client.setActive(false);QVERIFY(!client.keepAwake());
        PuzzlesClient restored;restored.setActive(true);QVERIFY(restored.choosing());QVERIFY(!restored.ready());
        QCOMPARE(restored.games()[0].toMap().value("id").toString(),QString("2048"));QCOMPARE(restored.games()[1].toMap().value("id").toString(),QString("keen"));
        restored.selectGame("2048");QVERIFY(restored.ready());
        QVERIFY(restored.keepAwake()); // The preference survives; inhibition is scoped to gameplay.
    }
    void screenAwakePreferencePersistsWhileActualLockIsScoped(){
        {
            PuzzlesClient client;client.setActive(true);client.selectGame("wordfall");QVERIFY(!client.keepAwake());
            client.setKeepAwake(true);QVERIFY(client.keepAwake());
            QVERIFY(QJsonDocument::fromJson(read(dir.filePath("puzzles/state.json"))).object().value("keepAwake").toBool());
            client.showSelection();QVERIFY(!client.keepAwake());client.setKeepAwake(false); // Picker cannot accidentally erase the preference.
            client.selectGame("2048");QVERIFY(client.keepAwake());client.setActive(false);QVERIFY(!client.keepAwake());
            client.setActive(true);QVERIFY(client.keepAwake());
        }
        {
            PuzzlesClient restored;restored.setActive(true);QVERIFY(restored.choosing());QVERIFY(!restored.keepAwake());
            restored.selectGame("wordfall");QVERIFY(restored.keepAwake());restored.setKeepAwake(false);QVERIFY(!restored.keepAwake());
            restored.showSelection();restored.selectGame("2048");QVERIFY(!restored.keepAwake());
        }
        PuzzlesClient disabledPreference;disabledPreference.setActive(true);disabledPreference.selectGame("wordfall");QVERIFY(!disabledPreference.keepAwake());
    }
    void disabledModuleDoesNotActivateOrOverwriteSavedScreenAwakePreference(){
        QDir().mkpath(dir.filePath("puzzles"));const QByteArray settings=R"({"version":1,"game":"wordfall","keepAwake":true})";
        write(dir.filePath("puzzles/state.json"),settings);write(DeviceConfig::path(),"{}");DeviceConfig::reload();
        PuzzlesClient client;client.setActive(true);client.setKeepAwake(false);client.selectGame("wordfall");QVERIFY(!client.keepAwake());QCOMPARE(read(dir.filePath("puzzles/state.json")),settings);
    }
    void netRotationsLocksAndResume(){
        QImage locked;
        {
            PuzzlesClient client;client.setActive(true);client.selectGame("net");
            QTRY_VERIFY_WITH_TIMEOUT(client.ready()&&!client.busy(),10000);QCOMPARE(client.title(),QString("Net"));QCOMPARE(client.order(),5);QCOMPARE(client.number(),0);
            const auto original=client.image();QVERIFY(!original.isNull());client.tap(.1,.1);QVERIFY(client.image()!=original);QVERIFY(client.canUndo());
            client.setNumber(1);client.tap(.1,.1);QCOMPARE(client.image(),original);
            client.tap(.1,.1,2);locked=client.image();QVERIFY(locked!=original);
            client.tap(.1,.1);QCOMPARE(client.image(),locked); // Locked tile cannot rotate.
            client.tap(.1,.1,2);QCOMPARE(client.image(),original);client.undo();QCOMPARE(client.image(),locked);client.redo();QCOMPARE(client.image(),original);
            client.setNumber(2);client.tap(.1,.1);QCOMPARE(client.image(),locked);
            client.showSelection();QCOMPARE(client.games()[0].toMap().value("id").toString(),QString("net"));
            client.selectGame("2048");QVERIFY(client.ready());client.showSelection();client.selectGame("net");QCOMPARE(client.image(),locked);
        }
        PuzzlesClient restored;restored.setActive(true);QCOMPARE(restored.games()[0].toMap().value("id").toString(),QString("net"));restored.selectGame("net");QVERIFY(restored.ready());QVERIFY(!restored.busy());QCOMPARE(restored.image(),locked);QCOMPARE(restored.number(),2);
        restored.newGame(4);QTRY_VERIFY_WITH_TIMEOUT(!restored.busy(),10000);QCOMPARE(restored.order(),5);QCOMPARE(restored.presetIndex(),4);QVERIFY(!restored.image().isNull());QVERIFY(restored.error().isEmpty());
    }
    void damagedSaveIsPreservedUntilReplacement(){
        QDir().mkpath(dir.filePath("puzzles"));write(dir.filePath("puzzles/solo.save"),"broken saved game");
        PuzzlesClient client;client.setActive(true);client.selectGame("solo");QVERIFY(!client.ready());QVERIFY(!client.busy());QVERIFY(!client.error().isEmpty());
        client.setNumber(2);QCOMPARE(read(dir.filePath("puzzles/solo.save")),QByteArray("broken saved game"));
        client.newGame();QTRY_VERIFY_WITH_TIMEOUT(!client.busy()&&client.ready(),10000);QCOMPARE(read(dir.filePath("puzzles/solo.save.invalid")),QByteArray("broken saved game"));QVERIFY(client.error().isEmpty());
    }
};
QTEST_MAIN(PuzzlesTests)
#include "puzzles-tests.moc"
