#include "../twentyquestions.h"
#include "../puzzles.h"
#include "../wordgamedata.h"
#include "../deviceconfig.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDate>

class TwentyQuestionsTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &path,const QByteArray &bytes){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(bytes),bytes.size());}
    QByteArray saved(){QFile f(WordGameData::savePath("twentyquestions"));return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
    QJsonObject state(){return QJsonDocument::fromJson(saved()).object();}
    int correct(const TwentyQuestions &g){return g.m_cards[g.m_index].options.indexOf(g.question().value("correct").toString());}
    void finish(TwentyQuestions &g,bool allCorrect){for(int i=0;i<20;++i){const int right=correct(g);g.answer(allCorrect||i%2==0?right:(right+1)%4);g.next();}}
private slots:
    void init(){
        QVERIFY(dir.isValid());QDir(dir.filePath("puzzles")).removeRecursively();
        qputenv("THINKSMART_PUZZLES_DIR",dir.filePath("puzzles").toUtf8());qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("dashboard.json").toUtf8());
        write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();
    }
    void disabledAndInactiveAreInert(){
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();TwentyQuestions g;g.setActive(true);g.newRound();g.answer(0);g.next();QVERIFY(!g.ready());QVERIFY(g.m_bank.isEmpty());QVERIFY(!QDir(dir.filePath("puzzles")).exists());
        write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();g.setActive(true);QVERIFY(g.ready());const auto before=saved();g.setActive(false);g.answer(0);g.next();g.newRound();QCOMPARE(saved(),before);
    }
    void roundsHaveTwentyBalancedDistinctQuestions(){
        TwentyQuestions g;g.setActive(true);QVERIFY(g.ready());QVERIFY(g.error().isEmpty());QCOMPARE(g.m_bank.size(),506);
        for(int round=0;round<30;++round){
            QMap<QString,int> counts;QSet<QString> ids,concepts;
            for(const auto &c:g.m_cards){const auto q=g.m_bank[c.id];++counts[q.value("category").toString()];QVERIFY(!q.value("retired").toBool());ids.insert(c.id);concepts.insert(q.value("concept").toString());QCOMPARE(c.options.size(),4);QCOMPARE(QSet<QString>(c.options.begin(),c.options.end()).size(),4);}
            QCOMPARE(ids.size(),20);QCOMPARE(concepts.size(),20);QCOMPARE(counts.value("Vocabulary"),6);QCOMPARE(counts.value("Context"),4);QCOMPARE(counts.value("Usage"),3);QCOMPARE(counts.value("Connections"),3);QCOMPARE(counts.value("Logic"),4);
            g.answer(correct(g));g.newRound();
        }
        QVERIFY(!QFileInfo(WordGameData::savePath("twentyquestions")).permissions().testFlag(QFile::ReadOther));
    }
    void scoreAndCompletionCountOnlyOnce(){
        TwentyQuestions g;g.setActive(true);g.next();QCOMPARE(g.number(),1);g.answer(-1);g.answer(4);QVERIFY(!g.answered());
        for(int i=0;i<20;++i){const int right=correct(g);g.answer(i%2==0?right:(right+1)%4);const auto before=saved();g.answer(right);QCOMPARE(saved(),before);QVERIFY(!g.explanation().isEmpty());QVERIFY(!g.source().isEmpty());
            if(i<19)g.next();
        }
        QCOMPARE(g.score(),10);QCOMPARE(g.best(),10);QCOMPARE(g.rounds(),1);QCOMPARE(g.attempts(),20);QCOMPARE(g.accuracy(),50);QCOMPARE(g.reviewCount(),10);QVERIFY(!g.finished());
        TwentyQuestions restored;restored.setActive(true);QVERIFY(restored.answered());QCOMPARE(restored.score(),10);QCOMPARE(restored.rounds(),1);restored.answer(0);QCOMPARE(restored.rounds(),1);restored.next();QVERIFY(restored.finished());restored.next();QCOMPARE(restored.rounds(),1);
        int seen=0,right=0;for(auto v:restored.statistics()){auto row=v.toMap();seen+=row.value("roundSeen").toInt();right+=row.value("roundCorrect").toInt();}QCOMPARE(seen,20);QCOMPARE(right,10);
        restored.newRound();QCOMPARE(restored.score(),0);QCOMPARE(restored.best(),10);QCOMPARE(restored.attempts(),20);QVERIFY(!restored.finished());
    }
    void visualQuestionsAndOriginalRoundsBothResume(){
        TwentyQuestions g;g.setActive(true);int visual=0;for(const auto &c:g.m_cards)if(g.m_bank[c.id].value("kind")=="pattern")++visual;QCOMPARE(visual,2);
        while(g.kind()!="Visual pattern"){g.answer(correct(g));g.next();}
        QCOMPARE(g.sequence().size(),4);for(const auto &v:g.options())QVERIFY(!v.toMap().value("symbol").toMap().isEmpty());
        g.answer(correct(g));QVERIFY(!g.answerSymbol().isEmpty());QVERIFY(!g.chosenAnswer().isEmpty());TwentyQuestions resumed;resumed.setActive(true);QCOMPARE(resumed.sequence(),g.sequence());QCOMPARE(resumed.options(),g.options());QCOMPARE(resumed.score(),g.score());
        // Re-create the original 20-question composition without a reset or migration.
        g.newRound();int replaced=0;QSet<QString> used;for(const auto &c:g.m_cards)used.insert(c.id);
        for(auto &c:g.m_cards)if(g.m_bank[c.id].value("kind")=="pattern"){
            const auto wanted=replaced++?"deduction":"ordering";
            for(auto it=g.m_bank.cbegin();it!=g.m_bank.cend();++it)if(it.value().value("kind")==wanted&&it.value().value("retired").toBool()&&!used.contains(it.key())){c.id=it.key();c.options.clear();c.options<<it.value().value("correct").toString();for(auto v:it.value().value("distractors").toArray())c.options<<v.toString();used.insert(c.id);break;}
        }
        g.answer(correct(g));const auto before=saved();TwentyQuestions legacy;legacy.setActive(true);QVERIFY(legacy.ready());QCOMPARE(legacy.score(),1);QCOMPARE(legacy.options(),g.options());QVERIFY(QFile::exists(WordGameData::savePath("twentyquestions")+".before-sourced"));for(const auto &c:legacy.m_cards)if(c.answer<0)QVERIFY(!legacy.m_bank[c.id].value("retired").toBool());
    }
    void exactQuestionOrderChoicesAndAnswersResume(){
        TwentyQuestions g;g.setActive(true);g.answer(correct(g));g.next();const auto prompt=g.prompt();const auto options=g.options();const auto before=saved();g.setActive(false);
        TwentyQuestions restored;restored.setActive(true);QCOMPARE(restored.number(),2);QCOMPARE(restored.prompt(),prompt);QCOMPARE(restored.options(),options);QCOMPARE(saved(),before);QCOMPARE(restored.score(),1);QVERIFY(!restored.answered());
        restored.answer((correct(restored)+1)%4);TwentyQuestions again;again.setActive(true);QVERIFY(again.answered());QCOMPARE(again.options(),restored.options());QCOMPARE(again.explanation(),restored.explanation());QCOMPARE(again.attempts(),2);
    }
    void reviewPrioritisesMistakesAndKeepsItsOwnBest(){
        TwentyQuestions g;g.setActive(true);finish(g,false);QCOMPARE(g.best(),10);
        const auto progress=g.m_progress;g.newRound(true);QVERIFY(g.reviewing());QCOMPARE(g.best(),0);int included=0,missed=0;
        for(auto it=progress.cbegin();it!=progress.cend();++it)if(it->review){++missed;for(const auto &c:g.m_cards)if(c.id==it.key())++included;}
        QCOMPARE(included,missed);finish(g,true);QCOMPARE(g.best(),20);g.newRound();QCOMPARE(g.best(),10);QCOMPARE(g.rounds(),2);
        TwentyQuestions restored;restored.setActive(true);QCOMPARE(restored.best(),10);restored.newRound(true);QCOMPARE(restored.best(),20);
    }
    void securityNeedsSeparateDaysAndMistakesResetIt(){
        TwentyQuestions g;g.setActive(true);const auto cards=g.m_cards;const auto id=cards[0].id;const auto yesterday=QDate::currentDate().addDays(-1).toString(Qt::ISODate);
        g.answer(correct(g));QCOMPARE(g.m_progress[id].streak,1);
        auto repeat=[&](){g.m_cards=cards;g.m_index=0;g.answer(correct(g));};
        repeat();QCOMPARE(g.m_progress[id].streak,1);QCOMPARE(g.secureCount(),0);
        g.m_progress[id].lastDay=yesterday;repeat();QCOMPARE(g.m_progress[id].streak,2);g.m_progress[id].lastDay=yesterday;repeat();QCOMPARE(g.secureCount(),1);
        g.m_cards=cards;g.m_index=0;g.answer((correct(g)+1)%4);QCOMPARE(g.m_progress[id].streak,0);QCOMPARE(g.secureCount(),0);QCOMPARE(g.reviewCount(),1);
        repeat();QCOMPARE(g.reviewCount(),0);QCOMPARE(g.m_progress[id].streak,0); // Same-day correction does not establish a secure day.
    }
    void sourcedQuestionsHaveVisibleReferences(){
        TwentyQuestions g;g.setActive(true);int sourced=0;for(const auto &c:g.m_cards)if(g.m_bank[c.id].value("source").toString().startsWith("book:"))++sourced;QCOMPARE(sourced,2);
        while(!g.question().value("source").toString().startsWith("book:")){g.answer(correct(g));g.next();}
        QVERIFY(g.reference().isEmpty());g.answer(correct(g));QVERIFY(g.source().contains("CC BY 4.0"));QVERIFY(!g.reference().value("originalExercise").toString().isEmpty());QVERIFY(!g.reference().value("publishedAnswer").toString().isEmpty());
    }
    void malformedSavesStayUntouchedUntilExplicitReplacement(){
        TwentyQuestions g;g.setActive(true);g.answer(correct(g));const auto valid=state();
        for(const auto &field:{QString("index"),QString("best"),QString("cards"),QString("progress"),QString("version")}){
            auto broken=valid;if(field=="index")broken.insert(field,1.5);else if(field=="best")broken.insert(field,21);else if(field=="cards"){auto cards=broken.value(field).toArray();cards[1]=cards[0];broken.insert(field,cards);}else if(field=="progress")broken.insert(field,QJsonObject());else broken.insert(field,99);
            const auto data=QJsonDocument(broken).toJson();write(WordGameData::savePath("twentyquestions"),data);TwentyQuestions rejected;rejected.setActive(true);QVERIFY(!rejected.ready());QVERIFY(!rejected.error().isEmpty());rejected.answer(0);rejected.next();QCOMPARE(saved(),data);
        }
        TwentyQuestions recovered;recovered.setActive(true);QVERIFY(!recovered.ready());recovered.newRound();QVERIFY(recovered.ready());QCOMPARE(recovered.attempts(),0);QVERIFY(QFile::exists(WordGameData::savePath("twentyquestions")+".invalid"));
    }
    void puzzlePickerAndLifecycle(){
        PuzzlesClient p;p.setActive(true);QCOMPARE(p.games().size(),10);p.selectGame("twentyquestions");QVERIFY(p.ready());QCOMPARE(p.title(),QString("20 Questions"));p.setKeepAwake(true);p.quiz()->answer(0);const auto before=saved();
        p.showSelection();QVERIFY(!p.keepAwake());p.quiz()->newRound();p.quiz()->answer(1);QCOMPARE(saved(),before);p.selectGame("twentyquestions");QVERIFY(p.keepAwake());QVERIFY(p.quiz()->answered());p.selectGame("wordfall");p.quiz()->next();QCOMPARE(saved(),before);
    }
};
QTEST_GUILESS_MAIN(TwentyQuestionsTests)
#include "twentyquestions-tests.moc"
