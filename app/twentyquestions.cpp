#include "twentyquestions.h"
#include "deviceconfig.h"
#include "wordgamedata.h"
#include <QCryptographicHash>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSet>
#include <algorithm>

namespace {
const QList<QPair<QString,int>> quotas{{"synonym",2},{"antonym",2},{"definition",2},{"context",4},{"usage",3},{"connection",3},{"argument",1},{"deduction",1},{"pattern",2}};
const QStringList categories{"Vocabulary","Context","Usage","Connections","Logic"};
const QMap<QString,QString> kindNames{{"synonym","Synonym"},{"antonym","Antonym"},{"definition","Definition"},{"context","Word in context"},{"usage","Usage & grammar"},{"connection","Connections & meanings"},{"ordering","Retired ordering puzzle"},{"argument","Critical reasoning"},{"deduction","Deduction"},{"pattern","Visual pattern"}};
QByteArray resource(const QString &name){QFile f(":/questions/"+name);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
bool integer(const QJsonValue &v,int low,int high){return v.isDouble()&&v.toDouble()==v.toInt(-1)&&v.toInt()>=low&&v.toInt()<=high;}
}
static void initialiseQuestionResources(){Q_INIT_RESOURCE(twenty_questions);}
bool TwentyQuestions::allowed()const{return m_active&&DeviceConfig::enabled("puzzles");}
bool TwentyQuestions::loadBank(){
    initialiseQuestionResources();
    const auto bytes=resource("bank.json");const auto manifest=QJsonDocument::fromJson(resource("manifest.json")).object();
    if(bytes.isEmpty()||QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())!=manifest.value("sha256").toString()){m_error="The question pack is missing or damaged.";return false;}
    const auto bank=QJsonDocument::fromJson(bytes).object();const auto rows=bank.value("questions").toArray();
    if(bank.value("version").toInt()!=1||rows.size()!=manifest.value("count").toInt()||rows.size()>4096){m_error="Unsupported question pack.";return false;}
    for(auto value:rows){
        const auto q=value.toObject();const auto id=q.value("id").toString();QSet<QString> choices{q.value("correct").toString()};
        for(auto x:q.value("distractors").toArray())choices.insert(x.toString());
        if(id.isEmpty()||m_bank.contains(id)||!kindNames.contains(q.value("kind").toString())||!categories.contains(q.value("category").toString())||q.value("prompt").toString().isEmpty()||q.value("explanation").toString().isEmpty()||choices.size()!=4||choices.contains("")||q.value("distractors").toArray().size()!=3){m_bank.clear();m_error="Invalid question pack.";return false;}
        m_bank.insert(id,q);
    }
    for(const auto &quota:quotas){int count=0;for(const auto &q:m_bank)if(q.value("kind").toString()==quota.first&&!q.value("retired").toBool())++count;if(count<quota.second){m_error="Not enough questions for a balanced round.";m_bank.clear();return false;}}
    return true;
}
void TwentyQuestions::setActive(bool active){
    m_active=active&&DeviceConfig::enabled("puzzles");if(!m_active)return;
    if(m_bank.isEmpty()&&!loadBank()){emit changed();return;}
    if(!m_loaded){m_loaded=true;load();if(!m_invalid&&!ready())newRound();}
    emit changed();
}
const QJsonObject TwentyQuestions::question()const{return ready()&&!finished()?m_bank.value(m_cards[m_index].id):QJsonObject();}
QString TwentyQuestions::prompt()const{return question().value("prompt").toString();}
QString TwentyQuestions::category()const{return question().value("category").toString();}
QString TwentyQuestions::kind()const{const auto q=question();return q.value("format").toString(kindNames.value(q.value("kind").toString()));}
int TwentyQuestions::score()const{int n=0;for(const auto &c:m_cards)if(c.answer>=0&&c.options.value(c.answer)==m_bank.value(c.id).value("correct").toString())++n;return n;}
int TwentyQuestions::attempts()const{int n=0;for(const auto &p:m_progress)n+=p.seen;return n;}
int TwentyQuestions::accuracy()const{qint64 seen=0,right=0;for(const auto &p:m_progress){seen+=p.seen;right+=p.correct;}return seen?int(right*100/seen):0;}
int TwentyQuestions::reviewCount()const{int n=0;for(auto it=m_progress.cbegin();it!=m_progress.cend();++it)if(it->review&&!m_bank.value(it.key()).value("retired").toBool())++n;return n;}
int TwentyQuestions::secureCount()const{int n=0;for(const auto &p:m_progress)if(p.streak>=3)++n;return n;}
QString TwentyQuestions::feedback()const{
    if(!answered())return "Take your time. One point for each correct answer; no time limit.";
    const auto &c=m_cards[m_index];const auto correct=question().value("correct").toString();
    return c.options[c.answer]==correct?"Correct — one point!":"The answer is: "+correct;
}
QString TwentyQuestions::explanation()const{return answered()?question().value("explanation").toString():QString();}
QString TwentyQuestions::sourceNotes()const{initialiseQuestionResources();return QString::fromUtf8(resource("SOURCE"));}
QVariantMap TwentyQuestions::reference()const{return answered()?question().value("reference").toObject().toVariantMap():QVariantMap();}
QString TwentyQuestions::source()const{
    if(!answered())return {};
    const auto ref=question().value("reference").toObject();if(!ref.isEmpty())return ref.value("citation").toString();
    const auto s=question().value("source").toString();return s.startsWith("wordnet-")?"Meaning: Princeton WordNet 3.0 · "+s.section(':',1):s=="thinksmart-pattern-v1"?"Original visual pattern · rule checked":s=="thinksmart-logic-v1"?"Original puzzle · solution checked exhaustively":"Original ThinkSmart question · British English";
}
QVariantList TwentyQuestions::sequence()const{return question().value("sequence").toArray().toVariantList();}
QVariantMap TwentyQuestions::answerSymbol()const{return answered()?question().value("symbols").toObject().value(question().value("correct").toString()).toObject().toVariantMap():QVariantMap();}
QString TwentyQuestions::chosenAnswer()const{return answered()?m_cards[m_index].options.value(m_cards[m_index].answer):QString();}
QVariantList TwentyQuestions::options()const{
    QVariantList list;if(!ready()||finished())return list;const auto &c=m_cards[m_index];const auto correct=question().value("correct").toString();
    for(int i=0;i<c.options.size();++i)list<<QVariantMap{{"text",c.options[i]},{"selected",c.answer==i},{"correct",answered()&&c.options[i]==correct},{"symbol",question().value("symbols").toObject().value(c.options[i]).toObject().toVariantMap()}};return list;
}
QVariantList TwentyQuestions::statistics()const{
    QVariantList rows;for(const auto &name:categories){int seen=0,right=0,roundSeen=0,roundRight=0;
        for(auto it=m_progress.cbegin();it!=m_progress.cend();++it)if(m_bank.value(it.key()).value("category").toString()==name){seen+=it->seen;right+=it->correct;}
        for(const auto &c:m_cards)if(c.answer>=0&&m_bank.value(c.id).value("category").toString()==name){++roundSeen;if(c.options[c.answer]==m_bank.value(c.id).value("correct").toString())++roundRight;}
        rows<<QVariantMap{{"category",name},{"seen",seen},{"correct",right},{"accuracy",seen?int(qint64(right)*100/seen):0},{"roundSeen",roundSeen},{"roundCorrect",roundRight}};
    }return rows;
}
void TwentyQuestions::answer(int index){
    if(!allowed()||!ready()||finished()||answered()||index<0||index>3)return;
    auto &c=m_cards[m_index];c.answer=index;auto &p=m_progress[c.id];const bool correct=c.options[index]==question().value("correct").toString();
    if(p.seen<1000000){++p.seen;if(correct)++p.correct;}
    const auto today=QDate::currentDate().toString(Qt::ISODate);
    if(!correct){p.streak=0;p.review=true;}else {if(p.lastDay.isEmpty()||today>p.lastDay)p.streak=qMin(3,p.streak+1);p.review=false;}
    if(today>p.lastDay)p.lastDay=today;
    m_recent.removeAll(c.id);m_recent.append(c.id);while(m_recent.size()>100)m_recent.removeFirst();
    if(m_index==19){m_rounds=qMin(1000000,m_rounds+1);if(m_reviewing)m_reviewBest=qMax(m_reviewBest,score());else m_best=qMax(m_best,score());}
    save();emit changed();
}
void TwentyQuestions::next(){if(!allowed()||!answered())return;++m_index;save();emit changed();}
void TwentyQuestions::newRound(bool review){
    if(!allowed()||m_bank.isEmpty())return;
    if(m_invalid){if(!WordGameData::archive("twentyquestions",m_error)){emit changed();return;}m_progress.clear();m_recent.clear();m_best=m_reviewBest=m_rounds=0;m_invalid=false;}
    QList<Card> cards;QSet<QString> concepts;auto &random=*QRandomGenerator::global();
    for(const auto &quota:quotas){
        QStringList ids;for(auto it=m_bank.cbegin();it!=m_bank.cend();++it)if(it.value().value("kind").toString()==quota.first&&!it.value().value("retired").toBool())ids<<it.key();
        std::shuffle(ids.begin(),ids.end(),random);
        auto priority=[&](const QString &id){return (review&&m_progress.value(id).review?0:100)+(m_recent.contains(id)?20:0);};
        std::stable_sort(ids.begin(),ids.end(),[&](const QString &a,const QString &b){return priority(a)<priority(b);});
        int count=0;for(int pass=0;pass<2&&count<quota.second;++pass)for(const auto &id:ids){
            const auto q=m_bank.value(id);const auto concept=q.value("concept").toString();
            bool used=false;for(const auto &c:cards)if(c.id==id){used=true;break;}
            if(used||(!pass&&concepts.contains(concept)))continue;
            Card card;card.id=id;card.options<<q.value("correct").toString();for(auto d:q.value("distractors").toArray())card.options<<d.toString();std::shuffle(card.options.begin(),card.options.end(),random);
            cards<<card;concepts.insert(concept);if(++count==quota.second)break;
        }
    }
    if(cards.size()!=20){m_error="Could not create a balanced round.";emit changed();return;}
    std::shuffle(cards.begin(),cards.end(),random);m_cards=cards;m_index=0;m_reviewing=review;m_error.clear();save();emit changed();
}
void TwentyQuestions::save(){
    if(!allowed()||!ready())return;QJsonArray cards;for(const auto &c:m_cards)cards.append(QJsonObject{{"id",c.id},{"options",QJsonArray::fromStringList(c.options)},{"answer",c.answer}});
    QJsonObject progress;for(auto it=m_progress.cbegin();it!=m_progress.cend();++it){const auto &p=it.value();progress.insert(it.key(),QJsonObject{{"seen",p.seen},{"correct",p.correct},{"streak",p.streak},{"lastDay",p.lastDay},{"review",p.review}});}
    WordGameData::write("twentyquestions",{{"version",2},{"index",m_index},{"reviewing",m_reviewing},{"cards",cards},{"progress",progress},{"recent",QJsonArray::fromStringList(m_recent)},{"best",m_best},{"reviewBest",m_reviewBest},{"rounds",m_rounds}},m_error);
}
void TwentyQuestions::load(){
    QFile file(WordGameData::savePath("twentyquestions"));if(!file.exists())return;
    auto invalid=[&](){m_invalid=true;m_cards.clear();m_progress.clear();m_recent.clear();m_index=m_best=m_reviewBest=m_rounds=0;m_error="Saved progress could not be loaded. New round will preserve a backup before starting afresh.";};
    if(!file.open(QIODevice::ReadOnly)||file.size()>262144){invalid();return;}
    const auto json=QJsonDocument::fromJson(file.readAll()).object();
    if((json.value("version").toInt()!=1&&json.value("version").toInt()!=2)||!integer(json.value("index"),0,20)||!integer(json.value("best"),0,20)||!integer(json.value("reviewBest"),0,20)||!integer(json.value("rounds"),0,1000000)||!json.value("reviewing").isBool()||!json.value("progress").isObject()){invalid();return;}
    m_index=json.value("index").toInt();m_best=json.value("best").toInt();m_reviewBest=json.value("reviewBest").toInt();m_rounds=json.value("rounds").toInt();m_reviewing=json.value("reviewing").toBool();
    const auto cards=json.value("cards").toArray();if(cards.size()!=20){invalid();return;}QSet<QString> used;QMap<QString,int> counts;
    for(int i=0;i<20;++i){const auto o=cards[i].toObject();Card card;card.id=o.value("id").toString();
        if(!m_bank.contains(card.id)||used.contains(card.id)||!integer(o.value("answer"),-1,3)){invalid();return;}
        used.insert(card.id);const auto kind=m_bank.value(card.id).value("kind").toString();++counts[kind=="ordering"?"argument":kind];card.answer=o.value("answer").toInt();
        if((i<m_index&&card.answer<0)||(i>m_index&&card.answer>=0)){invalid();return;}
        for(auto v:o.value("options").toArray())card.options<<v.toString();QStringList expected;expected<<m_bank.value(card.id).value("correct").toString();for(auto d:m_bank.value(card.id).value("distractors").toArray())expected<<d.toString();
        auto actual=card.options;std::sort(actual.begin(),actual.end());std::sort(expected.begin(),expected.end());if(actual!=expected){invalid();return;}m_cards<<card;
    }
    const bool legacy=counts.value("pattern")==0&&counts.value("argument")==2&&counts.value("deduction")==2;
    for(const auto &q:quotas){const int expected=legacy?(q.first=="pattern"?0:(q.first=="argument"||q.first=="deduction")?2:q.second):q.second;if(counts.value(q.first)!=expected){invalid();return;}}
    const auto progress=json.value("progress").toObject();
    for(auto it=progress.begin();it!=progress.end();++it){const auto o=it.value().toObject();Progress p;
        if(!m_bank.contains(it.key())||!integer(o.value("seen"),1,1000000)||!integer(o.value("correct"),0,o.value("seen").toInt())||!integer(o.value("streak"),0,3)||!o.value("review").isBool()){invalid();return;}
        p.seen=o.value("seen").toInt();p.correct=o.value("correct").toInt();p.streak=o.value("streak").toInt();p.lastDay=o.value("lastDay").toString();p.review=o.value("review").toBool();
        const auto date=QDate::fromString(p.lastDay,Qt::ISODate);
        if(!date.isValid()||date.toString(Qt::ISODate)!=p.lastDay||p.streak>p.correct||(p.review&&p.streak!=0)){invalid();return;}m_progress.insert(it.key(),p);
    }
    for(const auto &c:m_cards)if(c.answer>=0&&!m_progress.contains(c.id)){invalid();return;}
    const bool completed=m_cards[19].answer>=0;
    if((completed&&(m_rounds==0||best()<score()))||(m_rounds==0&&(m_best||m_reviewBest))){invalid();return;}
    const auto recent=json.value("recent").toArray();if(recent.size()>100){invalid();return;}
    for(auto v:recent){const auto id=v.toString();if(!m_bank.contains(id)||m_recent.contains(id)){invalid();return;}m_recent<<id;}
    if(!replaceRetired()){m_invalid=true;m_error="Cannot preserve the old round before replacing retired questions. Free some storage and reopen the game.";}
}

bool TwentyQuestions::replaceRetired(){
    auto cards=m_cards;QSet<QString> used;for(const auto &c:cards)used.insert(c.id);bool changed=false;
    for(auto &c:cards){const auto old=m_bank.value(c.id);if(c.answer>=0||!old.value("retired").toBool())continue;
        const auto kind=old.value("kind")=="ordering"?QString("argument"):QString("deduction");QStringList candidates;
        for(auto it=m_bank.cbegin();it!=m_bank.cend();++it)if(it.value().value("kind")==kind&&!it.value().value("retired").toBool()&&!used.contains(it.key()))candidates<<it.key();
        if(candidates.isEmpty())return false;const auto id=candidates[QRandomGenerator::global()->bounded(int(candidates.size()))];const auto q=m_bank.value(id);
        c.id=id;c.options.clear();c.options<<q.value("correct").toString();for(auto v:q.value("distractors").toArray())c.options<<v.toString();std::shuffle(c.options.begin(),c.options.end(),*QRandomGenerator::global());used.insert(id);changed=true;
    }
    if(!changed)return true;
    const auto path=WordGameData::savePath("twentyquestions");QString backup=path+".before-sourced";for(int i=1;QFile::exists(backup);++i)backup=path+".before-sourced-"+QString::number(i);
    if(!QFile::copy(path,backup))return false;m_cards=cards;save();return m_error.isEmpty();
}
