#include <QtTest>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include "../games.h"
#include "../bluetooth.h"
#include "../deviceconfig.h"

class GamesTests:public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &name,const QByteArray &bytes){QFile f(dir.filePath(name));QVERIFY(f.open(QIODevice::WriteOnly));f.write(bytes);}
    void enabled(bool on){write("device.json",QJsonDocument(QJsonObject{{"modules",QJsonObject{{"games",on},{"bluetooth",false}}}}).toJson());DeviceConfig::reload();}
    void controller(bool on){
        QDir().mkpath(dir.filePath("input/event0/device/capabilities"));QDir().mkpath(dir.filePath("input-nodes"));
        write("input/event0/device/capabilities/key","1000000000000 0 0 0 0\n");write("input/event0/device/capabilities/abs","3\n");
        if(on)write("input-nodes/event0","");else QFile::remove(dir.filePath("input-nodes/event0"));
    }
private slots:
    void initTestCase(){
        QStandardPaths::setTestModeEnabled(true);
        qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("absent.json").toUtf8());qputenv("THINKSMART_GAMES_ROOT",dir.path().toUtf8());qputenv("THINKSMART_DISABLE_BLUETOOTH","1");
        QDir().mkpath(dir.filePath("ccleste"));write("ccleste/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("ccleste/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        QDir().mkpath(dir.filePath("ccleste/data"));
        write("thinksmart-gamepad","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("thinksmart-gamepad"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("catalogue.json",QJsonDocument(QJsonObject{{"version",1},{"games",QJsonArray{QJsonObject{{"id","ccleste"},{"title","Celeste Classic"},{"arguments",QJsonArray{"untrusted"}}},QJsonObject{{"id","../../bad"},{"title","Bad"}},QJsonObject{{"id","hcl"},{"title","Hydra"}}}}}).toJson());
    }
    void init(){enabled(true);controller(true);QFile::remove(dir.filePath("saves/recent.json"));}
    void neverballNeedsEngineAndLevelsAndUsesExistingAudioHandoff(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto cleanup=qScopeGuard([&](){write("catalogue.json",original);QDir(dir.filePath("neverball")).removeRecursively();});
        auto manifest=QJsonDocument::fromJson(original).object();auto rows=manifest.value("games").toArray();rows.append(QJsonObject{{"id","neverball"},{"title","Neverball"}});manifest.insert("games",rows);write("catalogue.json",QJsonDocument(manifest).toJson());
        QDir().mkpath(dir.filePath("neverball/data"));write("neverball/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("neverball/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        GamesClient games;auto installed=[&](){for(const auto &row:games.games())if(row.toMap().value("id")=="neverball")return row.toMap().value("installed").toBool();return false;};
        QVERIFY(!installed());games.play("neverball");QVERIFY(!games.busy());
        write("neverball/engine","#!/bin/sh\nexit 0\n");QFile::setPermissions(dir.filePath("neverball/engine"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);games.refresh();QVERIFY(!installed());
        write("neverball/data/sets.txt","fixture");games.refresh();QVERIFY(!installed());write("neverball/data/neverball.zip","fixture");games.refresh();QVERIFY(installed());
        games.play("neverball");QCOMPARE(games.m_game.state(),QProcess::NotRunning);games.audioReady(true);QTRY_VERIFY(games.status().startsWith("Playing"));games.stop();QTRY_VERIFY(!games.busy());
    }
    void wipeoutNeedsEngineAndDiscBeforeLaunching(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto cleanup=qScopeGuard([&](){write("catalogue.json",original);QDir(dir.filePath("wipeoutxl")).removeRecursively();});
        auto manifest=QJsonDocument::fromJson(original).object();auto rows=manifest.value("games").toArray();rows.append(QJsonObject{{"id","wipeoutxl"},{"title","Wipeout XL / 2097"},{"requiresData",true}});manifest.insert("games",rows);write("catalogue.json",QJsonDocument(manifest).toJson());
        QDir().mkpath(dir.filePath("wipeoutxl/data"));write("wipeoutxl/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("wipeoutxl/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        GamesClient games;auto installed=[&](){for(const auto &row:games.games())if(row.toMap().value("id")=="wipeoutxl")return row.toMap().value("installed").toBool();return false;};
        QVERIFY(!installed());games.play("wipeoutxl");QVERIFY(!games.busy());
        write("wipeoutxl/engine","#!/bin/sh\nexit 0\n");QFile::setPermissions(dir.filePath("wipeoutxl/engine"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("wipeoutxl/data/game.cue","private fixture");games.refresh();QVERIFY(!installed());
        write("wipeoutxl/data/data.bin","private fixture");games.refresh();QVERIFY(installed());
        games.play("wipeoutxl");games.audioReady(true);QTRY_VERIFY(games.status().startsWith("Playing"));games.stop();QTRY_VERIFY(!games.busy());
    }
    void disabledDoesNothing(){enabled(false);GamesClient games;QSignalSpy audio(&games,&GamesClient::audioRequested);games.play("ccleste");games.setTesting(true);games.setActive(true);QVERIFY(!games.enabled());QVERIFY(!games.busy());QVERIFY(!games.controllerConnected());QVERIFY(games.m_controllerWatch.directories().isEmpty());QVERIFY(games.games().isEmpty());QCOMPARE(games.m_monitor.state(),QProcess::NotRunning);QCOMPARE(audio.size(),0);}
    void noControllerCannotRequestAudioOrLaunch(){
        controller(false);GamesClient games;games.setActive(true);QSignalSpy audio(&games,&GamesClient::audioRequested);
        games.play("ccleste");QVERIFY(!games.controllerConnected());QVERIFY(!games.busy());QCOMPARE(audio.size(),0);QCOMPARE(games.m_game.state(),QProcess::NotRunning);QVERIFY(games.problem().contains("Connect a controller"));
    }
    void launchRechecksStaleConnection(){
        GamesClient games;games.setActive(true);QVERIFY(games.controllerConnected());QSignalSpy audio(&games,&GamesClient::audioRequested);
        controller(false);QVERIFY(games.controllerConnected()); // No event-loop turn yet.
        games.play("ccleste");QVERIFY(!games.controllerConnected());QVERIFY(!games.busy());QCOMPARE(audio.size(),0);QCOMPARE(games.m_game.state(),QProcess::NotRunning);
    }
    void inputWorkerOnlyRunsOnActiveConnectedPage(){
        controller(false);GamesClient games;games.setActive(true);QVERIFY(!games.controllerConnected());controller(true);QTRY_VERIFY(games.controllerConnected());
        QTRY_COMPARE(games.m_monitor.state(),QProcess::Running);controller(false);QTRY_VERIFY(!games.controllerConnected());QTRY_COMPARE(games.m_monitor.state(),QProcess::NotRunning);
        controller(true);QTRY_VERIFY(games.controllerConnected());QTRY_COMPARE(games.m_monitor.state(),QProcess::Running);
        games.setActive(false);QVERIFY(!games.m_controllerWatch.directories().isEmpty());QTRY_COMPARE(games.m_monitor.state(),QProcess::NotRunning);QVERIFY(!games.m_navigationRepeat.isActive());
    }
    void idleHotplugNotifiesOnceWithoutPollingOrAutoplay(){
        controller(false);GamesClient games;QSignalSpy arrived(&games,&GamesClient::controllerArrived),audio(&games,&GamesClient::audioRequested);
        QVERIFY(!games.m_controllerWatch.directories().isEmpty());
        controller(true);QTRY_COMPARE(arrived.size(),1);QVERIFY(games.controllerConnected());
        games.checkController();games.updateControllerWatch();QCOMPARE(arrived.size(),1);
        QCOMPARE(games.m_monitor.state(),QProcess::NotRunning);QCOMPARE(audio.size(),0);QVERIFY(!games.busy());
        GamesClient alreadyConnected;QSignalSpy startup(&alreadyConnected,&GamesClient::controllerArrived);
        alreadyConnected.checkController();QCOMPARE(startup.size(),0);
        controller(false);QTRY_VERIFY(!games.controllerConnected());controller(true);QTRY_COMPARE(arrived.size(),2);
    }
    void lastPlayedOrderPersistsOnlyAfterLaunch(){
        QDir().mkpath(dir.filePath("hcl"));write("hcl/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("hcl/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        const auto cleanup=qScopeGuard([&](){QFile::remove(dir.filePath("hcl/game"));});
        GamesClient games;games.play("hcl");games.audioReady(false);QVERIFY(!QFile::exists(games.historyPath()));QCOMPARE(games.games().first().toMap().value("id").toString(),QString("ccleste"));
        games.play("hcl");games.audioReady(true);QTRY_VERIFY(games.status().startsWith("Playing"));QCOMPARE(games.games().first().toMap().value("id").toString(),QString("hcl"));games.stop();QTRY_VERIFY(!games.busy());
        GamesClient reopened;QCOMPARE(reopened.games().first().toMap().value("id").toString(),QString("hcl"));reopened.play("ccleste");reopened.audioReady(true);QTRY_VERIFY(reopened.status().startsWith("Playing"));reopened.stop();QTRY_VERIFY(!reopened.busy());
        GamesClient again;QCOMPARE(again.games().first().toMap().value("id").toString(),QString("ccleste"));QFile file(again.historyPath());QVERIFY(file.open(QIODevice::ReadOnly));const auto saved=file.readAll();QCOMPARE(QJsonDocument::fromJson(saved).object().value("recent").toArray(),QJsonArray({"ccleste","hcl"}));file.close();
        again.refresh();QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),saved);
    }
    void controllerNavigationRequiresNeutralAndStopsWhenInactive(){
        GamesClient games;QSignalSpy actions(&games,&GamesClient::navigationAction);games.setActive(true);QTRY_COMPARE(games.m_monitor.state(),QProcess::Running);
        auto feed=[&](const QStringList &buttons=QStringList{},int y=0){games.handleInput({{"connected",true},{"mapped",true},{"buttons",buttons},{"axes",QVariantList{0,y}}});};
        feed({"a"});QCOMPARE(actions.size(),0);feed();feed({"dpdown"});QCOMPARE(actions.size(),1);QCOMPARE(actions.last().first().toString(),QString("down"));feed({"dpdown"});QCOMPARE(actions.size(),1);QTRY_VERIFY(actions.size()>1);feed();QVERIFY(!games.m_navigationRepeat.isActive());
        actions.clear();feed({"a"});feed({"a"});QCOMPARE(actions.size(),1);QCOMPARE(actions.last().first().toString(),QString("play"));feed();feed({"b"});QCOMPARE(actions.last().first().toString(),QString("back"));
        actions.clear();games.setTesting(true);feed();feed({"a"});QCOMPARE(actions.size(),0);games.setTesting(false);feed({"a"});QCOMPARE(actions.size(),0);feed();feed({},-12);QCOMPARE(actions.last().first().toString(),QString("up"));
        games.setTesting(true);feed();games.setTesting(false);actions.clear();feed({"a"});QCOMPARE(actions.size(),1);QCOMPARE(actions.last().first().toString(),QString("play"));
        games.setActive(false);QVERIFY(!games.m_navigationRepeat.isActive());actions.clear();feed();feed({"a"});QCOMPARE(actions.size(),0);QTRY_COMPARE(games.m_monitor.state(),QProcess::NotRunning);
        games.setActive(true);QTRY_COMPARE(games.m_monitor.state(),QProcess::Running);feed();feed({},12);QVERIFY(games.m_navigationRepeat.isActive());games.handleInput({{"connected",false}});QVERIFY(!games.m_navigationRepeat.isActive());
    }
    void keyboardAndTouchInputDoNotCountAsControllers(){
        GamesClient games;games.setActive(true);QVERIFY(games.controllerConnected());
        write("input/event0/device/capabilities/key","40000000\n");games.play("ccleste");QVERIFY(!games.controllerConnected());QVERIFY(!games.busy());
        write("input/event0/device/capabilities/key","400 0 0 0 0 0\n");games.play("ccleste");QVERIFY(!games.controllerConnected());QVERIFY(!games.busy());
        controller(true);write("input/event0/device/capabilities/abs","30000\n");QVERIFY(games.checkController()); // A digital pad with hat axes is valid.
    }
    void catalogueRejectsPathsAndMissingBinaries(){
        GamesClient games;QCOMPARE(games.games().size(),2);QVERIFY(games.games().first().toMap().value("installed").toBool());QVERIFY(!games.games().last().toMap().value("installed").toBool());
        QSignalSpy audio(&games,&GamesClient::audioRequested);games.play("/bin/sh");games.play("hcl");QCOMPARE(audio.size(),0);QVERIFY(!games.busy());
    }
    void audioMustBeReleasedBeforeLaunch(){
        GamesClient games;QSignalSpy audio(&games,&GamesClient::audioRequested);games.play("ccleste");QCOMPARE(audio.size(),1);QVERIFY(games.busy());QCOMPARE(games.m_game.state(),QProcess::NotRunning);games.audioReady(false);QVERIFY(!games.busy());QCOMPARE(games.m_game.state(),QProcess::NotRunning);
    }
    void startStopAndReturnWithoutIdleMonitor(){
        GamesClient games;QSignalSpy ended(&games,&GamesClient::gameEnded);games.play("ccleste");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        QCOMPARE(games.m_game.arguments(),QStringList{});
        QCOMPARE(games.m_game.processEnvironment().value("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS"),QString("1"));
        QVERIFY(QFileInfo(games.m_game.workingDirectory()+"/data").isSymLink());
        games.stop();QTRY_VERIFY(!games.busy());QCOMPARE(ended.size(),1);QTRY_COMPARE(games.m_monitor.state(),QProcess::NotRunning);QVERIFY(!games.m_kill.isActive());
    }
    void openGwKeepsSettingsInWritableProfile(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto restore=qScopeGuard([&](){write("catalogue.json",original);});
        QDir().mkpath(dir.filePath("opengw/images"));QDir().mkpath(dir.filePath("opengw/sounds"));
        write("opengw/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("opengw/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        auto manifest=QJsonDocument::fromJson(original).object();auto entries=manifest.value("games").toArray();entries.append(QJsonObject{{"id","opengw"},{"title","OpenGW"}});manifest.insert("games",entries);write("catalogue.json",QJsonDocument(manifest).toJson());
        GamesClient games;games.play("opengw");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        const auto profile=games.m_game.workingDirectory();QCOMPARE(games.m_game.processEnvironment().value("OPENGW_DATA_DIR"),profile);
        QVERIFY(QFileInfo(profile+"/images").isSymLink());QVERIFY(QFileInfo(profile+"/sounds").isSymLink());
        QFile settings(profile+"/controls.cfg");QVERIFY(settings.open(QIODevice::WriteOnly));settings.write("music_volume=35\n");settings.close();
        games.stop();QTRY_VERIFY(!games.busy());games.refresh();games.play("opengw");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        QCOMPARE(games.m_game.workingDirectory(),profile);QVERIFY(settings.open(QIODevice::ReadOnly));QCOMPARE(settings.readAll(),QByteArray("music_volume=35\n"));settings.close();games.stop();QTRY_VERIFY(!games.busy());
    }
    void additionalPortsUseWritableProfiles(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto restore=qScopeGuard([&](){write("catalogue.json",original);});
        QJsonArray entries;
        for(const auto &id:{QString("ascentdx"),QString("gunroar")}){
            QDir().mkpath(dir.filePath(id+"/images"));QDir().mkpath(dir.filePath(id+"/sounds"));
            write(id+"/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath(id+"/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
            entries.append(QJsonObject{{"id",id},{"title",id},{"arguments",QJsonArray{"untrusted"}}});
        }
        write("catalogue.json",QJsonDocument(QJsonObject{{"version",1},{"games",entries}}).toJson());
        GamesClient games;QCOMPARE(games.games().size(),2);
        for(const auto &id:{QString("ascentdx"),QString("gunroar")}){
            games.play(id);games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
            const auto profile=games.m_game.workingDirectory();QCOMPARE(games.m_game.arguments(),QStringList{});
            if(id=="ascentdx")QCOMPARE(games.m_game.processEnvironment().value("XDG_DATA_HOME"),profile);
            else {QVERIFY(QDir(profile+"/replay").exists());QVERIFY(QFileInfo(profile+"/sounds").isSymLink());}
            QFile save(profile+"/progress-test");QVERIFY(save.open(QIODevice::WriteOnly));save.write("saved");save.close();
            games.stop();QTRY_VERIFY(!games.busy());games.refresh();games.play(id);games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
            QVERIFY(save.open(QIODevice::ReadOnly));QCOMPARE(save.readAll(),QByteArray("saved"));save.close();games.stop();QTRY_VERIFY(!games.busy());
        }
    }
    void deadCellsRequiresRuntimeAndKeepsPrivateSaves(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto restore=qScopeGuard([&](){write("catalogue.json",original);});
        QDir().mkpath(dir.filePath("deadcells/lib"));write("deadcells/game","#!/bin/sh\nexec sleep 30\n");
        QFile::setPermissions(dir.filePath("deadcells/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("catalogue.json",QJsonDocument(QJsonObject{{"version",1},{"games",QJsonArray{QJsonObject{{"id","deadcells"},{"title","Dead Cells v1.2"},{"requiresData",true},{"arguments",QJsonArray{"untrusted"}}}}}}).toJson());
        GamesClient games;QCOMPARE(games.games().size(),1);QVERIFY(!games.games().first().toMap().value("installed").toBool());
        write("deadcells/engine","fixture");QFile::setPermissions(dir.filePath("deadcells/engine"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("deadcells/res.pak","owned game data");games.refresh();QVERIFY(!games.games().first().toMap().value("installed").toBool());
        write("deadcells/lib/sdl.hdll","runtime fixture");games.refresh();QVERIFY(games.games().first().toMap().value("installed").toBool());
        games.play("deadcells");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        const auto profile=games.m_game.workingDirectory();QCOMPARE(games.m_game.arguments(),QStringList{});
        QVERIFY(QFileInfo(profile+"/res.pak").isSymLink());QDir().mkpath(profile+"/save");
        QFile save(profile+"/save/slot1");QVERIFY(save.open(QIODevice::WriteOnly));save.write("saved");save.close();
        games.stop();QTRY_VERIFY(!games.busy());games.refresh();games.play("deadcells");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        QVERIFY(save.open(QIODevice::ReadOnly));QCOMPARE(save.readAll(),QByteArray("saved"));save.close();games.stop();QTRY_VERIFY(!games.busy());
    }
    void arcadeNeedsBothRomAndEngineAndKeepsItsProfile(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto restore=qScopeGuard([&](){write("catalogue.json",original);});
        QDir().mkpath(dir.filePath("dariusg/roms"));QDir().mkpath(dir.filePath("mame"));
        write("dariusg/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(dir.filePath("dariusg/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("catalogue.json",QJsonDocument(QJsonObject{{"version",1},{"games",QJsonArray{QJsonObject{{"id","dariusg"},{"title","Darius Gaiden"},{"arguments",QJsonArray{"untrusted"}}}}}}).toJson());
        GamesClient games;QCOMPARE(games.games().size(),1);QVERIFY(!games.games().first().toMap().value("installed").toBool());
        write("dariusg/roms/dariusg.zip","fixture");games.refresh();QVERIFY(!games.games().first().toMap().value("installed").toBool());
        write("mame/engine","#!/bin/sh\nexit 0\n");QFile::setPermissions(dir.filePath("mame/engine"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        games.refresh();QVERIFY(!games.games().first().toMap().value("installed").toBool());write("mame/core.so","fixture");
        games.refresh();QVERIFY(games.games().first().toMap().value("installed").toBool());games.play("dariusg");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        QCOMPARE(games.m_game.arguments(),QStringList{});const auto profile=games.m_game.workingDirectory();QVERIFY(profile.endsWith("/saves/dariusg"));
        QFile nvram(profile+"/eeprom-test");QVERIFY(nvram.open(QIODevice::WriteOnly));nvram.write("saved");nvram.close();games.stop();QTRY_VERIFY(!games.busy());
        games.refresh();games.play("dariusg");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        QVERIFY(nvram.open(QIODevice::ReadOnly));QCOMPARE(nvram.readAll(),QByteArray("saved"));nvram.close();games.stop();QTRY_VERIFY(!games.busy());
    }
    void pinballAcceptsBothDataFormatsAndUsesPrivateSettings(){
        QFile catalogue(dir.filePath("catalogue.json"));QVERIFY(catalogue.open(QIODevice::ReadOnly));const auto original=catalogue.readAll();catalogue.close();
        const auto restore=qScopeGuard([&](){write("catalogue.json",original);});
        QDir().mkpath(dir.filePath("pinball"));write("pinball/game","#!/bin/sh\nexec sleep 30\n");write("pinball/engine","fixture");
        for(const auto &name:{"pinball/game","pinball/engine"})QFile::setPermissions(dir.filePath(name),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("catalogue.json",QJsonDocument(QJsonObject{{"version",1},{"games",QJsonArray{QJsonObject{{"id","pinball"},{"title","Space Cadet Pinball"},{"requiresData",true},{"arguments",QJsonArray{"untrusted"}}}}}}).toJson());
        GamesClient games;QVERIFY(!games.games().first().toMap().value("installed").toBool());write("pinball/PINBALL.DAT","fixture");games.refresh();QVERIFY(games.games().first().toMap().value("installed").toBool());
        games.play("pinball");games.audioReady(true);QTRY_COMPARE(games.m_game.state(),QProcess::Running);
        QCOMPARE(games.m_game.arguments(),QStringList{});QCOMPARE(games.m_game.processEnvironment().value("XDG_DATA_HOME"),games.m_game.workingDirectory());QCOMPARE(games.m_game.processEnvironment().value("SDL_RENDER_DRIVER"),QString("opengles2"));games.stop();QTRY_VERIFY(!games.busy());
        QFile::remove(dir.filePath("pinball/PINBALL.DAT"));write("pinball/CADET.DAT","fixture");games.refresh();QVERIFY(games.games().first().toMap().value("installed").toBool());QFile::remove(dir.filePath("pinball/engine"));games.refresh();QVERIFY(!games.games().first().toMap().value("installed").toBool());
    }
    void controllerClassification(){
        QVERIFY(BluetoothAudio::isController({{"Icon","input-gaming"}}));
        QVERIFY(BluetoothAudio::isController({{"Name","Flydigi Vader 5"}}));
        QVERIFY(BluetoothAudio::isController({{"Class",0x2508}}));
        QVERIFY(!BluetoothAudio::isController({{"Icon","phone"},{"UUIDs",QStringList{"0000110b-0000-1000-8000-00805f9b34fb"}}}));
        QVERIFY(!BluetoothAudio::isController({{"Icon","input-keyboard"},{"Name","Bluetooth Controller"}}));
        QVERIFY(!BluetoothAudio::isController({{"Name","Someone's headphones"}}));
    }
    void controllerSetupDoesNotPollWhenDisabled(){
        enabled(false);BluetoothAudio bluetooth;bluetooth.setControllerSetup(true);bluetooth.scanControllers();QVERIFY(!bluetooth.controllerScanning());QVERIFY(bluetooth.controllers().isEmpty());
    }
};
QTEST_GUILESS_MAIN(GamesTests)
#include "games-tests.moc"
