#include "game2048.h"
#include "deviceconfig.h"
#include <QJsonArray>
#include <QRandomGenerator>
#include <QSaveFile>
#include <algorithm>

QString Game2048::path(){return qEnvironmentVariable("THINKSMART_PUZZLES_DIR",QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/puzzles")+"/2048.json";}
bool Game2048::allowed()const{return m_active&&DeviceConfig::enabled("puzzles");}
QVariantList Game2048::cells()const{QVariantList list;for(int n:m_state.cells)list<<n;return list;}
bool Game2048::won()const{return std::any_of(m_state.cells.begin(),m_state.cells.end(),[](int n){return n>=2048;});}
bool Game2048::gameOver()const{
    if(!m_ready)return false;
    for(int i=0;i<16;++i)if(m_state.cells[i]==0||(i%4<3&&m_state.cells[i]==m_state.cells[i+1])||(i<12&&m_state.cells[i]==m_state.cells[i+4]))return false;
    return true;
}
void Game2048::setActive(bool active){
    m_active=active&&DeviceConfig::enabled("puzzles");
    if(!m_active||m_loaded)return;m_loaded=true;load();
    if(!m_ready&&!m_invalid)newGame();
}
void Game2048::spawn(){
    QList<int> empty;for(int i=0;i<16;++i)if(!m_state.cells[i])empty<<i;
    if(!empty.isEmpty())m_state.cells[empty[QRandomGenerator::global()->bounded(int(empty.size()))]]=QRandomGenerator::global()->bounded(10)==0?4:2;
}
bool Game2048::move(int direction){
    if(!allowed()||!m_ready||direction<Left||direction>Down)return false;
    State next=m_state;
    for(int line=0;line<4;++line){
        auto index=[&](int i){return direction==Left?line*4+i:direction==Right?line*4+3-i:direction==Up?i*4+line:(3-i)*4+line;};
        QList<int> numbers;for(int i=0;i<4;++i)if(m_state.cells[index(i)])numbers<<m_state.cells[index(i)];
        QList<int> result;
        for(int i=0;i<numbers.size();++i){int n=numbers[i];if(i+1<numbers.size()&&n==numbers[i+1]){n*=2;next.score+=n;++i;}result<<n;}
        for(int i=0;i<4;++i)next.cells[index(i)]=result.value(i);
    }
    if(next.cells==m_state.cells)return false; // No spawn/history change on a blocked swipe.
    m_undo<<m_state;if(m_undo.size()>64)m_undo.removeFirst();m_redo.clear();m_state=next;spawn();m_best=qMax(m_best,m_state.score);save();emit changed();return true;
}
void Game2048::newGame(){
    if(!allowed())return;
    if(m_invalid){QString backup=path()+".invalid";for(int i=1;QFile::exists(backup);++i)backup=path()+".invalid-"+QString::number(i);if(!QFile::copy(path(),backup)){m_error="Cannot preserve the damaged 2048 save.";emit changed();return;}}
    m_invalid=false;m_ready=true;m_state={};m_undo.clear();m_redo.clear();spawn();spawn();save();emit changed();
}
void Game2048::undo(){if(!allowed()||!canUndo())return;m_redo<<m_state;m_state=m_undo.takeLast();save();emit changed();}
void Game2048::redo(){if(!allowed()||!canRedo())return;m_undo<<m_state;m_state=m_redo.takeLast();save();emit changed();}
QJsonObject Game2048::encode(const State &s){QJsonArray cells;for(int n:s.cells)cells.append(n);return {{"cells",cells},{"score",double(s.score)}};}
bool Game2048::decode(const QJsonObject &json,State &s){
    const auto cells=json.value("cells").toArray();const double score=json.value("score").toDouble(-1);
    if(cells.size()!=16||score<0||score>1e12||score!=qint64(score))return false;
    for(int i=0;i<16;++i){const auto value=cells[i];int n=value.toInt(-1);if(!value.isDouble()||value.toDouble()!=n||n<0||n>131072||(n!=0&&(n<2||(n&(n-1)))))return false;s.cells[i]=n;}
    s.score=qint64(score);return true;
}
void Game2048::load(){
    QFile file(path());if(!file.exists())return;
    QJsonParseError parse;QJsonObject json;
    if(file.open(QIODevice::ReadOnly)&&file.size()<=256*1024)json=QJsonDocument::fromJson(file.readAll(),&parse).object();else parse.error=QJsonParseError::IllegalValue;
    State current;QList<State> undo,redo;bool valid=parse.error==QJsonParseError::NoError&&json.value("version").toInt()==1&&decode(json,current);
    const double best=json.value("best").toDouble(-1);valid=valid&&best>=current.score&&best<=1e12&&best==qint64(best);
    for(const auto &key:{"undo","redo"}){
        const auto value=json.value(key);const auto list=value.toArray();if(!value.isArray()||list.size()>64){valid=false;break;}
        for(const auto &entry:list){State previous;if(!decode(entry.toObject(),previous)||previous.score>best){valid=false;break;}(QString(key)=="undo"?undo:redo)<<previous;}
    }
    if(!valid){m_invalid=true;m_error="Saved 2048 could not be loaded. New game will keep a backup.";emit changed();return;}
    m_state=current;m_best=qint64(best);m_undo=undo;m_redo=redo;m_ready=true;emit changed();
}
void Game2048::save(){
    if(!allowed()||!m_ready||m_invalid)return;
    auto json=encode(m_state);json.insert("version",1);json.insert("best",double(m_best));
    for(const auto &key:{"undo","redo"}){QJsonArray list;for(const auto &s:QString(key)=="undo"?m_undo:m_redo)list.append(encode(s));json.insert(key,list);}
    const QString folder=QFileInfo(path()).absolutePath();bool ok=QDir().mkpath(folder);
    QFile::setPermissions(folder,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QSaveFile file(path());const auto bytes=QJsonDocument(json).toJson(QJsonDocument::Compact);
    ok=ok&&file.open(QIODevice::WriteOnly)&&file.setPermissions(QFile::ReadOwner|QFile::WriteOwner)&&file.write(bytes)==bytes.size()&&file.commit();
    m_error=ok?QString():QString("Cannot save 2048 progress. Check available storage.");
}
QJsonObject Game2048::snapshot()const{return {{"ready",m_ready},{"score",double(score())},{"best",double(best())},{"won",won()},{"gameOver",gameOver()},{"error",m_error}};}
