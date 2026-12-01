#include "../wordfall.h"
#include "../wordgamedata.h"
#include "../deviceconfig.h"
#include "../englishwords.h"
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
    void recognisedWordsAreAccepted_data(){
        QTest::addColumn<QString>("word");QTest::addColumn<int>("points");
        QTest::newRow("earnt")<<QString("earnt")<<65;
        QTest::newRow("rebought")<<QString("rebought")<<134;
        QTest::newRow("rebuy")<<QString("rebuy")<<80;
        QTest::newRow("rebuys")<<QString("rebuys")<<94;
        QTest::newRow("rebuying")<<QString("rebuying")<<134;
        QTest::newRow("dreamt")<<QString("dreamt")<<86;
        QTest::newRow("leant")<<QString("leant")<<65;
    }
    void recognisedWordsAreAccepted(){
        QFETCH(QString,word);QFETCH(int,points);
        seed(QString(56,'.')+word+QString(8-word.size(),'.'));WordFall game;game.setActive(true);QVERIFY(game.ready());
        game.begin(56);for(int i=57;i<56+word.size();++i)game.append(i);
        QCOMPARE(game.word(),word.toUpper());game.submit();
        QCOMPARE(game.tilesLeft(),0);QCOMPARE(game.score(),points);QVERIFY(game.finished());
        game.setActive(false);WordFall restored;restored.setActive(true);QVERIFY(restored.ready());QCOMPARE(restored.score(),points);
    }
    void wildcardProbabilityAndDictionaryMatching(){
        int wildcards=0;for(int roll=0;roll<64;++roll)wildcards+=WordFall::wildcardForRoll(roll);QCOMPARE(wildcards,3);
        QVERIFY(!WordFall::wildcardForRoll(-1));QVERIFY(!WordFall::wildcardForRoll(64));
        auto &words=EnglishWords::instance();QString error;QVERIFY(words.load(error));
        for(const auto &pattern:{QString("c*t"),QString("*at"),QString("ca*"),QString("**t"),QString("***"),QString(15,'*')}){
            const auto match=words.matchingWord(pattern);QCOMPARE(match.size(),pattern.size());QVERIFY(words.contains(match));
            for(int i=0;i<pattern.size();++i)if(pattern[i]!='*')QCOMPARE(match[i],pattern[i]);
        }
        QVERIFY(words.matchingWord("*zzzzzzzzzzzzzz").isEmpty());QVERIFY(words.matchingWord("ca?").isEmpty());
        QVERIFY(words.matchingWord("**").isEmpty());QVERIFY(words.matchingWord(QString(16,'*')).isEmpty());
        QCOMPARE(WordFall::wordScore("c*t"),4);QCOMPARE(WordFall::wordScore("*at"),2);QCOMPARE(WordFall::wordScore("***"),0);
        QVERIFY(!WordFall::findWord(QString(56,'.')+"***.....").isEmpty());
        for(bool endless:{false,true})for(int i=0;i<12;++i){const auto fresh=WordFall::freshBoard(endless);QVERIFY(WordFall::validBoard(fresh));QVERIFY(!WordFall::findWord(fresh).isEmpty());}
    }
    void wildcardsResolveScoreAndSurviveUndoRetryAndResume(){
        const auto initial=QString(56,'.')+"c*t.....";seed(initial);WordFall game;game.setActive(true);QVERIFY(game.ready());QVERIFY(!game.finished());
        QVERIFY(game.cells()[57].toMap().value("wildcard").toBool());QCOMPARE(game.cells()[57].toMap().value("value").toInt(),0);
        game.tap(56);game.tap(57);game.tap(58);QVERIFY(EnglishWords::instance().contains(game.word().toLower()));QVERIFY(!game.word().contains('*'));QCOMPARE(game.selectionScore(),4);
        game.submit();QCOMPARE(game.score(),54);QCOMPARE(game.tilesLeft(),0);QVERIFY(game.finished());QCOMPARE(saved().value("version").toInt(),4);
        QCOMPARE(saved().value("clear").toObject().value("state").toObject().value("lastPattern").toString(),QString("c*t"));
        game.setActive(false);WordFall restored;restored.setActive(true);QVERIFY(restored.ready());QCOMPARE(restored.score(),54);
        restored.undo();QCOMPARE(board(),initial);QCOMPARE(restored.score(),0);restored.hint();QCOMPARE(restored.selectionScore(),4);QVERIFY(!restored.word().contains('*'));
        restored.submit();restored.retry();QCOMPARE(board(),initial);QCOMPARE(restored.score(),0);
        restored.shuffle();QCOMPARE(board().count('*'),1);
    }
    void allWildcardWordsReceiveOnlyClearBonusAndReload(){
        seed(QString(56,'.')+"***.....");WordFall game;game.setActive(true);game.hint();QVERIFY(!game.word().contains('*'));QCOMPARE(game.selectionScore(),0);
        game.submit();QVERIFY(game.finished());QCOMPARE(game.score(),50);QCOMPARE(game.tilesLeft(),0);QCOMPARE(saved().value("clear").toObject().value("state").toObject().value("words").toInt(),1);
        game.setActive(false);WordFall restored;restored.setActive(true);QVERIFY(restored.ready());QVERIFY(restored.finished());QCOMPARE(restored.score(),50);restored.undo();QCOMPARE(board().count('*'),3);
    }
    void unresolvedWildcardsDoNotChangeProgressAndForgedScoresAreRejected(){
        seed(QString(48,'.')+"*qz.....cat.....");WordFall game;game.setActive(true);QVERIFY(!game.finished());game.begin(48);game.append(49);game.append(50);
        QVERIFY(game.word().contains('*'));const auto before=saved();game.submit();QCOMPARE(saved(),before);QVERIFY(game.message().contains("No word"));
        game.cancel();game.begin(56);game.append(57);game.append(58);game.submit();QCOMPARE(game.score(),5);game.setActive(false);
        auto json=saved();auto round=json.value("clear").toObject(),last=round.value("state").toObject();last.insert("lastPattern","***");round.insert("state",last);json.insert("clear",round);
        const auto damaged=QJsonDocument(json).toJson();write(WordGameData::savePath("wordfall"),damaged);WordFall rejected;rejected.setActive(true);QVERIFY(!rejected.ready());
        QFile file(WordGameData::savePath("wordfall"));QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),damaged);
    }
    void scoredVersionOneSaveStillLoads(){
        seed(QString(56,'.')+"cat.....");auto json=saved();auto round=json.value("clear").toObject(),last=round.value("state").toObject();
        last.insert("lastWord","dog");last.insert("lastPoints",5);last.insert("score",5);last.insert("words",1);round.insert("state",last);round.insert("best",5);json.insert("clear",round);
        write(WordGameData::savePath("wordfall"),QJsonDocument(json).toJson());WordFall game;game.setActive(true);QVERIFY(game.ready());QCOMPARE(game.score(),5);
        game.tap(56);game.tap(57);game.tap(58);game.submit();QCOMPARE(game.score(),60);QCOMPARE(saved().value("version").toInt(),4);
    }
    void titanScoresLongestWordAndRetainsItsOwnProgress(){
        const auto initial=QString(48,'.')+"cat.....planet..";
        QDir().mkpath(dir.filePath("puzzles"));const QJsonObject round{{"initial",initial},{"best",0},{"state",state(initial)},{"undo",QJsonArray()}};
        write(WordGameData::savePath("wordfall"),QJsonDocument(QJsonObject{{"version",3},{"mode","titan"},{"titan",round}}).toJson());
        WordFall game;game.setActive(true);QVERIFY(game.ready());QVERIFY(game.titan());QVERIFY(!game.endless());QVERIFY(game.instructions().startsWith("Titan:"));
        QVERIFY(!game.findChild<QTimer *>()->isActive());const auto before=saved();QMetaObject::invokeMethod(&game,"dropLetter");QCOMPARE(saved(),before);
        game.begin(56);for(int i=57;i<=61;++i)game.append(i);QCOMPARE(game.word(),QString("PLANET"));QCOMPARE(game.selectionScore(),6);game.submit();QCOMPARE(game.score(),6);QCOMPARE(game.best(),6);
        game.begin(56);game.append(57);game.append(58);QCOMPARE(game.word(),QString("CAT"));QCOMPARE(game.selectionScore(),3);game.submit();QCOMPARE(game.score(),6);QVERIFY(game.message().contains("Board cleared"));QVERIFY(game.finished());
        game.setActive(false);WordFall restored;restored.setActive(true);QVERIFY(restored.titan());QCOMPARE(restored.score(),6);QCOMPARE(restored.best(),6);
        restored.undo();QCOMPARE(restored.score(),6);QCOMPARE(restored.tilesLeft(),3);restored.undo();QCOMPARE(restored.score(),0);QCOMPARE(restored.best(),6);
        restored.retry();QCOMPARE(board("titan"),initial);QCOMPARE(restored.score(),0);QCOMPARE(restored.best(),6);
        restored.newGame();QCOMPARE(restored.tilesLeft(),64);QCOMPARE(restored.score(),0);QCOMPARE(restored.best(),6);
        restored.setMode("endless");QCOMPARE(restored.best(),0);QVERIFY(restored.instructions().startsWith("Endless:"));restored.setMode("clear");QCOMPARE(restored.best(),0);QVERIFY(restored.instructions().startsWith("Normal:"));
        restored.setMode("titan");QCOMPARE(restored.best(),6);restored.setMode("unknown");QVERIFY(restored.titan());
    }
    void titanWildcardsCountLettersAndScoresAreValidated(){
        const auto initial=QString(56,'.')+"c*t.....";QDir().mkpath(dir.filePath("puzzles"));
        const QJsonObject round{{"initial",initial},{"best",0},{"state",state(initial)},{"undo",QJsonArray()}};
        write(WordGameData::savePath("wordfall"),QJsonDocument(QJsonObject{{"version",3},{"mode","titan"},{"titan",round}}).toJson());
        WordFall game;game.setActive(true);game.hint();QCOMPARE(game.selectionScore(),3);QVERIFY(game.message().contains("3 letters"));QVERIFY(game.instructions().startsWith("Titan:"));game.submit();QCOMPARE(game.score(),3);game.setActive(false);
        WordFall restored;restored.setActive(true);QVERIFY(restored.ready());QCOMPARE(restored.best(),3);restored.setActive(false);
        auto json=saved();auto session=json.value("titan").toObject(),last=session.value("state").toObject();last.insert("lastPoints",4);session.insert("state",last);json.insert("titan",session);
        const auto damaged=QJsonDocument(json).toJson();write(WordGameData::savePath("wordfall"),damaged);WordFall rejected;rejected.setActive(true);QVERIFY(!rejected.ready());
        QFile f(WordGameData::savePath("wordfall"));QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),damaged);
    }
    void versionTwoScoresSurviveAddingTitan(){
        const auto initial=QString(56,'.')+"cat.....";seed(initial);auto json=saved();json.insert("version",2);
        auto normal=json.value("clear").toObject();normal.insert("best",214);json.insert("clear",normal);
        auto endless=normal;endless.insert("best",321);json.insert("endless",endless);
        write(WordGameData::savePath("wordfall"),QJsonDocument(json).toJson());WordFall game;game.setActive(true);QCOMPARE(game.best(),214);
        game.setMode("titan");QCOMPARE(game.best(),0);game.hint();const int longest=game.word().size();game.submit();QCOMPARE(game.best(),longest);
        game.setMode("endless");QCOMPARE(game.best(),321);game.setMode("clear");QCOMPARE(game.best(),214);game.setActive(false);
        WordFall restored;restored.setActive(true);QCOMPARE(restored.best(),214);restored.setMode("endless");QCOMPARE(restored.best(),321);restored.setMode("titan");QCOMPARE(restored.best(),longest);
    }
    void disabledIsInertAndClearStartsPlayable(){
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();WordFall disabled;disabled.setActive(true);disabled.newGame();disabled.setEndless(true);disabled.setMode("titan");disabled.hint();QCOMPARE(disabled.mode(),QString("clear"));QVERIFY(!disabled.ready());QVERIFY(!QFile::exists(WordGameData::savePath("wordfall")));QVERIFY(!disabled.findChild<QTimer *>()->isActive());
        write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();WordFall game;game.setActive(true);QVERIFY(game.ready());QVERIFY(!game.endless());QCOMPARE(game.tilesLeft(),64);QVERIFY(!game.finished());QVERIFY(!game.findChild<QTimer *>()->isActive());game.hint();QVERIFY(game.word().size()>=3);
    }
    void scoringGravityUndoRetryAndResume(){
        const QString initial=QString(48,'.')+"cat.....dog.....";seed(initial);WordFall game;game.setActive(true);
        QCOMPARE(WordFall::wordScore("CAT"),5);QCOMPARE(WordFall::wordScore("QUIZ"),44);QCOMPARE(WordFall::wordScore("APPLE"),27);
        dog(game);QCOMPARE(game.score(),5);QCOMPARE(game.tilesLeft(),3);QCOMPARE(board(),QString(56,'.')+"cat.....");QVERIFY(game.canUndo());
        game.setActive(false);WordFall restored;restored.setActive(true);QCOMPARE(restored.score(),5);QCOMPARE(restored.cells(),game.cells());
        restored.begin(56);restored.append(57);restored.append(58);restored.submit();QVERIFY(restored.finished());QCOMPARE(restored.tilesLeft(),0);QCOMPARE(restored.score(),60);QCOMPARE(restored.best(),60);
        restored.undo();QCOMPARE(restored.tilesLeft(),3);QCOMPARE(restored.score(),5);QCOMPARE(restored.best(),60);restored.retry();QCOMPARE(board(),initial);QCOMPARE(restored.score(),0);QCOMPARE(restored.best(),60);QVERIFY(!restored.canUndo());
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
    void modesRetainIndependentNonzeroBestsAcrossNewRetryAndReload(){
        const auto normalBoard=QString(56,'.')+"dog.....",endlessBoard=QString(56,'.')+"quiz....";
        QDir().mkpath(dir.filePath("puzzles"));
        auto round=[&](const QString &board){return QJsonObject{{"initial",board},{"best",0},{"state",state(board)},{"undo",QJsonArray()}};};
        write(WordGameData::savePath("wordfall"),QJsonDocument(QJsonObject{{"version",2},{"mode","clear"},{"clear",round(normalBoard)},{"endless",round(endlessBoard)}}).toJson());
        WordFall game;game.setActive(true);dog(game);QCOMPARE(game.best(),55);
        game.setEndless(true);QCOMPARE(game.best(),0);game.setPaused(false);game.begin(56);game.append(57);game.append(58);game.append(59);game.submit();QCOMPARE(game.best(),94);
        game.retry();QCOMPARE(game.best(),94);game.newGame();QCOMPARE(game.best(),94);
        game.setEndless(false);QCOMPARE(game.best(),55);game.retry();QCOMPARE(game.best(),55);game.newGame();QCOMPARE(game.best(),55);game.setActive(false);
        WordFall restored;restored.setActive(true);QCOMPARE(restored.best(),55);restored.setEndless(true);QCOMPARE(restored.best(),94);restored.setEndless(false);QCOMPARE(restored.best(),55);
        QCOMPARE(saved().value("clear").toObject().value("best").toInt(),55);QCOMPARE(saved().value("endless").toObject().value("best").toInt(),94);
    }
    void reachingTopEndsEndlessAndUndoPauses(){
        seed(QString(8,'.')+QString(56,'a'),true);WordFall game;game.setActive(true);game.setPaused(false);QMetaObject::invokeMethod(&game,"dropLetter");QVERIFY(game.finished());QVERIFY(game.paused());QVERIFY(!game.findChild<QTimer *>()->isActive());game.undo();QVERIFY(!game.finished());QVERIFY(game.paused());QCOMPARE(game.tilesLeft(),56);
    }
    void clearBonusAndShuffleDeduction_data(){
        QTest::addColumn<bool>("endless");QTest::addColumn<int>("shuffles");
        for(bool endless:{false,true})for(int n=0;n<=6;++n)
            QTest::newRow(qPrintable(QString("%1-%2-shuffles").arg(endless?"endless":"normal").arg(n)))<<endless<<n;
    }
    void clearBonusAndShuffleDeduction(){
        QFETCH(bool,endless);QFETCH(int,shuffles);
        // Identical tiles exercise every button use without random layout assumptions.
        const auto initial=QString(56,'.')+"***.....";seed(initial,endless);
        WordFall game;game.setActive(true);
        for(int i=0;i<shuffles;++i)game.shuffle();
        game.setActive(false);WordFall restored;restored.setActive(true);QVERIFY(restored.ready());
        const int bonus=qMax(0,50-10*shuffles);QCOMPARE(restored.clearBonus(),bonus);
        if(endless)restored.setPaused(false);
        restored.hint();restored.submit();QCOMPARE(restored.tilesLeft(),0);QCOMPARE(restored.score(),bonus);QCOMPARE(restored.best(),bonus);
        QVERIFY(restored.message().contains(QString("+%1 bonus").arg(bonus)));
        restored.submit();QCOMPARE(restored.score(),bonus);
        restored.setActive(false);WordFall completed;completed.setActive(true);QVERIFY(completed.ready());QCOMPARE(completed.score(),bonus);
        completed.undo();QCOMPARE(completed.score(),0);QCOMPARE(completed.tilesLeft(),3);QCOMPARE(completed.clearBonus(),bonus);
        if(endless)completed.setPaused(false);
        completed.hint();completed.submit();QCOMPARE(completed.score(),bonus);QCOMPARE(completed.best(),bonus);
        completed.undo();if(shuffles){completed.undo();QCOMPARE(completed.clearBonus(),qMax(0,50-10*(shuffles-1)));}
        completed.retry();QCOMPARE(completed.score(),0);QCOMPARE(completed.clearBonus(),50);QCOMPARE(board(endless?"endless":"clear"),initial);
        completed.shuffle();completed.newGame();QCOMPARE(completed.clearBonus(),50);QCOMPARE(completed.score(),0);
    }
    void invalidBonusMetadataPreservesTheSave(){
        seed(QString(56,'.')+"cat.....");WordFall game;game.setActive(true);game.hint();game.submit();game.setActive(false);
        const auto good=saved();
        for(const auto &bad:QList<QPair<QString,int>>{{"shufflePenalty",-10},{"shufflePenalty",60},{"shufflePenalty",5},{"lastBonus",-10},{"lastBonus",60},{"lastBonus",5}}){
            auto json=good,round=json.value("clear").toObject(),last=round.value("state").toObject();
            last.insert(bad.first,bad.second);round.insert("state",last);json.insert("clear",round);
            const auto damaged=QJsonDocument(json).toJson();write(WordGameData::savePath("wordfall"),damaged);
            WordFall rejected;rejected.setActive(true);QVERIFY(!rejected.ready());
            QFile file(WordGameData::savePath("wordfall"));QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),damaged);
        }
    }
    void shuffleAllowance_data(){
        QTest::addColumn<QString>("mode");
        for(const auto &mode:{"clear","endless","titan"})QTest::newRow(mode)<<QString(mode);
    }
    void shuffleAllowance(){
        QFETCH(QString,mode);
        const auto initial=QString(56,'.')+"***.....";seed(initial);
        auto json=saved();const auto round=json.value("clear");json.insert("version",4);json.insert("mode",mode);json.insert(mode,round);
        write(WordGameData::savePath("wordfall"),QJsonDocument(json).toJson());
        WordFall game;game.setActive(true);
        for(int left=6;left>0;--left){QCOMPARE(game.shufflesLeft(),left);QVERIFY(game.canShuffle());game.shuffle();}
        QCOMPARE(game.shufflesLeft(),0);QVERIFY(!game.canShuffle());
        const auto exhausted=saved();game.shuffle();QCOMPARE(saved(),exhausted);
        game.undo();QCOMPARE(game.shufflesLeft(),0);QVERIFY(!game.canShuffle());
        game.setActive(false);WordFall restored;restored.setActive(true);QCOMPARE(restored.shufflesLeft(),0);QVERIFY(!restored.canShuffle());
        restored.setMode(mode=="clear"?"titan":"clear");QCOMPARE(restored.shufflesLeft(),6);restored.shuffle();QCOMPARE(restored.shufflesLeft(),5);
        restored.setMode(mode);QCOMPARE(restored.shufflesLeft(),0);
        restored.retry();QCOMPARE(restored.shufflesLeft(),6);QVERIFY(restored.canShuffle());QCOMPARE(board(mode),initial);
        restored.shuffle();QCOMPARE(restored.shufflesLeft(),5);restored.newGame();QCOMPARE(restored.shufflesLeft(),6);
        restored.setActive(false);const auto inactive=saved();restored.shuffle();QCOMPARE(saved(),inactive);
    }
    void legacyShufflePenaltyAndInvalidAllowance(){
        seed(QString(56,'.')+"***.....");auto legacy=saved();auto round=legacy.value("clear").toObject();auto last=round.value("state").toObject();
        last.insert("shufflePenalty",30);round.insert("state",last);legacy.insert("clear",round);
        write(WordGameData::savePath("wordfall"),QJsonDocument(legacy).toJson());
        {WordFall game;game.setActive(true);QCOMPARE(game.shufflesLeft(),3);game.shuffle();QCOMPARE(game.shufflesLeft(),2);}
        for(const auto &bad:QList<QJsonValue>{-1,7,1.5,"6",0}){
            auto json=legacy;auto invalidRound=round;invalidRound.insert("shufflesUsed",bad);json.insert("clear",invalidRound);
            const auto damaged=QJsonDocument(json).toJson();write(WordGameData::savePath("wordfall"),damaged);
            WordFall rejected;rejected.setActive(true);QVERIFY(!rejected.ready());
            QFile file(WordGameData::savePath("wordfall"));QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),damaged);
        }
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
