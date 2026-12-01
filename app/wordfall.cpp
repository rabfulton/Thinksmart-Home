#include "wordfall.h"
#include "deviceconfig.h"
#include "englishwords.h"
#include "wordgamedata.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QTimer>
#include <algorithm>
#include <functional>
#include <cmath>
#include <QLineF>

namespace {
// Rounded English-text frequencies (hundredths of a percent), A-Z.
// Peter Norvig, "English Letter Frequency Counts: Mayzner Revisited":
// https://www.norvig.com/mayzner.html
constexpr int letterWeights[]{804,148,334,382,1249,240,187,505,757,16,54,407,251,
                              723,764,214,12,628,651,928,273,105,168,23,166,9};
constexpr int totalLetterWeight(){int total=0;for(int weight:letterWeights)total+=weight;return total;}
}

WordFall::WordFall(QObject *parent):QObject(parent),m_timer(new QTimer(this)){
    m_timer->setInterval(3000);connect(m_timer,&QTimer::timeout,this,&WordFall::dropLetter);
}
bool WordFall::allowed()const{return m_active&&DeviceConfig::enabled("puzzles");}
bool WordFall::playing()const{return allowed()&&ready()&&!finished()&&(!endless()||!m_paused);}
int WordFall::letterValue(QChar letter){
    static const int values[]{1,3,3,2,1,4,2,4,1,8,5,1,3,1,1,3,10,1,1,1,1,4,4,8,4,10};
    const auto c=letter.toLower();return c>='a'&&c<='z'?values[c.unicode()-'a']:0;
}
int WordFall::wordScore(const QString &word){
    if(word.size()<3||word.size()>15)return 0;
    int total=0;for(QChar c:word){if(c=='*')continue;const int value=letterValue(c);if(!value)return 0;total+=value;}
    return total*qMax(1,int(word.size())-2);
}
QChar WordFall::letterForRoll(int roll){
    if(roll<0)return {};
    for(int i=0;i<26;++i){if(roll<letterWeights[i])return QChar::fromLatin1(char('a'+i));roll-=letterWeights[i];}
    return {};
}
QChar WordFall::randomLetter(){
    return letterForRoll(QRandomGenerator::global()->bounded(totalLetterWeight()));
}
bool WordFall::wildcardForRoll(int roll){return roll>=0&&roll<3;}
QChar WordFall::randomTile(){
    return wildcardForRoll(QRandomGenerator::global()->bounded(64))?QChar('*'):randomLetter();
}
QString WordFall::freshBoard(bool endless){
    QString board(64,'.');for(int i=endless?40:0;i<64;++i)board[i]=randomLetter();
    const auto &answers=EnglishWords::instance().answers();
    const auto word=answers[QRandomGenerator::global()->bounded(int(answers.size()))];
    const int row=endless?7:QRandomGenerator::global()->bounded(8),col=QRandomGenerator::global()->bounded(4);
    for(int i=0;i<5;++i)board[row*8+col+i]=word[i];
    // Plant the word first so its tiles get the same wildcard probability.
    // Replacing any of its letters with a wildcard preserves playability.
    for(int i=endless?40:0;i<64;++i)if(wildcardForRoll(QRandomGenerator::global()->bounded(64)))board[i]='*';
    return board;
}
void WordFall::compact(QString &board){
    for(int x=0;x<8;++x){int target=7;for(int y=7;y>=0;--y)if(board[y*8+x]!='.'){const QChar c=board[y*8+x];board[y*8+x]='.';board[target*8+x]=c;--target;}}
}
QList<int> WordFall::findWord(const QString &board){
    if(board.size()!=64)return {};
    auto &words=EnglishWords::instance();QString prefix;QList<int> path;
    std::function<bool(int,quint64)> visit=[&](int index,quint64 used){
        auto use=[&](QChar letter){
            prefix+=letter;path<<index;
            if(words.hasPrefix(prefix)){
                if(prefix.size()>=3&&words.contains(prefix))return true;
                const quint64 nextUsed=used|(quint64(1)<<index);
                if(prefix.size()<15)for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                    const int x=index%8+dx,y=index/8+dy,next=y*8+x;
                    if((dx||dy)&&x>=0&&x<8&&y>=0&&y<8&&board[next]!='.'&&!(nextUsed&(quint64(1)<<next))&&visit(next,nextUsed))return true;
                }
            }
            prefix.chop(1);path.removeLast();return false;
        };
        if(board[index]=='*'){for(char c='a';c<='z';++c)if(use(QChar::fromLatin1(c)))return true;return false;}
        return use(board[index]);
    };
    for(int i=0;i<64;++i)if(board[i]!='.'&&visit(i,0))return path;
    return {};
}
void WordFall::refresh(){m_available=findWord(current().state.board);updateTimer();}
bool WordFall::finished()const{return ready()&&(endless()?current().state.over:m_available.isEmpty());}
qint64 WordFall::activeMs()const{return current().activeMs+(m_playClock.isValid()?m_playClock.elapsed():0);}
int WordFall::dropInterval()const{return 3000-int(qBound<qint64>(qint64(0),activeMs()/30000,qint64(8)))*250;}
void WordFall::stopClock(){if(m_playClock.isValid()){current().activeMs=activeMs();m_playClock.invalidate();}}
void WordFall::updateTimer(){
    if(allowed()&&ready()&&endless()&&!m_paused&&!finished()){
        if(!m_playClock.isValid())m_playClock.start();
        const int interval=dropInterval();if(m_timer->interval()!=interval)m_timer->setInterval(interval);
        if(!m_timer->isActive())m_timer->start();
    }else {stopClock();m_timer->stop();}
}
void WordFall::setActive(bool active){
    const bool next=active&&DeviceConfig::enabled("puzzles");
    if(!next){m_paused=true;m_path.clear();resetPointer();updateTimer();if(endless())save();m_active=false;emit changed();return;}
    m_active=true;
    if(!EnglishWords::instance().load(m_error)){emit changed();return;}
    if(!m_loaded){m_loaded=true;load();if(!m_invalid&&!current().ready)newGame();else if(!m_invalid)refresh();}
    updateTimer();emit changed();
}
bool WordFall::endless()const{return m_mode==Mode::Endless;}
bool WordFall::titan()const{return m_mode==Mode::Titan;}
QString WordFall::mode()const{return titan()?"titan":endless()?"endless":"clear";}
void WordFall::setEndless(bool value){setMode(value?"endless":"clear");}
void WordFall::setMode(const QString &value){
    if(!allowed()||m_invalid||(value!="clear"&&value!="endless"&&value!="titan")||value==mode())return;
    stopClock();m_timer->stop();m_paused=true;m_path.clear();resetPointer();
    m_mode=value=="titan"?Mode::Titan:value=="endless"?Mode::Endless:Mode::Normal;m_notice.clear();
    if(!current().ready)newGame();else{refresh();save();emit changed();}
}
void WordFall::setPaused(bool value){
    if(!endless()||(!value&&(!allowed()||!ready()||finished())))return;
    m_paused=value;m_path.clear();resetPointer();m_notice.clear();updateTimer();save();emit changed();
}
QString WordFall::selectionPattern()const{QString text;const auto &board=current().state.board;for(int i:m_path)text+=board[i];return text;}
QString WordFall::word()const{
    const auto pattern=selectionPattern();
    if(pattern.size()<3||!pattern.contains('*'))return pattern.toUpper();
    if(pattern!=m_matchPattern){m_matchPattern=pattern;m_matchWord=EnglishWords::instance().matchingWord(pattern);}
    return (m_matchWord.isEmpty()?pattern:m_matchWord).toUpper();
}
QVariantList WordFall::selection()const{QVariantList result;for(int index:m_path)result<<index;return result;}
QVariantList WordFall::cells()const{
    QVariantList result;const auto &board=current().state.board;for(int i=0;i<board.size();++i)result<<QVariantMap{{"letter",board[i]=='.'?QString():QString(board[i]).toUpper()},{"value",letterValue(board[i])},{"wildcard",board[i]=='*'},{"selected",m_path.contains(i)}};return result;
}
int WordFall::clearBonus()const{return titan()?0:50-current().state.shufflePenalty;}
QString WordFall::status()const{return QString("%1 tiles · %2 words%3%4").arg(tilesLeft()).arg(current().state.words).arg(endless()?(finished()?" · top reached":m_paused?" · paused":QString(" · %1s per letter").arg(QString::number(dropInterval()/1000.,'g',3))):QString()).arg(titan()?QString():QString(" · clear bonus +%1").arg(clearBonus()));}
QString WordFall::message()const{
    if(!m_notice.isEmpty())return m_notice;
    if(ready()&&tilesLeft()==0)return titan()?"Board cleared! Retry or start a new board.":QString("Board cleared! +%1 bonus points.").arg(current().state.lastBonus);
    if(finished())return endless()?"A stack reached the top. Retry this board or start New.":"No words left. Try Shuffle, Undo or Retry.";
    if(endless()&&m_paused)return "Paused.";
    if(!current().state.lastWord.isEmpty())return titan()?QString("%1 · %2 letters. Longest this round: %3.").arg(current().state.lastWord.toUpper()).arg(current().state.lastPoints).arg(score()):QString("%1 · +%2 points").arg(current().state.lastWord.toUpper()).arg(current().state.lastPoints);
    return {};
}
QString WordFall::instructions()const{
    if(titan())return "Titan: make the longest word you can. Your score is the number of letters in your longest accepted word. Shorter words clear space; only a longer word raises your score. No new tiles arrive.";
    if(endless())return "Endless: keep clearing words before the stacks reach the top. New letters fall faster over time. Clear all letters for 50 bonus points, reduced by 10 per shuffle (minimum 0). Tap Start to play or Pause to take a break.";
    return "Normal: clear the board and build the highest points total. Longer words and rarer letters score more. Clear all letters for 50 bonus points, reduced by 10 per shuffle (minimum 0). No new tiles arrive.";
}
void WordFall::begin(int index){if(!playing())return;if(index<0||index>=64||current().state.board[index]=='.'){cancel();return;}m_path.clear();append(index);}
void WordFall::append(int index){
    if(!playing()||index<0||index>=64||current().state.board[index]=='.')return;
    if(!m_path.isEmpty()){
        if(index==m_path.last())return;
        const int last=m_path.last();if(qAbs(last%8-index%8)>1||qAbs(last/8-index/8)>1)return;
    }
    const int selected=m_path.indexOf(index);if(selected>=0){m_path.resize(selected+1);m_notice.clear();emit changed();return;}
    if(m_path.size()>=15)return;
    m_path<<index;m_notice.clear();emit changed();
}
void WordFall::tap(int index){
    if(!playing()||index<0||index>=64||current().state.board[index]=='.')return;
    const int selected=m_path.indexOf(index);
    if(selected>=0){m_path.resize(selected);m_notice.clear();emit changed();return;}
    if(!m_path.isEmpty()){const int last=m_path.last();if(qAbs(last%8-index%8)>1||qAbs(last/8-index/8)>1)m_path.clear();}
    append(index);
}
void WordFall::resetPointer(){m_pointerDown=false;m_dragging=false;m_pressedIndex=-1;m_dragSteps=0;m_pendingStep={};}
void WordFall::pointerPress(qreal x,qreal y){
    resetPointer();if(!playing()||!std::isfinite(x)||!std::isfinite(y)||x<0||x>=8||y<0||y>=8)return;
    const int index=int(y)*8+int(x);if(current().state.board[index]=='.')return;
    m_pressedIndex=index;m_pressPoint={x,y};m_lastPoint=m_pressPoint;m_pointerDown=true;
    // Compensate for off-centre finger contact without moving hit areas by a full cell.
    m_touchOffset={qBound(-.25,index%8+.5-x,.25),qBound(-.25,index/8+.5-y,.25)};
}
void WordFall::tracePoint(const QPointF &point){
    if(m_path.isEmpty())return;
    const int last=m_path.last();const qreal dx=point.x()-(last%8+.5),dy=point.y()-(last/8+.5);
    const qreal ax=qAbs(dx),ay=qAbs(dy),major=qMax(ax,ay);
    if(major<.38)return;
    const qreal ratio=qMin(ax,ay)/major;
    const bool hadDirection=!m_pendingStep.isNull(),wasDiagonal=m_pendingStep.x()&&m_pendingStep.y();
    const bool diagonal=ratio>=(wasDiagonal?.38:hadDirection?.60:.50);
    const int sx=dx<0?-1:1,sy=dy<0?-1:1;
    m_pendingStep=diagonal?QPoint(sx,sy):ax>=ay?QPoint(sx,0):QPoint(0,sy);
    const int col=last%8+m_pendingStep.x(),row=last/8+m_pendingStep.y();
    if(col<0||col>=8||row<0||row>=8)return;
    // Corner crossings are ambiguous: wait for a smaller central hit area there.
    const qreal core=ratio>.35&&ratio<.65?.25:.37;
    if(qAbs(point.x()-(col+.5))>core||qAbs(point.y()-(row+.5))>core)return;
    const auto before=m_path;append(row*8+col);
    if(m_path!=before){++m_dragSteps;m_pendingStep={};}
}
void WordFall::pointerMove(qreal x,qreal y){
    if(!m_pointerDown||!playing()||!std::isfinite(x)||!std::isfinite(y))return;
    const QPointF point(qBound(-1.,x,9.),qBound(-1.,y,9.));
    if(!m_dragging){
        if(QLineF(m_pressPoint,point).length()<.18)return;
        m_dragging=true;const int selected=m_path.indexOf(m_pressedIndex);
        if(selected>=0){m_path.resize(selected+1);m_notice.clear();emit changed();}
        else tap(m_pressedIndex);
    }
    // Sample fast strokes so skipped pointer events cannot jump over a letter.
    const int steps=qBound(1,int(std::ceil(QLineF(m_lastPoint,point).length()/.10)),256);
    for(int i=1;i<=steps;++i)tracePoint(m_lastPoint+(point-m_lastPoint)*(qreal(i)/steps)+m_touchOffset);
    m_lastPoint=point;
}
void WordFall::pointerRelease(qreal x,qreal y){
    if(!m_pointerDown)return;pointerMove(x,y);
    const bool dragged=m_dragging;const bool edited=m_dragSteps>0;const int pressed=m_pressedIndex;resetPointer();
    if(!playing())return;
    if(!dragged)tap(pressed);else if(edited&&m_path.size()>=3)submit();
}
void WordFall::cancel(){resetPointer();if(m_path.isEmpty())return;m_path.clear();emit changed();}
void WordFall::checkpoint(){current().undo<<current().state;while(current().undo.size()>32)current().undo.removeFirst();}
void WordFall::submit(){
    if(!playing())return;
    const auto text=word().toLower();
    if(text.size()<3){m_notice="Use at least three letters.";emit changed();return;}
    if(!EnglishWords::instance().contains(text)){m_notice=selectionPattern().contains('*')?"No word matches those tiles.":"Not in the word list.";emit changed();return;}
    const auto pattern=selectionPattern();
    checkpoint();auto &s=current().state;for(int index:m_path)s.board[index]='.';compact(s.board);
    s.lastWord=text;s.lastPattern=pattern;s.lastPoints=titan()?int(text.size()):wordScore(pattern);
    s.lastBonus=tilesLeft()==0?clearBonus():0;
    s.score=titan()?qMax(s.score,s.lastPoints):s.score+s.lastPoints+s.lastBonus;++s.words;current().best=qMax(current().best,s.score);
    m_path.clear();m_notice.clear();refresh();save();emit changed();
}
void WordFall::newGame(){
    if(!allowed()||!EnglishWords::instance().ready())return;
    if(m_invalid){if(!WordGameData::archive("wordfall",m_error)){emit changed();return;}m_sessions={};m_invalid=false;}
    stopClock();auto &s=current();s.activeMs=0;s.shufflesUsed=0;s.state={};s.initial=freshBoard(endless());s.state.board=s.initial;s.undo.clear();s.ready=true;
    m_path.clear();resetPointer();m_paused=true;m_notice.clear();refresh();save();emit changed();
}
void WordFall::retry(){
    if(!allowed()||!ready())return;stopClock();auto &s=current();s.activeMs=0;s.shufflesUsed=0;s.state={};s.state.board=s.initial;s.undo.clear();
    m_path.clear();resetPointer();m_paused=true;m_notice.clear();refresh();save();emit changed();
}
void WordFall::undo(){
    if(!allowed()||!canUndo())return;stopClock();current().state=current().undo.takeLast();m_path.clear();resetPointer();m_paused=true;m_notice.clear();refresh();save();emit changed();
}
void WordFall::hint(){
    if(!playing()||m_available.isEmpty())return;m_path=m_available;m_notice="Try "+word()+QString(" · %1 %2. Tap Enter to clear it.").arg(selectionScore()).arg(titan()?"letters":"points");emit changed();
}
void WordFall::shuffle(){
    if(!allowed()||!canShuffle())return;
    const auto before=current().state.board;QString letters;for(QChar c:before)if(c!='.')letters+=c;
    QString after=before;for(int attempt=0;attempt<16;++attempt){std::shuffle(letters.begin(),letters.end(),*QRandomGenerator::global());int n=0;for(int i=0;i<64;++i)if(after[i]!='.')after[i]=letters[n++];if(!findWord(after).isEmpty())break;}
    stopClock();checkpoint();++current().shufflesUsed;auto &s=current().state;s.board=after;if(!titan())s.shufflePenalty=qMin(50,s.shufflePenalty+10);
    m_path.clear();resetPointer();m_paused=true;m_notice=titan()?"Letters shuffled.":QString("Letters shuffled. Board-clear bonus is now %1 points.").arg(clearBonus());refresh();save();emit changed();
}
void WordFall::dropLetter(){
    if(!allowed()){m_paused=true;updateTimer();return;}
    if(!playing()||!endless())return;
    updateTimer();if(m_pointerDown||!m_path.isEmpty())return;
    checkpoint();auto &s=current().state;const int col=QRandomGenerator::global()->bounded(8);int row=7;
    while(row>=0&&s.board[row*8+col]!='.')--row;
    if(row<0)s.over=true;else{s.board[row*8+col]=randomTile();if(row==0)s.over=true;}
    if(s.over)m_paused=true;m_notice.clear();refresh();save();emit changed();
}
bool WordFall::validBoard(const QString &board){
    if(board.size()!=64)return false;
    for(int x=0;x<8;++x){bool occupied=false;for(int y=0;y<8;++y){QChar c=board[y*8+x];if(c=='.'){if(occupied)return false;}else{if(c!='*'&&(c<'a'||c>'z'))return false;occupied=true;}}}return true;
}
QJsonObject WordFall::encode(const State &s){return {{"board",s.board},{"score",s.score},{"lastWord",s.lastWord},{"lastPattern",s.lastPattern},{"lastPoints",s.lastPoints},{"words",s.words},{"over",s.over},{"shufflePenalty",s.shufflePenalty},{"lastBonus",s.lastBonus}};}
bool WordFall::decode(const QJsonObject &json,State &s,bool titan){
    s.board=json.value("board").toString();s.score=json.value("score").toInt(-1);s.lastWord=json.value("lastWord").toString();s.lastPoints=json.value("lastPoints").toInt(-1);s.words=json.value("words").toInt(-1);s.over=json.value("over").toBool();
    s.lastPattern=json.contains("lastPattern")?json.value("lastPattern").toString():s.lastWord;
    s.shufflePenalty=json.contains("shufflePenalty")?json.value("shufflePenalty").toInt(-1):0;
    s.lastBonus=json.contains("lastBonus")?json.value("lastBonus").toInt(-1):0;
    if(!validBoard(s.board)||s.score<0||s.score>100000000||s.lastPoints<0||s.words<0||s.words>10000000)return false;
    if(s.shufflePenalty<0||s.shufflePenalty>50||s.shufflePenalty%10||s.lastBonus<0||s.lastBonus>50||s.lastBonus%10||(titan&&(s.shufflePenalty||s.lastBonus)))return false;
    if(s.lastWord.isEmpty())return s.lastPattern.isEmpty()&&s.lastPoints==0&&s.words==0&&s.score==0&&s.lastBonus==0;
    if(s.lastPattern.size()!=s.lastWord.size())return false;
    for(int i=0;i<s.lastPattern.size();++i)if(s.lastPattern[i]!='*'&&s.lastPattern[i]!=s.lastWord[i])return false;
    return s.words>0&&EnglishWords::instance().contains(s.lastWord)&&s.lastPoints==(titan?int(s.lastWord.size()):wordScore(s.lastPattern))&&s.score>=s.lastPoints+s.lastBonus&&(!titan||s.score<=15);
}
void WordFall::load(){
    QFile file(WordGameData::savePath("wordfall"));if(!file.exists())return;
    auto invalid=[&](){m_sessions={};m_invalid=true;m_error="Saved Word Fall could not be loaded. New will keep a backup.";};
    if(!file.open(QIODevice::ReadOnly)||file.size()>65536){invalid();return;}
    const auto json=QJsonDocument::fromJson(file.readAll()).object();const auto mode=json.value("mode").toString();
    const int version=json.value("version").toInt();
    if(version<1||version>4||(mode!="clear"&&mode!="endless"&&mode!="titan")||(mode=="titan"&&version<3)){invalid();return;}
    for(int i=0;i<(version>=3?3:2);++i){const auto key=i==2?"titan":i==1?"endless":"clear";if(!json.contains(key))continue;const auto value=json.value(key).toObject();auto &s=m_sessions[i];
        s.initial=value.value("initial").toString();s.best=value.value("best").toInt(-1);
        s.activeMs=value.value("activeMs").toVariant().toLongLong();if(s.activeMs<0||s.activeMs>31536000000LL){invalid();return;}
        if(!validBoard(s.initial)||!decode(value.value("state").toObject(),s.state,i==2)||s.best<s.state.score||s.best>(i==2?15:100000000)){invalid();return;}
        // Older saves recorded only the capped bonus penalty, not total uses.
        s.shufflesUsed=value.contains("shufflesUsed")?value.value("shufflesUsed").toInt(-1):s.state.shufflePenalty/10;
        if(s.shufflesUsed<s.state.shufflePenalty/10||s.shufflesUsed>6){invalid();return;}
        const auto undo=value.value("undo").toArray();if(undo.size()>32){invalid();return;}for(auto v:undo){State state;if(!decode(v.toObject(),state,i==2)||state.score>s.best){invalid();return;}s.undo<<state;}s.ready=true;
    }
    m_mode=mode=="titan"?Mode::Titan:mode=="endless"?Mode::Endless:Mode::Normal;m_paused=true;if(!current().ready)invalid();
}
void WordFall::save(){
    if(!allowed()||!ready())return;if(m_playClock.isValid()){current().activeMs=activeMs();m_playClock.restart();}QJsonObject json{{"version",4},{"mode",mode()}};
    for(int i=0;i<3;++i){const auto &s=m_sessions[i];if(!s.ready)continue;QJsonArray undo;for(const auto &state:s.undo)undo<<encode(state);json.insert(i==2?"titan":i==1?"endless":"clear",QJsonObject{{"initial",s.initial},{"state",encode(s.state)},{"best",s.best},{"activeMs",double(s.activeMs)},{"shufflesUsed",s.shufflesUsed},{"undo",undo}});}
    WordGameData::write("wordfall",json,m_error);
}
