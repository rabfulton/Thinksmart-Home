#include "crosswordgame.h"
#include "wordgamedata.h"
#include "englishwords.h"
#include "deviceconfig.h"
#include <QFile>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <algorithm>

CrosswordGame::CrosswordGame(bool coded,QObject *parent):QObject(parent),m_coded(coded){}
bool CrosswordGame::allowed()const{return m_active&&DeviceConfig::enabled("puzzles");}
void CrosswordGame::choose(const QJsonObject &puzzle){
    m_puzzle=puzzle;m_letters=puzzle.value("letters").toString();m_draft.clear();m_found.clear();m_bonus.clear();m_undo.clear();m_selected=0;m_notice.clear();
    m_alphabet="abcdefghijklmnopqrstuvwxyz";std::shuffle(m_alphabet.begin(),m_alphabet.end(),*QRandomGenerator::global());
    m_given=QString(26,'_');m_assigned=m_given;
    for(QChar c:puzzle.value("givens").toString()){const int i=m_alphabet.indexOf(c);m_given[i]=c;m_assigned[i]=c;}
    m_recent<<puzzle.value("id").toString();while(m_recent.size()>10)m_recent.removeFirst();
    if(m_coded){const auto text=grid();for(QChar c:text)if(c!='.'&&m_given[m_alphabet.indexOf(c)]=='_'){m_selected=m_alphabet.indexOf(c)+1;break;}}
    m_ready=true;
}
void CrosswordGame::setActive(bool value){
    m_active=value&&DeviceConfig::enabled("puzzles");if(!m_active)return;
    if(!EnglishWords::instance().load(m_error)){emit changed();return;}
    if(m_pack.isEmpty())m_pack=WordGameData::pack(gameId(),m_error);
    if(m_pack.isEmpty()){emit changed();return;}
    if(!m_loaded){m_loaded=true;load();if(!m_invalid&&!m_ready)newGame();}
    emit changed();
}
void CrosswordGame::newGame(){
    if(!allowed()||m_pack.isEmpty())return;
    if(m_invalid&&!WordGameData::archive(gameId(),m_error)){emit changed();return;}
    QList<int> candidates;for(int i=0;i<m_pack.size();++i)if(!m_recent.contains(m_pack[i].toObject().value("id").toString()))candidates<<i;
    if(candidates.isEmpty())for(int i=0;i<m_pack.size();++i)candidates<<i;
    choose(m_pack[candidates[QRandomGenerator::global()->bounded(int(candidates.size()))]].toObject());
    m_invalid=false;save();emit changed();
}
bool CrosswordGame::finished()const{
    if(!m_ready)return false;
    if(!m_coded)return m_found.size()==wordSlots().size();
    for(QChar c:grid())if(c!='.'&&m_assigned[m_alphabet.indexOf(c)]!=c)return false;
    return true;
}
QVariantList CrosswordGame::cells()const{
    QVariantList result;const auto text=grid();QSet<int> shown;
    if(!m_coded)for(auto value:wordSlots()){const auto s=value.toObject();if(!m_found.contains(s.value("word").toString()))continue;for(int i=0;i<s.value("word").toString().size();++i)shown.insert((s.value("y").toInt()+i*s.value("dy").toInt())*columns()+s.value("x").toInt()+i*s.value("dx").toInt());}
    for(int i=0;i<text.size();++i){const QChar c=text[i];const int code=c=='.'?0:m_alphabet.indexOf(c)+1;
        const QString letter=c=='.'?QString():m_coded?(m_assigned[code-1]=='_'?QString():QString(m_assigned[code-1]).toUpper()):shown.contains(i)?QString(c).toUpper():QString();
        result<<QVariantMap{{"open",c!='.'},{"letter",letter},{"code",m_coded?code:0},{"selected",m_coded&&code&&code==m_selected},{"given",m_coded&&code&&m_given[code-1]!='_'}};
    }return result;
}
QVariantMap CrosswordGame::keyboard()const{QVariantMap result;if(m_coded)for(int i=0;i<m_assigned.size();++i)if(m_assigned[i]!='_')result.insert(QString(m_assigned[i]).toUpper(),m_given[i]=='_'?2:3);return result;}
QString CrosswordGame::status()const{
    if(!m_ready)return "Choose New to start.";
    if(!m_coded)return QString("%1/%2 words · %3 bonus").arg(m_found.size()).arg(wordSlots().size()).arg(m_bonus.size());
    QSet<QChar> unique;for(QChar c:grid())if(c!='.')unique.insert(c);int filled=0;for(QChar c:unique)if(m_assigned[m_alphabet.indexOf(c)]!='_')++filled;
    return QString("%1/%2 letters assigned%3").arg(filled).arg(unique.size()).arg(m_selected?QString(" · code %1").arg(m_selected):QString());
}
QString CrosswordGame::message()const{return !m_notice.isEmpty()?m_notice:finished()?"Puzzle complete!":m_coded?"Tap a numbered square, then a letter. Matching numbers fill together.":"Make words using each letter at most once. Extra words earn bonuses.";}
void CrosswordGame::selectCell(int index){if(!allowed()||!m_ready||!m_coded||index<0||index>=grid().size()||grid()[index]=='.')return;m_selected=m_alphabet.indexOf(grid()[index])+1;m_notice.clear();save();emit changed();}
void CrosswordGame::checkpoint(){m_undo<<m_assigned;while(m_undo.size()>64)m_undo.removeFirst();}
void CrosswordGame::typeLetter(const QString &letter){
    const auto text=letter.toLower();if(!allowed()||!m_ready||finished()||text.size()!=1||text[0]<'a'||text[0]>'z')return;
    if(!m_coded){if(!m_letters.contains(text)||m_draft.contains(text))return;m_draft+=text;}
    else{
        if(!m_selected)return;const int index=m_selected-1;
        if(m_given[index]!='_'){m_notice="That letter is given. Select another number.";emit changed();return;}
        const int used=m_assigned.indexOf(text[0]);if(used>=0&&used!=index){m_notice=QString("%1 is already assigned to %2. Erase it there first.").arg(text.toUpper()).arg(used+1);emit changed();return;}
        if(m_assigned[index]==text[0])return;checkpoint();m_assigned[index]=text[0];
    }
    m_notice.clear();save();emit changed();
}
void CrosswordGame::backspace(){
    if(!allowed()||!m_ready||finished())return;
    if(m_coded){if(!m_selected||m_given[m_selected-1]!='_'||m_assigned[m_selected-1]=='_')return;checkpoint();m_assigned[m_selected-1]='_';}
    else {if(m_draft.isEmpty())return;m_draft.chop(1);}
    m_notice.clear();save();emit changed();
}
void CrosswordGame::submit(){
    if(!allowed()||!m_ready||finished())return;
    if(m_coded){int wrong=0,blank=0;for(int i=0;i<26;++i)if(grid().contains(m_alphabet[i])){if(m_assigned[i]=='_')++blank;else if(m_assigned[i]!=m_alphabet[i])++wrong;}m_notice=QString("%1 unassigned · %2 need changing.").arg(blank).arg(wrong);}
    else{
        bool target=false;for(auto value:wordSlots())if(value.toObject().value("word")==m_draft)target=true;
        if(m_draft.size()<3)m_notice="Use at least three letters.";
        else if(m_found.contains(m_draft)||m_bonus.contains(m_draft))m_notice="You already found that word.";
        else if(target){m_found<<m_draft;m_notice="Found "+m_draft.toUpper()+"!";m_draft.clear();}
        else if(EnglishWords::instance().contains(m_draft)){m_bonus<<m_draft;m_notice="Bonus word: "+m_draft.toUpper();m_draft.clear();}
        else m_notice="Not in the word list.";
    }save();emit changed();
}
void CrosswordGame::hint(){
    if(!allowed()||!m_ready||finished())return;
    if(!m_coded){for(auto value:wordSlots()){const auto word=value.toObject().value("word").toString();if(!m_found.contains(word)){m_found<<word;m_notice="Hint: "+word.toUpper();break;}}}
    else {for(QChar c:grid())if(c!='.'){const int index=m_alphabet.indexOf(c);if(m_assigned[index]==c)continue;checkpoint();const int used=m_assigned.indexOf(c);if(used>=0)m_assigned[used]='_';m_assigned[index]=c;m_selected=index+1;m_notice=QString("Hint: %1 = %2").arg(index+1).arg(QString(c).toUpper());break;}}
    save();emit changed();
}
void CrosswordGame::undo(){if(!allowed()||!m_coded||m_undo.isEmpty())return;m_assigned=m_undo.takeLast();m_notice.clear();save();emit changed();}
void CrosswordGame::shuffle(){if(!allowed()||!m_ready||m_coded)return;std::shuffle(m_letters.begin(),m_letters.end(),*QRandomGenerator::global());save();emit changed();}
bool CrosswordGame::validAssignment(const QString &text)const{
    if(text.size()!=26)return false;QString used;
    for(int i=0;i<26;++i){QChar c=text[i];if(m_given[i]!='_'&&m_given[i]!=c)return false;if(c=='_')continue;if(c<'a'||c>'z'||used.contains(c)||!grid().contains(m_alphabet[i]))return false;used+=c;}return true;
}
void CrosswordGame::load(){
    QFile file(WordGameData::savePath(gameId()));if(!file.exists())return;
    auto invalid=[&](){m_invalid=true;m_ready=false;m_error="Saved puzzle could not be loaded. New will keep a backup.";};
    if(!file.open(QIODevice::ReadOnly)||file.size()>128*1024){invalid();return;}
    const auto json=QJsonDocument::fromJson(file.readAll()).object();
    if(json.value("version").toInt()!=1){invalid();return;}
    QJsonObject puzzle;for(auto value:m_pack)if(value.toObject().value("id")==json.value("pack"))puzzle=value.toObject();
    if(puzzle.isEmpty()){invalid();return;}choose(puzzle);
    m_recent.clear();for(auto value:json.value("recent").toArray())m_recent<<value.toString();while(m_recent.size()>10)m_recent.removeFirst();
    if(m_coded){
        const auto alphabet=json.value("alphabet").toString();QString sorted=alphabet;std::sort(sorted.begin(),sorted.end());
        if(sorted!="abcdefghijklmnopqrstuvwxyz"){invalid();return;}m_alphabet=alphabet;m_given=QString(26,'_');
        const auto currentGivens=puzzle.value("givens").toString(),previousGivens=puzzle.value("previousGivens").toString(currentGivens);
        const auto savedGivens=json.value("givens").toString(previousGivens);
        if(savedGivens!=previousGivens&&savedGivens!=currentGivens){invalid();return;}
        for(QChar c:savedGivens)m_given[m_alphabet.indexOf(c)]=c;
        m_assigned=json.value("assigned").toString();if(!validAssignment(m_assigned)){invalid();return;}
        m_selected=json.value("selected").toInt();if(m_selected<0||m_selected>26||(m_selected&&!grid().contains(m_alphabet[m_selected-1]))){invalid();return;}
        const auto history=json.value("undo").toArray();if(history.size()>64){invalid();return;}for(auto value:history){if(!validAssignment(value.toString())){invalid();return;}m_undo<<value.toString();}
        // A vocabulary expansion can require extra fixed clues without changing
        // a board's answer or ID. Keep other guesses and apply clues to Undo too.
        auto applyClues=[&](QString &assigned){for(QChar c:puzzle.value("givens").toString()){
            const int index=m_alphabet.indexOf(c),used=assigned.indexOf(c);
            if(used>=0&&used!=index)assigned[used]='_';assigned[index]=c;
        }};
        applyClues(m_assigned);for(auto &assigned:m_undo)applyClues(assigned);
        for(QChar c:puzzle.value("givens").toString())m_given[m_alphabet.indexOf(c)]=c;
    }else{
        m_letters=json.value("letters").toString();QString a=m_letters,b=puzzle.value("letters").toString();std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());if(a!=b){invalid();return;}
        m_draft=json.value("draft").toString();QString used;for(QChar c:m_draft){if(!m_letters.contains(c)||used.contains(c)){invalid();return;}used+=c;}
        QStringList targets;for(auto value:wordSlots())targets<<value.toObject().value("word").toString();
        for(auto value:json.value("found").toArray()){auto word=value.toString();if(!targets.contains(word)||m_found.contains(word)){invalid();return;}m_found<<word;}
        for(auto value:json.value("bonus").toArray()){auto word=value.toString();QString unique;for(QChar c:word){if(!m_letters.contains(c)||unique.contains(c)){invalid();return;}unique+=c;}if(word.size()<3||!EnglishWords::instance().contains(word)||targets.contains(word)||m_bonus.contains(word)){invalid();return;}m_bonus<<word;}
    }
}
void CrosswordGame::save(){
    if(!allowed()||!m_ready||m_invalid)return;
    QJsonObject state{{"version",1},{"pack",m_puzzle.value("id")},{"recent",QJsonArray::fromStringList(m_recent)}};
    if(m_coded){state.insert("givens",m_puzzle.value("givens"));state.insert("alphabet",m_alphabet);state.insert("assigned",m_assigned);state.insert("selected",m_selected);state.insert("undo",QJsonArray::fromStringList(m_undo));}
    else{state.insert("letters",m_letters);state.insert("draft",m_draft);state.insert("found",QJsonArray::fromStringList(m_found));state.insert("bonus",QJsonArray::fromStringList(m_bonus));}
    WordGameData::write(gameId(),state,m_error);
}
