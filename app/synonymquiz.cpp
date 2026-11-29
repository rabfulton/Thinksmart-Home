#include "synonymquiz.h"
#include "wordgamedata.h"
#include "deviceconfig.h"
#include <QFile>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <algorithm>

bool SynonymQuiz::allowed()const{return m_active&&DeviceConfig::enabled("puzzles");}
void SynonymQuiz::setActive(bool active){
    m_active=active&&DeviceConfig::enabled("puzzles");if(!m_active)return;
    if(m_pack.isEmpty())m_pack=WordGameData::pack("synonyms",m_error);
    if(m_pack.isEmpty()){emit changed();return;}
    if(!m_loaded){m_loaded=true;load();if(!m_invalid&&!ready())next();}
    emit changed();
}
QString SynonymQuiz::status()const{return QString("%1 correct · %2 answered").arg(m_correct).arg(m_total);}
QString SynonymQuiz::explanation()const{
    if(!answered())return "Choose the word with a similar meaning.";
    const bool correct=m_options.value(m_selected)==m_question.value("correct").toString();
    return QString("%1%2 → %3.\n\n%4").arg(correct?"Correct! ":"The synonym: ",word(),m_question.value("correct").toString(),m_question.value("definition").toString());
}
QVariantList SynonymQuiz::options()const{
    QVariantList result;for(int i=0;i<m_options.size();++i)result<<QVariantMap{{"text",m_options[i]},{"selected",i==m_selected},{"correct",answered()&&m_options[i]==m_question.value("correct").toString()}};return result;
}
void SynonymQuiz::answer(int index){
    if(!allowed()||!ready()||answered()||index<0||index>=4)return;
    m_selected=index;++m_total;if(m_options[index]==m_question.value("correct").toString())++m_correct;save();emit changed();
}
void SynonymQuiz::next(){
    if(!allowed()||m_pack.isEmpty())return;
    if(m_invalid&&!WordGameData::archive("synonyms",m_error)){emit changed();return;}
    QList<int> candidates;for(int i=0;i<m_pack.size();++i)if(!m_recent.contains(m_pack[i].toObject().value("id").toString()))candidates<<i;
    if(candidates.isEmpty())for(int i=0;i<m_pack.size();++i)candidates<<i;
    m_question=m_pack[candidates[QRandomGenerator::global()->bounded(int(candidates.size()))]].toObject();
    m_options.clear();m_options<<m_question.value("correct").toString();for(auto v:m_question.value("distractors").toArray())m_options<<v.toString();
    std::shuffle(m_options.begin(),m_options.end(),*QRandomGenerator::global());m_selected=-1;m_invalid=false;
    m_recent<<m_question.value("id").toString();while(m_recent.size()>50)m_recent.removeFirst();save();emit changed();
}
void SynonymQuiz::load(){
    QFile file(WordGameData::savePath("synonyms"));if(!file.exists())return;
    auto invalid=[&](){m_invalid=true;m_question={};m_correct=0;m_total=0;m_options.clear();m_recent.clear();m_selected=-1;m_error="Saved quiz could not be loaded. New will keep a backup.";};
    if(!file.open(QIODevice::ReadOnly)||file.size()>16384){invalid();return;}
    const auto json=QJsonDocument::fromJson(file.readAll()).object();
    for(auto value:m_pack)if(value.toObject().value("id")==json.value("question"))m_question=value.toObject();
    if(json.value("version").toInt()!=1||m_question.isEmpty()){invalid();return;}
    for(auto value:json.value("options").toArray())m_options<<value.toString();
    QStringList expected;expected<<m_question.value("correct").toString();for(auto value:m_question.value("distractors").toArray())expected<<value.toString();
    auto sorted=m_options;std::sort(sorted.begin(),sorted.end());std::sort(expected.begin(),expected.end());
    m_selected=json.value("selected").toInt(-2);m_correct=json.value("correct").toInt(-1);m_total=json.value("total").toInt(-1);
    if(sorted!=expected||m_selected < -1||m_selected>3||m_correct<0||m_total<m_correct||m_total>10000000||(m_selected>=0&&m_total==0)){invalid();return;}
    for(auto value:json.value("recent").toArray())m_recent<<value.toString();while(m_recent.size()>50)m_recent.removeFirst();
}
void SynonymQuiz::save(){
    if(!allowed()||!ready())return;
    WordGameData::write("synonyms",{{"version",1},{"question",m_question.value("id")},{"options",QJsonArray::fromStringList(m_options)},{"selected",m_selected},{"correct",m_correct},{"total",m_total},{"recent",QJsonArray::fromStringList(m_recent)}},m_error);
}
