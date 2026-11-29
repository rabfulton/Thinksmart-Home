#include "wordguess.h"
#include "englishwords.h"
#include "deviceconfig.h"
#include <QDate>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QSaveFile>

WordGuess::WordGuess(QObject *parent):QObject(parent){}
QString WordGuess::path(){return qEnvironmentVariable("THINKSMART_PUZZLES_DIR",QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/puzzles")+"/wordguess.json";}
bool WordGuess::allowed()const{return m_active&&DeviceConfig::enabled("puzzles");}
bool WordGuess::letters(const QString &word,int min,int max){if(word.size()<min||word.size()>max)return false;for(QChar c:word)if(c<'a'||c>'z')return false;return true;}
bool WordGuess::won()const{return m_ready&&!m_round.guesses.isEmpty()&&m_round.guesses.last()==m_round.answer;}
bool WordGuess::finished()const{return m_ready&&(won()||m_round.guesses.size()==6);}
QString WordGuess::status()const{return QString("%1/6 guesses").arg(guessCount());}
QString WordGuess::message()const{
    if(won())return QString("Solved in %1/6 — %2").arg(guessCount()).arg(m_round.answer.toUpper());
    if(finished())return "The word was "+m_round.answer.toUpper();
    return !m_notice.isEmpty()?m_notice:!hintText().isEmpty()?hintText():QString("Find the five-letter word in six guesses.");
}
QList<int> WordGuess::evaluate(const QString &guess,const QString &answer){
    if(!letters(guess,5,5)||!letters(answer,5,5))return {};
    QList<int> marks(5,1);int remaining[26]{};
    for(int i=0;i<5;++i)if(guess[i]==answer[i])marks[i]=3;else ++remaining[answer[i].unicode()-'a'];
    for(int i=0;i<5;++i)if(marks[i]!=3){int &count=remaining[guess[i].unicode()-'a'];if(count){marks[i]=2;--count;}}
    return marks;
}
QVariantList WordGuess::rows()const{
    QVariantList result;
    for(int row=0;row<6;++row){QVariantList cells;const bool entered=row<guessCount();const QString text=entered?m_round.guesses[row]:row==guessCount()?m_round.draft:QString();const auto marks=entered?evaluate(text,m_round.answer):QList<int>();
        for(int i=0;i<5;++i)cells<<QVariantMap{{"letter",i<text.size()?QString(text[i]).toUpper():QString()},{"mark",entered?marks.value(i):0},{"active",m_ready&&!finished()&&row==guessCount()}};
        result<<QVariant(cells);
    }return result;
}
QVariantMap WordGuess::keyboard()const{
    QVariantMap result;
    for(QChar c:m_round.hintLetters)result.insert(QString(c).toUpper(),2);
    for(int pos:m_round.hintPositions)result.insert(QString(m_round.answer[pos]).toUpper(),3);
    for(const auto &guess:m_round.guesses){const auto marks=evaluate(guess,m_round.answer);for(int i=0;i<5;++i){const auto key=QString(guess[i]).toUpper();result.insert(key,qMax(result.value(key).toInt(),marks[i]));}}
    return result;
}
QList<int> WordGuess::positionalHints()const{
    QList<int> known=m_round.hintPositions,result;
    for(const auto &guess:m_round.guesses){const auto marks=evaluate(guess,m_round.answer);for(int i=0;i<5;++i)if(marks[i]==3&&!known.contains(i))known<<i;}
    const auto keys=keyboard();
    for(int i=0;i<m_round.answer.size();++i)if(!known.contains(i)&&keys.value(QString(m_round.answer[i]).toUpper()).toInt()>=2)result<<i;
    return result;
}
QString WordGuess::letterHints()const{
    QString result;const auto keys=keyboard();
    for(QChar c:m_round.answer)if(keys.value(QString(c).toUpper()).toInt()<2&&!result.contains(c))result+=c;
    return result;
}
bool WordGuess::canHint()const{return allowed()&&m_ready&&!m_invalid&&!finished()&&(!positionalHints().isEmpty()||!letterHints().isEmpty());}
QString WordGuess::hintText()const{
    QStringList letters,positions;
    for(QChar c:m_round.hintLetters)letters<<QString(c).toUpper();
    for(int pos:m_round.hintPositions)positions<<QString("%1=%2").arg(pos+1).arg(QString(m_round.answer[pos]).toUpper());
    QStringList clues;
    if(!letters.isEmpty())clues<<"Contains: "+letters.join(", ")+".";
    if(!positions.isEmpty())clues<<"Positions: "+positions.join(", ")+".";
    return clues.isEmpty()?QString():"Hint: "+clues.join(" ");
}
void WordGuess::hint(){
    if(!canHint())return;
    const auto positions=positionalHints();
    if(!positions.isEmpty())m_round.hintPositions<<positions[QRandomGenerator::global()->bounded(int(positions.size()))];
    else {const auto letters=letterHints();m_round.hintLetters+=letters[QRandomGenerator::global()->bounded(int(letters.size()))];}
    m_notice.clear();save();emit changed();
}
WordGuess::Round WordGuess::freshRound(){
    const auto &words=EnglishWords::instance().answers();QStringList candidates;
    for(const auto &word:words)if(word!=m_round.answer&&!m_recent.contains(word))candidates<<word;
    if(candidates.isEmpty())candidates=words;
    Round round;round.answer=candidates[QRandomGenerator::global()->bounded(int(candidates.size()))];
    m_recent<<round.answer;while(m_recent.size()>50)m_recent.removeFirst();return round;
}
void WordGuess::setActive(bool active){
    m_active=active&&DeviceConfig::enabled("puzzles");if(!m_active)return;
    if(!EnglishWords::instance().load(m_error)){emit changed();return;}
    if(!m_loaded){m_loaded=true;load();if(m_invalid){emit changed();return;}if(m_round.answer.isEmpty())m_round=freshRound();m_ready=true;save();}
    emit changed();
}
void WordGuess::typeLetter(const QString &letter){
    if(!allowed()||!m_ready||m_invalid||finished())return;
    const auto lower=letter.toLower();if(!letters(lower,1,1)||m_round.draft.size()==5)return;
    m_round.draft+=lower;m_notice.clear();save();emit changed();
}
void WordGuess::backspace(){if(!allowed()||!m_ready||m_invalid||finished()||m_round.draft.isEmpty())return;m_round.draft.chop(1);m_notice.clear();save();emit changed();}
void WordGuess::submit(){
    if(!allowed()||!m_ready||m_invalid||finished())return;
    const auto guess=m_round.draft;
    if(guess.size()!=5)m_notice="Enter five letters.";
    else if(!EnglishWords::instance().contains(guess))m_notice="Not in the word list.";
    else if(m_round.guesses.contains(guess))m_notice="You have already tried that word.";
    else {m_round.guesses<<guess;m_round.draft.clear();m_notice.clear();save();}
    emit changed();
}
void WordGuess::newGame(){
    if(!allowed()||!EnglishWords::instance().ready())return;
    if(m_invalid){QString backup=path()+".invalid";for(int i=1;QFile::exists(backup);++i)backup=path()+".invalid-"+QString::number(i);if(!QFile::copy(path(),backup)){m_error="Cannot preserve the damaged Word Guess save.";emit changed();return;}m_invalid=false;m_ready=false;m_saved={};m_recent.clear();}
    m_round=freshRound();m_loaded=true;m_ready=true;m_notice.clear();save();emit changed();
}
QJsonObject WordGuess::encode(const Round &r){
    QJsonArray positions;for(int pos:r.hintPositions)positions<<pos;
    return {{"answer",r.answer},{"draft",r.draft},{"guesses",QJsonArray::fromStringList(r.guesses)},{"hintLetters",r.hintLetters},{"hintPositions",positions}};
}
bool WordGuess::decode(const QJsonObject &json,Round &round)const{
    round.answer=json.value("answer").toString();round.draft=json.value("draft").toString();const auto guesses=json.value("guesses");
    if(!EnglishWords::instance().isAnswer(round.answer)||!json.value("draft").isString()||!letters(round.draft,0,5)||!guesses.isArray()||guesses.toArray().size()>6)return false;
    for(const auto &value:guesses.toArray()){const auto word=value.toString();if(!letters(word,5,5)||!EnglishWords::instance().contains(word)||round.guesses.contains(word)||round.guesses.contains(round.answer))return false;round.guesses<<word;}
    round.hintLetters=json.value("hintLetters").toString();
    if((json.contains("hintLetters")&&!json.value("hintLetters").isString())||!letters(round.hintLetters,0,5))return false;
    QString seen;for(QChar c:round.hintLetters){if(!round.answer.contains(c)||seen.contains(c))return false;seen+=c;}
    if(json.contains("hintPositions")&&!json.value("hintPositions").isArray())return false;
    for(const auto &value:json.value("hintPositions").toArray()){const int pos=value.toInt(-1);if(!value.isDouble()||value.toDouble()!=pos||pos<0||pos>=5||round.hintPositions.contains(pos))return false;round.hintPositions<<pos;}
    return (round.guesses.size()<6&&!round.guesses.contains(round.answer))||round.draft.isEmpty();
}
void WordGuess::load(){
    QFile file(path());if(!file.exists())return;
    QJsonParseError parse;QJsonObject json;
    if(file.open(QIODevice::ReadOnly)&&file.size()<=2*1024*1024)json=QJsonDocument::fromJson(file.readAll(),&parse).object();else parse.error=QJsonParseError::IllegalValue;
    bool valid=parse.error==QJsonParseError::NoError&&json.value("version").toInt()==1&&json.value("answers")=="wordguess-v1"&&(json.value("mode")=="daily"||json.value("mode")=="practice")&&json.value("days").isObject();
    Round practice;const bool hasPractice=json.value("practice").isObject();
    if(hasPractice&&!decode(json.value("practice").toObject(),practice))valid=false;
    if(json.value("mode")=="practice"&&!hasPractice)valid=false;
    const auto entries=json.value("days").toObject();
    for(auto i=entries.begin();i!=entries.end();++i){Round round;if(!QDate::fromString(i.key(),Qt::ISODate).isValid()||!decode(i.value().toObject(),round)){valid=false;break;}}
    if(!valid){m_invalid=true;m_error="Saved Word Guess could not be loaded. New will keep a backup.";return;}
    m_saved=json;
    if(json.value("mode")=="daily"){
        // Resume the previously selected daily round; retain both old modes' saves.
        if(hasPractice)m_saved.insert("previousPractice",json.value("practice"));
        if(!entries.isEmpty())decode(entries.value(entries.keys().last()).toObject(),m_round);
    }else m_round=practice;
    for(const auto &value:json.value("recentPractice").toArray()){auto word=value.toString();if(EnglishWords::instance().isAnswer(word))m_recent<<word;}
    if(!m_round.answer.isEmpty()&&!m_recent.contains(m_round.answer))m_recent<<m_round.answer;
    while(m_recent.size()>50)m_recent.removeFirst();
}
void WordGuess::save(){
    if(!allowed()||!m_ready||m_invalid)return;
    // Keep the additive v1 format readable by the previous dashboard for rollback.
    QJsonObject json=m_saved;
    json.insert("version",1);json.insert("answers","wordguess-v1");json.insert("mode","practice");
    if(!json.contains("days"))json.insert("days",QJsonObject());
    json.insert("practice",encode(m_round));json.insert("recentPractice",QJsonArray::fromStringList(m_recent));
    const auto folder=QFileInfo(path()).absolutePath();bool ok=QDir().mkpath(folder);QFile::setPermissions(folder,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QSaveFile file(path());const auto bytes=QJsonDocument(json).toJson(QJsonDocument::Compact);
    ok=ok&&file.open(QIODevice::WriteOnly)&&file.setPermissions(QFile::ReadOwner|QFile::WriteOwner)&&file.write(bytes)==bytes.size()&&file.commit();m_error=ok?QString():QString("Cannot save Word Guess progress. Check available storage.");
}
