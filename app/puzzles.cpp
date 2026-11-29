#include "puzzles.h"
#include "deviceconfig.h"
#include "englishwords.h"
#include "wordgamedata.h"
#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPointer>
#include <QRandomGenerator>
#include <QRunnable>
#include <QSaveFile>
#include <QThreadPool>
#include <QQmlEngine>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>

extern "C" {
#include "third_party/puzzles/puzzles.h"
extern const game solo, keen, net;
}

// The engines own rules, pencil marks, validation and history. This adapter owns
// rendering and touch input only. The indexed colours below match the pinned
// Solo/Keen/Net colour enums; no upstream source is modified.
struct frontend {};
struct blitter { QImage image; QPoint saved; QSize size; };
extern "C" {
void fatal(const char *fmt, ...) {
    char message[512]; va_list args; va_start(args,fmt);
    vsnprintf(message,sizeof(message),fmt,args);va_end(args);
    qFatal("Puzzle engine: %s",message);
}
void frontend_default_colour(frontend *,float *out) { out[0]=out[1]=out[2]=0.9f; }
void activate_timer(frontend *) {}
void deactivate_timer(frontend *) {}
void get_random_seed(void **seed,int *size) {
    *size=32;*seed=smalloc(*size);
    auto bytes=static_cast<unsigned char *>(*seed);
    for(int i=0;i<*size;i+=4){quint32 value=QRandomGenerator::system()->generate();memcpy(bytes+i,&value,4);}
}
}
namespace {
struct Preset { int upstream,order; const char *title; };
const QList<Preset> soloPresets{{3,9,"9 × 9 · Basic"},{5,9,"9 × 9 · Intermediate"},{6,9,"9 × 9 · Advanced"},{8,9,"9 × 9 · Extreme"}};
const QList<Preset> keenPresets{{0,4,"4 × 4 · Easy"},{1,5,"5 × 5 · Easy"},{3,6,"6 × 6 · Easy"},{4,6,"6 × 6 · Normal"},{6,6,"6 × 6 · Hard"},{9,9,"9 × 9 · Normal"}};
const QList<Preset> netPresets{{0,5,"5 × 5"},{1,7,"7 × 7"},{2,9,"9 × 9"},{3,11,"11 × 11"},{5,5,"5 × 5 · Wrapping"},{6,7,"7 × 7 · Wrapping"},{7,9,"9 × 9 · Wrapping"}};
const QList<Preset> &choices(int index) { return index==3?netPresets:index==0?soloPresets:keenPresets; }
const game *engine(int index) { return index==3?&net:index==0?&solo:&keen; }
const QStringList gameIds{"solo","keen","2048","net","wordguess","letterlinks","codeword","synonyms","wordfall","twentyquestions"};
int gameIndex(const QString &name){return gameIds.indexOf(name);}
QString id(int index) { return gameIds.value(index,"solo"); }
QString storage() { return qEnvironmentVariable("THINKSMART_PUZZLES_DIR",QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/puzzles"); }
QString savePath(int index) { return storage()+"/"+id(index)+".save"; }
void writeBytes(void *ctx,const void *buf,int len) { static_cast<QByteArray *>(ctx)->append(static_cast<const char *>(buf),len); }
bool readBytes(void *ctx,void *buf,int len) { return static_cast<QBuffer *>(ctx)->read(static_cast<char *>(buf),len)==len; }
QByteArray serialise(midend *me) { QByteArray bytes;midend_serialise(me,writeBytes,&bytes);return bytes; }
bool writeFile(const QString &path,const QByteArray &bytes) {
    if(!QDir().mkpath(storage()))return false;
    QFile::setPermissions(storage(),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QSaveFile f(path);return f.open(QIODevice::WriteOnly)&&f.setPermissions(QFile::ReadOwner|QFile::WriteOwner)&&f.write(bytes)==bytes.size()&&f.commit();
}
struct Render {
    QImage image;
    QList<QColor> colours;
    std::unique_ptr<QPainter> painter;
    QRect crop;
    QColor colour(int index) const { return colours.value(index,Qt::white); }
};
Render *render(drawing *dr) { return static_cast<Render *>(dr->handle); }
const drawing_api &drawingApi() {
    static const drawing_api api=[](){
        drawing_api a{};a.version=1;
        a.start_draw=[](drawing *dr){auto r=render(dr);r->painter=std::make_unique<QPainter>(&r->image);r->painter->setRenderHint(QPainter::Antialiasing);};
        a.end_draw=[](drawing *dr){render(dr)->painter.reset();};
        a.draw_text=[](drawing *dr,int x,int y,int type,int size,int align,int colour,const char *text){
            auto r=render(dr);auto p=r->painter.get();QFont font(type==FONT_FIXED?"DejaVu Sans Mono":"DejaVu Sans");font.setPixelSize(size);p->setFont(font);p->setPen(r->colour(colour));
            const QString string=QString::fromUtf8(text);QFontMetricsF metrics(font);qreal px=x,py=y;
            if(align&ALIGN_HCENTRE)px-=metrics.horizontalAdvance(string)/2;else if(align&ALIGN_HRIGHT)px-=metrics.horizontalAdvance(string);
            if(align&ALIGN_VCENTRE)py+=(metrics.ascent()-metrics.descent())/2;
            p->drawText(QPointF(px,py),string);
        };
        a.draw_rect=[](drawing *dr,int x,int y,int w,int h,int colour){auto r=render(dr);r->painter->fillRect(x,y,w,h,r->colour(colour));};
        a.draw_line=[](drawing *dr,int x,int y,int xx,int yy,int colour){auto r=render(dr);r->painter->setPen(QPen(r->colour(colour),1));r->painter->drawLine(x,y,xx,yy);};
        a.draw_polygon=[](drawing *dr,const int *coords,int count,int fill,int outline){auto r=render(dr);QPolygon polygon;for(int i=0;i<count;++i)polygon<<QPoint(coords[2*i],coords[2*i+1]);r->painter->setPen(outline>=0?QPen(r->colour(outline)):QPen(Qt::NoPen));r->painter->setBrush(fill>=0?QBrush(r->colour(fill)):QBrush(Qt::NoBrush));r->painter->drawPolygon(polygon);};
        a.draw_circle=[](drawing *dr,int x,int y,int radius,int fill,int outline){auto r=render(dr);r->painter->setPen(outline>=0?QPen(r->colour(outline)):QPen(Qt::NoPen));r->painter->setBrush(fill>=0?QBrush(r->colour(fill)):QBrush(Qt::NoBrush));r->painter->drawEllipse(QPoint(x,y),radius,radius);};
        a.draw_update=[](drawing *,int,int,int,int){};
        a.clip=[](drawing *dr,int x,int y,int w,int h){render(dr)->painter->setClipRect(x,y,w,h);};
        a.unclip=[](drawing *dr){render(dr)->painter->setClipping(false);};
        a.status_bar=[](drawing *,const char *){};
        a.blitter_new=[](drawing *,int w,int h){auto b=new blitter;b->size={w,h};return b;};
        a.blitter_free=[](drawing *,blitter *b){delete b;};
        a.blitter_save=[](drawing *dr,blitter *b,int x,int y){b->saved={x,y};b->image=render(dr)->image.copy(QRect(b->saved,b->size));};
        a.blitter_load=[](drawing *dr,blitter *b,int x,int y){render(dr)->painter->drawImage(QPoint(x,y),b->image);};
        a.text_fallback=[](drawing *,const char *const *strings,int count){return dupstr(count?strings[0]:"?");};
        a.draw_thick_line=[](drawing *dr,float width,float x,float y,float xx,float yy,int colour){auto r=render(dr);r->painter->setPen(QPen(r->colour(colour),width,Qt::SolidLine,Qt::FlatCap));r->painter->drawLine(QPointF(x,y),QPointF(xx,yy));};
        return a;
    }();return api;
}
struct Session {
    frontend fe;
    Render render;
    midend *me=nullptr;
    int preset=0,number=1;
    bool pencil=false,loaded=false,invalid=false;
    ~Session(){if(me)midend_free(me);}
};
QByteArray generate(int index,int preset) {
    auto g=engine(index);frontend fe;
    midend *me=midend_new(&fe,g,nullptr,nullptr);
    game_params *params=nullptr;char *name=nullptr;
    g->fetch_preset(choices(index)[preset].upstream,&name,&params);
    midend_set_params(me,params);g->free_params(params);sfree(name);
    midend_new_game(me);auto bytes=serialise(me);midend_free(me);return bytes;
}
}
struct PuzzlesClient::Impl {
    std::array<Session,4> sessions; // Index 2 belongs to the separate 2048 engine.
    int selected=0;
    Game2048 tiles;
    WordGuess words;
    CrosswordGame links{false},codeword{true};
    SynonymQuiz synonyms;
    WordFall fall;
    TwentyQuestions quiz;
    QStringList recent;
    bool choosing=true,keepAwake=false,keepAwakePreference=false;
    bool active=false,busy=false,loaded=false,metadataInvalid=false;
    QString error;
    QVariantMap palette;
    Session &current(){return sessions[selected>=4?2:selected];}
};
PuzzlesClient::PuzzlesClient(QObject *parent):QObject(parent),d(std::make_unique<Impl>()) {
    d->sessions[1].preset=2;d->sessions[3].number=0;
    connect(&d->tiles,&Game2048::changed,this,&PuzzlesClient::changed);
    connect(&d->words,&WordGuess::changed,this,&PuzzlesClient::changed);
    connect(&d->links,&CrosswordGame::changed,this,&PuzzlesClient::changed);
    connect(&d->codeword,&CrosswordGame::changed,this,&PuzzlesClient::changed);
    connect(&d->synonyms,&SynonymQuiz::changed,this,&PuzzlesClient::changed);
    connect(&d->fall,&WordFall::changed,this,&PuzzlesClient::changed);
    connect(&d->quiz,&TwentyQuestions::changed,this,&PuzzlesClient::changed);
    static const int registered=qmlRegisterType<PuzzleBoard>("ThinkSmart.Puzzles",1,0,"PuzzleBoard");Q_UNUSED(registered);
}
PuzzlesClient::~PuzzlesClient()=default;
bool PuzzlesClient::active()const{return d->active;}
bool PuzzlesClient::busy()const{return d->busy;}
bool PuzzlesClient::ready()const{return d->selected==9?d->quiz.ready():d->selected==8?d->fall.ready():d->selected==5?d->links.ready():d->selected==6?d->codeword.ready():d->selected==7?d->synonyms.ready():d->selected==4?d->words.ready():d->selected==2?d->tiles.ready():d->current().me!=nullptr;}
bool PuzzlesClient::choosing()const{return d->choosing;}
bool PuzzlesClient::keepAwake()const{return d->keepAwake;}
void PuzzlesClient::setKeepAwake(bool value){
    if(!d->active||d->choosing||!DeviceConfig::enabled("puzzles")||d->metadataInvalid)return;
    if(d->keepAwake==value&&d->keepAwakePreference==value)return;
    d->keepAwake=d->keepAwakePreference=value;save();emit changed();
}
Game2048 *PuzzlesClient::tiles(){return &d->tiles;}
WordGuess *PuzzlesClient::words(){return &d->words;}
CrosswordGame *PuzzlesClient::links(){return &d->links;}
CrosswordGame *PuzzlesClient::codeword(){return &d->codeword;}
SynonymQuiz *PuzzlesClient::synonyms(){return &d->synonyms;}
WordFall *PuzzlesClient::fall(){return &d->fall;}
TwentyQuestions *PuzzlesClient::quiz(){return &d->quiz;}
QVariantList PuzzlesClient::games()const{
    auto order=d->recent;for(const auto &name:gameIds)if(!order.contains(name))order<<name;
    const QStringList titles{"Sudoku","Keen","2048","Net","Word Guess","Letter Links","Codeword","Synonyms","Word Fall","20 Questions"};
    const QStringList descriptions{"Classic number logic","Arithmetic cages","Swipe, combine and reach 2048","Turn tiles to connect the network","Five letters · six tries · helpful hints","Six letters · interlocking words · bonus finds","Crack the alphabet · matching numbers share a letter","Choose the synonym · four choices · learn meanings","Trace words · Normal, Endless or Titan","Words, meanings & logic · a score out of twenty"};
    const QStringList badges{"1–9","6×6","2048","NET","A–Z","LINK","123","Aa","FALL","20"};
    QVariantList list;for(const auto &name:order){int i=gameIndex(name);if(i<0)continue;list<<QVariantMap{{"id",name},{"title",titles[i]},{"description",descriptions[i]},{"badge",badges[i]}};}return list;
}
void PuzzlesClient::showSelection(){if(!d->active||d->busy)return;d->choosing=true;d->keepAwake=false;d->tiles.setActive(false);d->words.setActive(false);d->links.setActive(false);d->codeword.setActive(false);d->synonyms.setActive(false);d->fall.setActive(false);d->quiz.setActive(false);emit changed();}
QString PuzzlesClient::gameId()const{return id(d->selected);}
QString PuzzlesClient::title()const{return d->selected==9?"20 Questions":d->selected==8?"Word Fall":d->selected==5?"Letter Links":d->selected==6?"Codeword":d->selected==7?"Synonyms":d->selected==4?"Word Guess":d->selected==3?"Net":d->selected==0?"Sudoku":d->selected==1?"Keen":"2048";}
int PuzzlesClient::order()const{return d->selected>=5?0:d->selected==4?5:d->selected==2?4:choices(d->selected)[d->current().preset].order;}
int PuzzlesClient::number()const{return d->selected>=4||d->selected==2?0:d->current().number;}
bool PuzzlesClient::pencil()const{return d->selected<2&&d->current().pencil;}
int PuzzlesClient::presetIndex()const{return d->selected>=4||d->selected==2?0:d->current().preset;}
QString PuzzlesClient::error()const{return d->selected==9?d->quiz.error():d->selected==8?d->fall.error():d->selected==5?d->links.error():d->selected==6?d->codeword.error():d->selected==7?d->synonyms.error():d->selected==4?d->words.error():d->selected==2?d->tiles.error():d->error;}
QString PuzzlesClient::licence()const{QFile file(":/third_party/puzzles/LICENSE");const auto puzzles=file.open(QIODevice::ReadOnly)?QString::fromUtf8(file.readAll()):QString();return "Simon Tatham’s Portable Puzzle Collection\n\n"+puzzles+"\n\nESDB/SCOWL English vocabulary\n\n"+EnglishWords::instance().licence()+"\n\nPrinceton WordNet 3.0\n\n"+WordGameData::licence();}
bool PuzzlesClient::canUndo()const{return d->selected>=4?false:d->selected==2?d->tiles.canUndo():ready()&&midend_can_undo(d->current().me);}
bool PuzzlesClient::canRedo()const{return d->selected>=4?false:d->selected==2?d->tiles.canRedo():ready()&&midend_can_redo(d->current().me);}
bool PuzzlesClient::completed()const{return d->selected==9?d->quiz.finished():d->selected==8?(!d->fall.endless()&&d->fall.ready()&&d->fall.tilesLeft()==0):d->selected==5?d->links.finished():d->selected==6?d->codeword.finished():d->selected==7?false:d->selected==4?d->words.won():d->selected==2?d->tiles.won():ready()&&midend_status(d->current().me)>0;}
QVariantList PuzzlesClient::presets()const{QVariantList list;if(d->selected==2||d->selected>=4)return list;for(const auto &p:choices(d->selected))list<<QString::fromUtf8(p.title);return list;}
QJsonObject PuzzlesClient::snapshot()const{return {{"enabled",DeviceConfig::enabled("puzzles")},{"active",active()},{"choosing",choosing()},{"keepAwake",keepAwake()},{"ready",ready()},{"busy",busy()},{"game",gameId()},{"error",error()}};}
QImage PuzzlesClient::image()const{return d->selected==2||d->selected>=4?QImage():d->current().render.image.copy(d->current().render.crop);}
void PuzzlesClient::setActive(bool value) {
    value=value&&DeviceConfig::enabled("puzzles");if(d->active==value)return;
    d->active=value;if(value){load();if(!d->choosing)selectGame(gameId());}else {d->keepAwake=false;d->tiles.setActive(false);d->words.setActive(false);d->links.setActive(false);d->codeword.setActive(false);d->synonyms.setActive(false);d->fall.setActive(false);d->quiz.setActive(false);}emit changed();
}
void PuzzlesClient::setNumber(int value){if(!DeviceConfig::enabled("puzzles")||!d->active||d->choosing||(d->selected==2||d->selected>=4)||d->busy||value<0||value>(d->selected==3?2:order()))return;d->current().number=value;save();emit changed();}
void PuzzlesClient::setPencil(bool value){if(!DeviceConfig::enabled("puzzles")||!d->active||d->choosing||d->selected>=2||d->busy)return;d->current().pencil=value;save();emit changed();}
void PuzzlesClient::load() {
    if(d->loaded)return;d->loaded=true;
    QFile file(storage()+"/state.json");if(!file.exists())return;
    QJsonParseError parse;
    if(!file.open(QIODevice::ReadOnly)||file.size()>4096){d->metadataInvalid=true;d->error="Cannot read saved puzzle settings.";return;}
    const auto json=QJsonDocument::fromJson(file.readAll(),&parse).object();
    if(parse.error!=QJsonParseError::NoError||json.value("version").toInt()!=1){d->metadataInvalid=true;d->error="Saved puzzle settings are damaged; the file has been preserved.";return;}
    d->keepAwakePreference=json.value("keepAwake").toBool(false);
    d->selected=qMax(0,gameIndex(json.value("game").toString()));
    for(const auto &value:json.value("recent").toArray()){auto name=value.toString();if(gameIds.contains(name)&&!d->recent.contains(name))d->recent<<name;}
    if(d->recent.isEmpty()&&gameIds.contains(json.value("game").toString()))d->recent<<json.value("game").toString();
    for(int i:{0,1,3}){auto &s=d->sessions[i];const auto obj=json.value(id(i)).toObject();s.preset=qBound(0,obj.value("preset").toInt(i==1?2:0),int(choices(i).size())-1);s.number=qBound(0,obj.value("number").toInt(i==3?0:1),i==3?2:choices(i)[s.preset].order);s.pencil=obj.value("pencil").toBool();}
}
void PuzzlesClient::selectGame(const QString &name) {
    if(!DeviceConfig::enabled("puzzles")||!d->active||d->busy||!gameIds.contains(name))return;
    const bool selectedByUser=d->choosing||gameId()!=name;
    d->selected=gameIndex(name);d->choosing=false;d->keepAwake=d->keepAwakePreference;
    if(selectedByUser){d->recent.removeAll(name);d->recent.prepend(name);}
    d->tiles.setActive(d->selected==2);d->words.setActive(d->selected==4);d->links.setActive(d->selected==5);d->codeword.setActive(d->selected==6);d->synonyms.setActive(d->selected==7);d->fall.setActive(d->selected==8);d->quiz.setActive(d->selected==9);
    if(d->selected==2||d->selected>=4){save();emit boardChanged();emit changed();return;}
    auto &s=d->current();
    if(!s.loaded){
        s.loaded=true;QFile file(savePath(d->selected));
        if(d->selected==1&&!file.exists())s.preset=2;
        if(file.exists()){
            QByteArray bytes;if(file.open(QIODevice::ReadOnly)&&file.size()<=1024*1024)bytes=file.readAll();
            s.me=midend_new(&s.fe,engine(d->selected),&drawingApi(),&s.render);
            QBuffer buffer(&bytes);buffer.open(QIODevice::ReadOnly);
            const char *problem=midend_deserialise(s.me,readBytes,&buffer);
            bool supported=false;
            if(!problem){
                auto params=midend_get_params(s.me);char *code=engine(d->selected)->encode_params(params,true);engine(d->selected)->free_params(params);
                for(int i=0;i<choices(d->selected).size();++i){game_params *p;char *title;engine(d->selected)->fetch_preset(choices(d->selected)[i].upstream,&title,&p);char *candidate=engine(d->selected)->encode_params(p,true);if(!strcmp(code,candidate)){s.preset=i;supported=true;}sfree(candidate);sfree(title);engine(d->selected)->free_params(p);}sfree(code);
            }
            if(problem||!supported){midend_free(s.me);s.me=nullptr;s.invalid=true;d->error="This saved puzzle could not be loaded. New game will keep a backup.";}
        }
    }
    if(!ready()&&!s.invalid&&!d->metadataInvalid)newGame(s.preset);else {redraw();save();emit changed();}
}
void PuzzlesClient::newGame(int preset) {
    if(!DeviceConfig::enabled("puzzles")||!d->active||d->choosing||d->busy)return;
    if(d->selected==9){d->quiz.newRound();return;}
    if(d->selected==8){d->fall.newGame();return;}
    if(d->selected==5){d->links.newGame();return;}
    if(d->selected==6){d->codeword.newGame();return;}
    if(d->selected==7){d->synonyms.next();return;}
    if(d->selected==4){d->words.newGame();return;}
    if(d->selected==2){d->tiles.newGame();return;}
    if(preset<0)preset=d->current().preset;
    if(preset>=choices(d->selected).size())return;
    // Preserve malformed user files before an explicitly requested replacement.
    const auto archive=[](const QString &path){if(!QFile::exists(path))return true;QString backup=path+".invalid";for(int i=1;QFile::exists(backup);++i)backup=path+".invalid-"+QString::number(i);return QFile::copy(path,backup);};
    if((d->current().invalid&&!archive(savePath(d->selected)))||(d->metadataInvalid&&!archive(storage()+"/state.json"))){d->error="Cannot preserve the damaged save. Free some space and try again.";emit changed();return;}
    d->busy=true;d->error.clear();emit changed();
    const int selected=d->selected;
    // Worker owns a separate engine. Only completed save bytes cross threads;
    // no engine state, QObject or painter is used by both threads.
    QPointer<PuzzlesClient> self(this);QObject *dispatcher=QCoreApplication::instance();
    QThreadPool::globalInstance()->start(QRunnable::create([self,dispatcher,selected,preset](){
        auto bytes=generate(selected,preset);
        QMetaObject::invokeMethod(dispatcher,[self,selected,preset,bytes](){
            if(!self)return;auto &d=*self->d;auto &s=d.sessions[selected];
            if(!DeviceConfig::enabled("puzzles")){d.busy=false;emit self->changed();return;}
            auto next=midend_new(&s.fe,engine(selected),&drawingApi(),&s.render);auto data=bytes;QBuffer buffer(&data);buffer.open(QIODevice::ReadOnly);
            if(midend_deserialise(next,readBytes,&buffer)){midend_free(next);d.error="Could not create the puzzle. Please try again.";}
            else {if(s.me)midend_free(s.me);s.me=next;s.preset=preset;s.number=qMin(s.number,choices(selected)[preset].order);s.loaded=true;s.invalid=false;d.metadataInvalid=false;self->redraw();self->save();}
            d.busy=false;emit self->changed();
        },Qt::QueuedConnection);
    }));
}
void PuzzlesClient::save() {
    if(!DeviceConfig::enabled("puzzles")||!d->loaded)return;
    bool ok=true;auto &s=d->current();if(d->selected!=2&&d->selected<4&&s.me&&!s.invalid)ok=writeFile(savePath(d->selected),serialise(s.me));
    if(!d->metadataInvalid){QJsonObject json{{"version",1},{"game",gameId()},{"recent",QJsonArray::fromStringList(d->recent)},{"keepAwake",d->keepAwakePreference}};for(int i:{0,1,3}){auto &v=d->sessions[i];json.insert(id(i),QJsonObject{{"preset",v.preset},{"number",v.number},{"pencil",v.pencil}});}ok=writeFile(storage()+"/state.json",QJsonDocument(json).toJson(QJsonDocument::Compact))&&ok;}
    if(!ok)d->error="Cannot save progress. Check available storage.";
}
void PuzzlesClient::setPalette(const QVariantMap &palette){if(d->palette==palette)return;d->palette=palette;if(ready())redraw();}
void PuzzlesClient::redraw() {
    if(d->selected==2||d->selected>=4||!ready()){emit boardChanged();return;}auto &s=d->current();auto &r=s.render;
    auto params=midend_get_params(s.me);int w,h;engine(d->selected)->compute_size(params,96,nullptr,&w,&h);engine(d->selected)->free_params(params);
    midend_size(s.me,&w,&h,true,1.0);
    r.image=QImage(w,h,QImage::Format_ARGB32_Premultiplied);
    auto colour=[&](const char *name,const char *fallback){return QColor(d->palette.value(name,fallback).toString());};
    const QColor bg=colour("surface","#181f27"),ink=colour("ink","#edf2f4"),accent=colour("accent","#e8b568"),muted=colour("muted","#a3b1bc"),highlight=colour("tint","#373027"),danger=colour("danger","#ef9b8e");
    r.colours=d->selected==3?QList<QColor>{bg,highlight,colour("border","#303d49"),ink,muted,accent,danger,danger}:d->selected==0?QList<QColor>{bg,bg,ink,ink,accent,highlight,danger,muted,accent}:QList<QColor>{bg,ink,accent,highlight,danger,muted};
    r.image.fill(bg);
    // Solo and Keen use a half-tile margin; Net uses a fixed 16 px border. Trim that unused margin so
    // the playable grid, rather than the engine's window, fills the UI square.
    const int tile=w/(order()+1),margin=d->selected==3?(s.preset>=4?0:13):tile/2-3;r.crop=QRect(margin,margin,w-2*margin,h-2*margin);
    midend_force_redraw(s.me);emit boardChanged();
}
void PuzzlesClient::tap(qreal x,qreal y,int action) {
    if(!DeviceConfig::enabled("puzzles")||!d->active||d->choosing||(d->selected==2||d->selected>=4)||d->busy||!ready()||x<0||y<0||x>=1||y>=1)return;
    auto &s=d->current();const auto crop=s.render.crop;int px=crop.x()+qRound(x*crop.width()),py=crop.y()+qRound(y*crop.height());
    if(d->selected==3){
        // Net uses real mouse-button actions, without numeric entry. Holding
        // a tile requests locking without changing the selected tap mode.
        const int mode=action<0?s.number:action;if(mode<0||mode>2)return;
        const int button=mode==0?RIGHT_BUTTON:mode==1?LEFT_BUTTON:MIDDLE_BUTTON;
        const int release=mode==0?RIGHT_RELEASE:mode==1?LEFT_RELEASE:MIDDLE_RELEASE;
        midend_process_key(s.me,px,py,button);midend_process_key(s.me,px,py,release);
    }else{
        // Clear selection first so repeated notes toggle instead of deselecting.
        midend_process_key(s.me,-1,-1,LEFT_BUTTON);midend_process_key(s.me,-1,-1,LEFT_RELEASE);
        const bool notes=s.pencil&&s.number!=0;
        midend_process_key(s.me,px,py,notes?RIGHT_BUTTON:LEFT_BUTTON);
        midend_process_key(s.me,px,py,notes?RIGHT_RELEASE:LEFT_RELEASE);
        midend_process_key(s.me,px,py,'0'+s.number);
    }
    midend_stop_anim(s.me);midend_timer(s.me,10.0f);save();emit boardChanged();emit changed();
}
void PuzzlesClient::history(bool forward){if(!DeviceConfig::enabled("puzzles")||!d->active||d->choosing||d->selected>=4||d->busy||!ready())return;if(d->selected==2){if(forward)d->tiles.redo();else d->tiles.undo();return;}auto me=d->current().me;midend_process_key(me,0,0,forward?UI_REDO:UI_UNDO);midend_stop_anim(me);midend_timer(me,10.0f);save();emit boardChanged();emit changed();}
void PuzzlesClient::undo(){history(false);}
void PuzzlesClient::redo(){history(true);}
PuzzleBoard::PuzzleBoard(QQuickItem *parent):QQuickPaintedItem(parent){setAntialiasing(true);}
void PuzzleBoard::setClient(PuzzlesClient *client){
    if(m_client==client)return;if(m_client)disconnect(m_client,nullptr,this,nullptr);m_client=client;
    if(client){connect(client,&PuzzlesClient::boardChanged,this,[this](){m_image=m_client->image();update();});connect(client,&QObject::destroyed,this,[this](){m_client=nullptr;m_image={};update();emit clientChanged();});client->setPalette(m_palette);m_image=client->image();}else m_image={};update();emit clientChanged();
}
void PuzzleBoard::setPalette(const QVariantMap &palette){if(m_palette==palette)return;m_palette=palette;if(m_client)m_client->setPalette(palette);emit paletteChanged();}
void PuzzleBoard::paint(QPainter *painter){painter->setRenderHint(QPainter::SmoothPixmapTransform);if(!m_image.isNull())painter->drawImage(boundingRect(),m_image);}
