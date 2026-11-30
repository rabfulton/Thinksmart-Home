#include "../wordguess.h"
#include "../englishwords.h"
#include "../deviceconfig.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonArray>
#include <QCryptographicHash>

class WordGuessTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &path,const QByteArray &bytes){QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));QCOMPARE(file.write(bytes),bytes.size());}
    QJsonObject saved(){QFile file(WordGuess::path());if(!file.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(file.readAll()).object();}
    void seed(){write(WordGuess::path(),R"({"version":1,"answers":"wordguess-v1","mode":"practice","days":{},"practice":{"answer":"apple","draft":"","guesses":[]}})");}
    void type(WordGuess &game,const QString &word){for(QChar c:word)game.typeLetter(QString(c));}
    void clear(WordGuess &game){for(int i=0;i<5;++i)game.backspace();}
private slots:
    void init(){
        QVERIFY(dir.isValid());QFile::remove(dir.filePath("wordguess.json"));qputenv("THINKSMART_PUZZLES_DIR",dir.path().toUtf8());qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("dashboard.json").toUtf8());write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();
    }
    void disabledStaysInert(){
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();const bool loaded=EnglishWords::instance().ready();
        WordGuess game;game.setActive(true);game.newGame();game.typeLetter("A");game.submit();game.hint();
        QVERIFY(!game.ready());QVERIFY(!QFile::exists(WordGuess::path()));QCOMPARE(EnglishWords::instance().ready(),loaded);
    }
    void vocabularyAndRepeatedLetters(){
        QString error;auto &words=EnglishWords::instance();QVERIFY2(words.load(error),qPrintable(error));QVERIFY(words.wordCount()>100000);QVERIFY(words.contains("colour"));QVERIFY(words.contains("apple"));QVERIFY(!words.contains("zzzzz"));QVERIFY(!words.contains("APPLE"));
        QSet<QString> unique;for(const auto &answer:words.answers()){QCOMPARE(answer.size(),5);QVERIFY(words.contains(answer));QVERIFY(!unique.contains(answer));unique.insert(answer);}QVERIFY(unique.size()>1800);
        for(const auto *word:{"earnt","rebought","rebuy","rebuys","rebuying","dreamt","leant","colour","color","centre","center","traveller","traveler","organise","organize"})QVERIFY2(words.contains(word),word);
        QFile answers(":/wordlists/wordguess-v1.txt");QVERIFY(answers.open(QIODevice::ReadOnly));
        QCOMPARE(QCryptographicHash::hash(answers.readAll(),QCryptographicHash::Sha256).toHex(),QByteArray("97d0a518b0e95d7f4ead08f128130dcbf46ee12ad4afc317ffed91b2bdf38981"));
        QCOMPARE(WordGuess::evaluate("allee","apple"),QList<int>({3,2,1,1,3}));
        QCOMPARE(WordGuess::evaluate("papal","apple"),QList<int>({2,2,3,1,2}));
        QCOMPARE(WordGuess::evaluate("eerie","eerie"),QList<int>({3,3,3,3,3}));
    }
    void validationWinKeyboardAndResume(){
        seed();WordGuess game;game.setActive(true);QVERIFY(game.ready());QVERIFY(!game.message().contains("APPLE"));
        type(game,"app");game.submit();QCOMPARE(game.guessCount(),0);QVERIFY(game.message().contains("five"));clear(game);
        type(game,"zzzzz");game.submit();QCOMPARE(game.guessCount(),0);QVERIFY(game.message().contains("word list"));clear(game);
        type(game,"raise");game.submit();QCOMPARE(game.guessCount(),1);type(game,"raise");game.submit();QCOMPARE(game.guessCount(),1);QVERIFY(game.message().contains("already"));clear(game);
        type(game,"APP");game.setActive(false);game.typeLetter("Z");QCOMPARE(game.draft(),QString("app"));
        WordGuess restored;restored.setActive(true);QCOMPARE(restored.draft(),QString("app"));QCOMPARE(restored.guessCount(),1);type(restored,"le");restored.submit();QVERIFY(restored.won());QVERIFY(restored.finished());QCOMPARE(restored.guessCount(),2);QCOMPARE(restored.keyboard().value("A").toInt(),3);QVERIFY(restored.message().contains("APPLE"));
        restored.typeLetter("z");restored.submit();QCOMPARE(restored.guessCount(),2);QVERIFY(restored.draft().isEmpty());QVERIFY(!QFileInfo(WordGuess::path()).permissions().testFlag(QFile::ReadOther));
    }
    void sixGuessesRevealAnswer(){
        seed();WordGuess game;game.setActive(true);for(const auto &guess:{"raise","stare","crane","stone","brave","cloud"}){type(game,guess);game.submit();}
        QCOMPARE(game.guessCount(),6);QVERIFY(game.finished());QVERIFY(!game.won());QVERIFY(game.message().contains("APPLE"));QCOMPARE(game.rows().size(),6);game.backspace();QVERIFY(game.draft().isEmpty());
    }
    void oldModesResumeWithoutLosingOtherRounds(){
        seed();WordGuess first;first.setActive(true);type(first,"raise");first.submit();type(first,"ap");first.setActive(false);
        WordGuess resumed;resumed.setActive(true);QCOMPARE(resumed.guessCount(),1);QCOMPARE(resumed.draft(),QString("ap"));
        const auto oldAnswer=saved().value("practice").toObject().value("answer").toString();resumed.newGame();
        QVERIFY(saved().value("practice").toObject().value("answer").toString()!=oldAnswer);QCOMPARE(resumed.guessCount(),0);QVERIFY(resumed.draft().isEmpty());
        auto legacy=saved();const auto oldPractice=legacy.value("practice").toObject();
        const QJsonObject daily{{"answer","apple"},{"draft","a"},{"guesses",QJsonArray{"raise"}}};
        legacy.insert("mode","daily");legacy.insert("days",QJsonObject{{"2026-11-28",daily}});write(WordGuess::path(),QJsonDocument(legacy).toJson());
        WordGuess migrated;migrated.setActive(true);QCOMPARE(migrated.guessCount(),1);QCOMPARE(migrated.draft(),QString("a"));
        QCOMPARE(saved().value("previousPractice").toObject(),oldPractice);QCOMPARE(saved().value("days"),legacy.value("days"));
        QCOMPARE(saved().value("mode").toString(),QString("practice"));
    }
    void hintsRevealNewInformationAndPersist(){
        seed();WordGuess game;game.setActive(true);type(game,"papal");game.submit();type(game,"a");
        // A and L are misplaced; P is known at position 3. A hint locates a
        // known letter, including the second P, without spending a guess.
        QVERIFY(game.canHint());game.hint();QCOMPARE(game.guessCount(),1);QCOMPARE(game.draft(),QString("a"));
        auto round=saved().value("practice").toObject();auto positions=round.value("hintPositions").toArray();QCOMPARE(positions.size(),1);QVERIFY(positions[0].toInt()!=2);
        const auto firstMessage=game.message();QVERIFY(firstMessage.contains("Positions:"));game.setActive(false);game.hint();QCOMPARE(game.message(),firstMessage);
        WordGuess restored;restored.setActive(true);QCOMPARE(restored.message(),firstMessage);QCOMPARE(restored.draft(),QString("a"));
        int hints=1;while(restored.canHint()&&hints<12){restored.hint();++hints;}QVERIFY(hints<12);QVERIFY(!restored.canHint());QCOMPARE(restored.guessCount(),1);
        round=saved().value("practice").toObject();positions=round.value("hintPositions").toArray();QCOMPARE(positions.size(),4);QSet<int> unique;for(auto p:positions)unique.insert(p.toInt());QCOMPARE(unique.size(),4);
        QVERIFY(round.value("hintLetters").toString().contains('e'));QCOMPARE(restored.keyboard().value("E").toInt(),3);
        const auto exhausted=restored.message();restored.hint();QCOMPARE(restored.message(),exhausted);
        clear(restored);type(restored,"apple");restored.submit();QVERIFY(restored.won());QVERIFY(!restored.canHint());
        restored.newGame();QVERIFY(restored.canHint());QVERIFY(!restored.message().startsWith("Hint:"));
        // A fresh game first reveals a letter, then locates that letter.
        restored.hint();round=saved().value("practice").toObject();QCOMPARE(round.value("hintLetters").toString().size(),1);QVERIFY(round.value("hintPositions").toArray().isEmpty());
        restored.hint();QCOMPARE(saved().value("practice").toObject().value("hintPositions").toArray().size(),1);
    }
    void damagedSaveIsKeptUntilExplicitReplacement(){
        write(WordGuess::path(),"broken save");WordGuess game;game.setActive(true);QVERIFY(!game.ready());QVERIFY(!game.error().isEmpty());game.typeLetter("A");game.submit();QVERIFY(!saved().contains("version"));game.newGame();QVERIFY(game.ready());QVERIFY(game.error().isEmpty());QFile backup(WordGuess::path()+".invalid");QVERIFY(backup.open(QIODevice::ReadOnly));QCOMPARE(backup.readAll(),QByteArray("broken save"));
    }
};
QTEST_MAIN(WordGuessTests)
#include "wordguess-tests.moc"
