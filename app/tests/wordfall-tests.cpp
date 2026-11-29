#include "../wordfall.h"
#include "../wordgamedata.h"
#include "../deviceconfig.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QTimer>

class WordFallTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &path,const QByteArray &bytes){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(bytes),bytes.size());}
    QJsonObject saved(){QFile f(WordGameData::savePath("wordfall"));if(!f.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(f.readAll()).object();}
    QJsonObject state(const QString &board){return {{"board",board},{"score",0},{"lastWord",""},{"lastPoints",0},{"words",0},{"over",false}};}
    void seed(const QString &board,bool endless=false){QDir().mkpath(dir.filePath("puzzles"));QJsonObject round{{"initial",board},{"best",0},{"state",state(board)},{"undo",QJsonArray()}};write(WordGameData::savePath("wordfall"),QJsonDocument(QJsonObject{{"version",1},{"mode",endless?"endless":"clear"},{endless?"endless":"clear",round}}).toJson());}
    QString board(const QString &mode="clear"){return saved().value(mode).toObject().value("state").toObject().value("board").toString();}
    void dog(WordFall &game){game.begin(56);game.append(57);game.append(58);game.submit();}
private slots:
    void init(){
        QVERIFY(dir.isValid());QDir(dir.filePath("puzzles")).removeRecursively();qputenv("THINKSMART_PUZZLES_DIR",dir.filePath("puzzles").toUtf8());qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("dashboard.json").toUtf8());write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();
    }
    void lettersFollowEnglishTextFrequencies(){
        // Enumerate every equally likely roll: exact probabilities, no random/flaky sampling.
        std::array<int,26> counts{};
        for(int roll=0;roll<9998;++roll){
            const auto letter=WordFall::letterForRoll(roll);QVERIFY(letter>='a'&&letter<='z');
            ++counts[letter.unicode()-'a'];
        }
        QCOMPARE(counts['e'-'a'],1249);QCOMPARE(counts['q'-'a'],12);QCOMPARE(counts['z'-'a'],9);
        int vowels=0;for(QChar c:QStringLiteral("aeiou"))vowels+=counts[c.unicode()-'a'];QCOMPARE(vowels,3847);
        for(int i=0;i<26;++i){QVERIFY(counts[i]>0);if(i!='e'-'a')QVERIFY(counts[i]<counts['e'-'a']);}
        QVERIFY(WordFall::letterForRoll(-1).isNull());QVERIFY(WordFall::letterForRoll(9998).isNull());
    }
    void disabledIsInertAndClearStartsPlayable(){
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();WordFall disabled;disabled.setActive(true);disabled.newGame();disabled.setEndless(true);disabled.hint();QVERIFY(!disabled.ready());QVERIFY(!QFile::exists(WordGameData::savePath("wordfall")));QVERIFY(!disabled.findChild<QTimer *>()->isActive());
        write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();WordFall game;game.setActive(true);QVERIFY(game.ready());QVERIFY(!game.endless());QCOMPARE(game.tilesLeft(),64);QVERIFY(!game.finished());QVERIFY(!game.findChild<QTimer *>()->isActive());game.hint();QVERIFY(game.word().size()>=3);
    }
    void scoringGravityUndoRetryAndResume(){
        const QString initial=QString(48,'.')+"cat.....dog.....";seed(initial);WordFall game;game.setActive(true);
        QCOMPARE(WordFall::wordScore("CAT"),5);QCOMPARE(WordFall::wordScore("QUIZ"),44);QCOMPARE(WordFall::wordScore("APPLE"),27);
        dog(game);QCOMPARE(game.score(),5);QCOMPARE(game.tilesLeft(),3);QCOMPARE(board(),QString(56,'.')+"cat.....");QVERIFY(game.canUndo());
        game.setActive(false);WordFall restored;restored.setActive(true);QCOMPARE(restored.score(),5);QCOMPARE(restored.cells(),game.cells());
        restored.begin(56);restored.append(57);restored.append(58);restored.submit();QVERIFY(restored.finished());QCOMPARE(restored.tilesLeft(),0);QCOMPARE(restored.score(),10);QCOMPARE(restored.best(),10);
        restored.undo();QCOMPARE(restored.tilesLeft(),3);QCOMPARE(restored.score(),5);QCOMPARE(restored.best(),10);restored.retry();QCOMPARE(board(),initial);QCOMPARE(restored.score(),0);QCOMPARE(restored.best(),10);QVERIFY(!restored.canUndo());
        QVERIFY(!QFileInfo(WordGameData::savePath("wordfall")).permissions().testFlag(QFile::ReadOther));
    }
    void tracingAdjacencyBacktrackingAndInvalidWords(){
        seed(QString(48,'.')+"cat.....dog.....");WordFall game;game.setActive(true);game.begin(48);game.append(57);game.append(56);QCOMPARE(game.word(),QString("COD"));game.append(57);QCOMPARE(game.word(),QString("CO"));game.append(48);QCOMPARE(game.word(),QString("C"));game.append(50);QCOMPARE(game.word(),QString("C"));
        game.begin(57);game.append(56);game.append(48);QCOMPARE(game.word(),QString("ODC"));const auto before=saved();game.submit();QCOMPARE(saved(),before);QCOMPARE(game.score(),0);QVERIFY(!game.canUndo());QVERIFY(game.message().contains("word list"));
        game.setActive(false);game.submit();QCOMPARE(saved(),before);QVERIFY(game.word().isEmpty());
    }
    void modesKeepProgressAndEndlessPauses(){
        const QString initial=QString(48,'.')+"cat.....dog.....";seed(initial);WordFall game;game.setActive(true);dog(game);const auto clear=saved().value("clear");
        game.setEndless(true);QVERIFY(game.endless());QVERIFY(game.paused());QCOMPARE(game.tilesLeft(),24);auto timer=game.findChild<QTimer *>();QVERIFY(!timer->isActive());game.setPaused(false);QVERIFY(timer->isActive());
        QMetaObject::invokeMethod(&game,"dropLetter");QCOMPARE(game.tilesLeft(),25);game.begin(56);QMetaObject::invokeMethod(&game,"dropLetter");QCOMPARE(game.tilesLeft(),25);game.cancel();
        game.setActive(false);QVERIFY(game.paused());QVERIFY(!timer->isActive());const auto before=saved();QMetaObject::invokeMethod(&game,"dropLetter");QCOMPARE(saved(),before);
        game.setActive(true);QVERIFY(game.paused());game.setEndless(false);QCOMPARE(saved().value("clear"),clear);QCOMPARE(game.score(),5);QCOMPARE(game.best(),5);game.setEndless(true);QCOMPARE(game.tilesLeft(),25);QCOMPARE(game.best(),0);
        game.setActive(false);WordFall restored;restored.setActive(true);QVERIFY(restored.endless());QVERIFY(restored.paused());QCOMPARE(restored.tilesLeft(),25);
    }
    void reachingTopEndsEndlessAndUndoPauses(){
        seed(QString(8,'.')+QString(56,'a'),true);WordFall game;game.setActive(true);game.setPaused(false);QMetaObject::invokeMethod(&game,"dropLetter");QVERIFY(game.finished());QVERIFY(game.paused());QVERIFY(!game.findChild<QTimer *>()->isActive());game.undo();QVERIFY(!game.finished());QVERIFY(game.paused());QCOMPARE(game.tilesLeft(),56);
    }
    void gesturesIgnoreCornerJitterAndHandleFastStrokes(){
        QString initial(64,'k');initial.replace(56,3,"cat");seed(initial);WordFall game;game.setActive(true);
        game.pointerPress(.5,.5);game.pointerMove(.95,.65);game.pointerMove(.98,1.04);QCOMPARE(game.selection(),QVariantList{0});
        game.pointerMove(1.23,1.28);QCOMPARE(game.selection(),QVariantList({0,9}));game.pointerMove(1.98,2.04);QCOMPARE(game.selection(),QVariantList({0,9}));game.pointerMove(2.5,2.5);QCOMPARE(game.selection(),QVariantList({0,9,18}));
        game.pointerMove(1.5,1.5);QCOMPARE(game.selection(),QVariantList({0,9}));game.cancel();
        game.pointerPress(7.5,.5);game.pointerMove(7.03,1.02);QCOMPARE(game.selection(),QVariantList{7});game.pointerMove(6.5,1.5);QCOMPARE(game.selection(),QVariantList({7,14}));game.cancel();
        game.pointerPress(.9,.9);game.pointerMove(1.5,.9);QCOMPARE(game.selection(),QVariantList({0,1}));game.cancel();
        game.pointerPress(.9,.9);game.pointerMove(.9,1.5);QCOMPARE(game.selection(),QVariantList({0,8}));game.cancel();
        game.pointerPress(.5,.5);game.pointerMove(3.5,.5);QCOMPARE(game.selection(),QVariantList({0,1,2,3}));game.cancel();
        // A stroke can change direction immediately after reaching a tile.
        game.pointerPress(.5,.5);game.pointerMove(1.5,.5);game.pointerMove(1.5,1.5);game.pointerMove(2.5,2.5);QCOMPARE(game.selection(),QVariantList({0,1,9,18}));game.cancel();
    }
    void repeatedTapsDeselectWithoutSubmitting(){
        seed(QString(48,'.')+"cat.....dog.....");WordFall game;game.setActive(true);
        auto tap=[&](int i){const qreal x=i%8+.5,y=i/8+.5;game.pointerPress(x,y);game.pointerRelease(x+.02,y+.02);};
        tap(56);QCOMPARE(game.word(),QString("D"));tap(56);QVERIFY(game.word().isEmpty());
        tap(56);tap(57);tap(58);QCOMPARE(game.word(),QString("DOG"));QCOMPARE(game.score(),0);tap(57);QCOMPARE(game.word(),QString("D"));tap(57);tap(58);game.submit();QCOMPARE(game.score(),5);
    }
    void endlessSpeedPersistsAndRetryResetsIt(){
        seed(QString(40,'.')+QString(24,'a'),true);auto json=saved();auto session=json.value("endless").toObject();session.insert("activeMs",120000);json.insert("endless",session);write(WordGameData::savePath("wordfall"),QJsonDocument(json).toJson());
        WordFall game;game.setActive(true);QCOMPARE(game.dropInterval(),2000);game.setPaused(false);QCOMPARE(game.findChild<QTimer *>()->interval(),2000);QMetaObject::invokeMethod(&game,"dropLetter");game.setPaused(true);
        QVERIFY(saved().value("endless").toObject().value("activeMs").toDouble()>=120000);WordFall restored;restored.setActive(true);QVERIFY(restored.paused());QCOMPARE(restored.dropInterval(),2000);restored.retry();QCOMPARE(restored.dropInterval(),3000);
        restored.setActive(false);json=saved();session=json.value("endless").toObject();session.insert("activeMs",360000);json.insert("endless",session);write(WordGameData::savePath("wordfall"),QJsonDocument(json).toJson());WordFall capped;capped.setActive(true);QCOMPARE(capped.dropInterval(),1000);
    }
    void damagedSaveIsKeptUntilNew(){
        QDir().mkpath(dir.filePath("puzzles"));write(WordGameData::savePath("wordfall"),"broken");WordFall game;game.setActive(true);QVERIFY(!game.ready());game.retry();game.hint();QVERIFY(saved().isEmpty());game.newGame();QVERIFY(game.ready());QFile f(WordGameData::savePath("wordfall")+".invalid");QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),QByteArray("broken"));
    }
};
QTEST_MAIN(WordFallTests)
#include "wordfall-tests.moc"
