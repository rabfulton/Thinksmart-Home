#include "../recentcontext.h"
#include <QtTest>
#include <QJsonDocument>

class RecentContextTests:public QObject {
    Q_OBJECT
    RecentContext history;
    void exchange(const QString &id,const QString &user,const QString &reply,qint64 now){history.input(id);history.inputText(id,user);history.beginReply("r-"+id);history.replyText("r-"+id,reply);history.completeReply("r-"+id,now);}
private slots:
    void init(){history.clear();}
    void lastTwoAndExpiryNeverRefreshOnRead(){
        exchange("one","First request","First reply",100);exchange("two","Second request","Second reply",200);exchange("three","Third request","Third reply",300);history.finishSession(true,400);
        auto result=history.history(400);QCOMPARE(result.size(),2);QCOMPARE(result[0].toObject().value("user").toString(),QString("Second request"));
        QVERIFY(!history.instructions(400).contains("First request"));QVERIFY(history.instructions(400).contains("not new requests"));
        QCOMPARE(history.history(RecentContext::LifetimeMs+199).size(),2);QCOMPARE(history.history(RecentContext::LifetimeMs+200).size(),1);QVERIFY(history.history(RecentContext::LifetimeMs+300).isEmpty());
        QVERIFY(history.instructions(RecentContext::LifetimeMs+300).isEmpty());
    }
    void lateTranscriptionStaysWithItsCommittedTurn(){
        history.input("first");history.beginReply("answer-1");history.replyText("answer-1","Answer one");history.completeReply("answer-1",100);
        history.input("second");history.beginReply("answer-2");history.replyText("answer-2","Answer two");history.completeReply("answer-2",200);
        history.inputText("second","Request two");history.inputText("first","Request one");history.finishSession(true,250);
        const auto result=history.history(250);QCOMPARE(result.size(),2);QCOMPARE(result[0].toObject().value("user").toString(),QString("Request one"));QCOMPARE(result[0].toObject().value("assistant").toString(),QString("Answer one"));
    }
    void discardUnfinishedCancelledAndFalseActivation(){
        exchange("good","Keep","Kept",100);history.finishSession(true,100);
        exchange("tv","Overheard television","Unwanted reply",200);history.finishSession(false,200);QCOMPARE(history.history(200).size(),1);QVERIFY(!history.instructions(200).contains("television"));
        history.input("partial");history.inputText("partial","Unfinished request");history.beginReply("partial-reply");history.replyText("partial-reply","Interrupted words");history.finishSession(true,300);QCOMPARE(history.history(300).size(),1);
        exchange("cancelled","Interrupted request","Not fully heard",400);history.cancelReply("r-cancelled");history.finishSession(true,450);QCOMPARE(history.history(450).size(),1);
        history.beginReply("greeting");history.replyText("greeting","No user request");history.completeReply("greeting",500);history.finishSession(true,500);QCOMPARE(history.history(500).size(),1);
    }
    void utf8AndJsonAreBounded(){
        const auto longText=QString(10000,QChar(0x20ac));exchange("long",longText,longText,100);history.finishSession(true,100);
        const auto result=history.history(100);QCOMPARE(result.size(),1);const auto user=result[0].toObject().value("user").toString();QVERIFY(user.toUtf8().size()<=RecentContext::MaxTextBytes);QVERIFY(!user.contains(QChar::ReplacementCharacter));QVERIFY(user.endsWith(QChar(0x2026)));
        for(int i=0;i<100;++i)exchange(QString::number(i),QString(10000,'x'),QString(10000,'y'),i+200);
        history.finishSession(true,400);QVERIFY(history.history(400).size()<=2);QVERIFY(QJsonDocument(history.history(400)).toJson(QJsonDocument::Compact).size()<=RecentContext::MaxContextBytes);
    }
    void expirySchedulesOnceAndDropsStoredText(){
        exchange("one","first","answer",100);history.finishSession(true,100);QCOMPARE(history.nextExpiryMs(200),RecentContext::LifetimeMs-100);
        exchange("two","second","answer",200);history.finishSession(true,200);QCOMPARE(history.nextExpiryMs(300),RecentContext::LifetimeMs-200);
        history.expire(RecentContext::LifetimeMs+100);QCOMPARE(history.nextExpiryMs(RecentContext::LifetimeMs+100),100);
        history.expire(RecentContext::LifetimeMs+200);QCOMPARE(history.nextExpiryMs(RecentContext::LifetimeMs+200),qint64(-1));QVERIFY(history.history(300).isEmpty());
    }
    void finalTranscriptReplacesStreamedDeltas(){
        history.input("user");history.inputText("user","question");history.beginReply("reply");history.replyText("reply","hello ",true);history.replyText("reply","hello world",false);history.completeReply("reply",100);history.finishSession(true,100);
        QCOMPARE(history.history(100)[0].toObject().value("assistant").toString(),QString("hello world"));
    }
    void clearDropsBothSavedAndPendingData(){
        exchange("old","Old request","Old reply",100);history.finishSession(true,100);exchange("pending","Pending request","Pending reply",200);
        history.clear();history.finishSession(true,300);QVERIFY(history.instructions(300).isEmpty());
        exchange("new","New request","New reply",400);history.finishSession(true,500);QCOMPARE(history.history(500).size(),1);QVERIFY(!history.instructions(500).contains("Old request"));
        RecentContext restarted;QVERIFY(restarted.instructions(500).isEmpty());
    }
};
QTEST_GUILESS_MAIN(RecentContextTests)
#include "recent-context-tests.moc"
