#include "games.h"
#include "deviceconfig.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSaveFile>
#include <algorithm>
#include <linux/input.h>
#include <sys/prctl.h>
#include <csignal>

namespace {
bool arcadeGame(const QString &id){return QStringList{"dariusg","rayforce","uopoko","goldnaxe"}.contains(id);}
}

QString GamesClient::root()const{
#if defined(THINKSMART_GAMES_TESTING) || defined(THINKSMART_VOICE_TESTING)
    return qEnvironmentVariable("THINKSMART_GAMES_ROOT");
#else
    return "/usr/local/share/thinksmart/games";
#endif
}
GamesClient::GamesClient(QObject *parent):QObject(parent),m_enabled(DeviceConfig::enabled("games")){
    connect(&m_navigationRepeat,&QTimer::timeout,this,[this](){
        if(!m_enabled||!m_active||m_testing||busy()||!m_navigationDirection){resetNavigation();return;}
        m_navigationRepeat.setInterval(130);
        emit navigationAction(m_navigationDirection<0?"up":"down");
    });
    connect(&m_controllerWatch,&QFileSystemWatcher::directoryChanged,this,[this](){
        updateControllerWatch();
        // udev may finish assigning permissions just after creating the node.
        QTimer::singleShot(250,this,[this](){if(m_enabled)updateControllerWatch();});
    });
    m_kill.setSingleShot(true);m_kill.setInterval(2000);
    connect(&m_kill,&QTimer::timeout,this,[this](){m_game.kill();});
    for(auto p:{&m_game,&m_monitor}){
        p->setChildProcessModifier([](){prctl(PR_SET_PDEATHSIG,SIGTERM);});
        p->setStandardErrorFile(QProcess::nullDevice());
    }
    m_game.setStandardOutputFile(QProcess::nullDevice());
    connect(&m_game,&QProcess::started,this,[this](){recordPlayed();m_status="Playing · hold Back + Start for one second to return";emit changed();});
    connect(&m_game,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){if(error==QProcess::FailedToStart)finish("Could not start this game");});
    connect(&m_game,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int code,QProcess::ExitStatus){finish(m_stopping||code==0?"Ready to play":"Game exited unexpectedly");});
    connect(&m_monitor,&QProcess::readyReadStandardOutput,this,[this](){
        m_buffer+=m_monitor.readAllStandardOutput();if(m_buffer.size()>16384){m_buffer.clear();return;}
        while(m_buffer.contains('\n')){
            const auto line=m_buffer.first(m_buffer.indexOf('\n'));m_buffer.remove(0,line.size()+1);
            const auto object=QJsonDocument::fromJson(line).object();if(!object.contains("connected"))continue;
            handleInput(object.toVariantMap());
        }
    });
    connect(&m_monitor,&QProcess::errorOccurred,this,[this](){m_input={{"error","Controller tester is unavailable"}};emit inputChanged();});
    connect(&m_monitor,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](){
        resetNavigation();const bool restart=m_monitorStopping;m_monitorStopping=false;if(restart)updateMonitor();
    });
    if(m_enabled){refresh();updateControllerWatch();}
}
GamesClient::~GamesClient(){
    for(auto p:{&m_monitor,&m_game}){p->disconnect(this);if(p->state()!=QProcess::NotRunning){p->terminate();if(!p->waitForFinished(500)){p->kill();p->waitForFinished(500);}}}
}
void GamesClient::refresh(){
    if(!m_enabled||busy())return;
    m_problem.clear();m_games.clear();QFile file(root()+"/catalogue.json");
    if(file.open(QIODevice::ReadOnly)&&file.size()<32768){
        const auto data=QJsonDocument::fromJson(file.readAll()).object();
        if(data.value("version")==1)for(const auto &v:data.value("games").toArray()){
            auto g=v.toObject();const auto id=g.value("id").toString();
            // The public selection file cannot supply arbitrary executables or arguments.
            if((!QStringList{"hcl","ccleste","pinball","opengw","ascentdx","gunroar","deadcells","wipeoutxl","neverball"}.contains(id)&&!arcadeGame(id))||g.value("title").toString().isEmpty())continue;
            const auto romName=id=="uopoko"?QString("uopokow"):id;
            bool dataPresent=arcadeGame(id)?QFileInfo::exists(root()+"/"+id+"/roms/"+romName+".zip")&&QFileInfo(root()+"/mame/engine").isExecutable()&&QFileInfo(root()+"/mame/core.so").isFile():!g.value("requiresData").toBool()||(QFileInfo(root()+"/pinball/engine").isExecutable()&&(QFileInfo::exists(root()+"/pinball/CADET.DAT")||QFileInfo::exists(root()+"/pinball/PINBALL.DAT")));
            if(id=="deadcells")dataPresent=QFileInfo(root()+"/deadcells/engine").isExecutable()&&QFileInfo(root()+"/deadcells/res.pak").isFile()&&QFileInfo(root()+"/deadcells/lib/sdl.hdll").isFile();
            if(id=="neverball")dataPresent=QFileInfo(root()+"/neverball/engine").isExecutable()&&QFileInfo(root()+"/neverball/data/sets.txt").isFile()&&QFileInfo(root()+"/neverball/data/neverball.zip").isFile();
            if(id=="wipeoutxl")dataPresent=QFileInfo(root()+"/wipeoutxl/engine").isExecutable()&&QFileInfo(root()+"/wipeoutxl/data/game.cue").isFile()&&QFileInfo(root()+"/wipeoutxl/data/data.bin").isFile();
            g.insert("installed",QFileInfo(root()+"/"+id+"/game").isExecutable()&&dataPresent);m_games<<g.toVariantMap();
        }
    }
    m_recent.clear();QFile history(historyPath());
    if(history.open(QIODevice::ReadOnly)&&history.size()<4096){
        const auto saved=QJsonDocument::fromJson(history.readAll()).object();
        const auto recent=saved.value("recent").toArray();
        if(saved.value("version")==1&&recent.size()<=10)for(const auto &entry:recent){
            const auto id=entry.toString();
            if(QRegularExpression("^[a-z0-9]{1,32}$").match(id).hasMatch()&&!m_recent.contains(id))m_recent<<id;
        }
    }
    sortRecentlyPlayed();
    m_status=m_games.isEmpty()?"No games installed · select games on the build computer":"Choose a game or connect a controller";emit changed();
}
QString GamesClient::historyPath()const{
#if defined(THINKSMART_GAMES_TESTING) || defined(THINKSMART_VOICE_TESTING)
    return root()+"/saves/recent.json";
#else
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/games/recent.json";
#endif
}
void GamesClient::sortRecentlyPlayed(){
    auto rank=[this](const QVariant &game){const int n=m_recent.indexOf(game.toMap().value("id").toString());return n<0?10:n;};
    std::stable_sort(m_games.begin(),m_games.end(),[&](const QVariant &a,const QVariant &b){return rank(a)<rank(b);});
}
void GamesClient::recordPlayed(){
    m_recent.removeAll(m_current);m_recent.prepend(m_current);while(m_recent.size()>10)m_recent.removeLast();
    QDir().mkpath(QFileInfo(historyPath()).absolutePath());QSaveFile file(historyPath());
    const auto bytes=QJsonDocument(QJsonObject{{"version",1},{"recent",QJsonArray::fromStringList(m_recent)}}).toJson(QJsonDocument::Compact);
    if(file.open(QIODevice::WriteOnly)){file.setPermissions(QFile::ReadOwner|QFile::WriteOwner);if(file.write(bytes)!=bytes.size()||!file.commit())m_problem="Could not save last-played order";}
    else m_problem="Could not save last-played order";
    sortRecentlyPlayed();
}
void GamesClient::play(const QString &id){
    if(!m_enabled||busy())return;
    bool found=false;for(const auto &g:m_games)if(g.toMap().value("id")==id&&g.toMap().value("installed").toBool())found=true;
    if(!found){m_problem=m_status="This game is not installed or needs its original data";emit changed();return;}
    // Re-read kernel devices at launch; a UI snapshot can be stale after unplug.
    if(!checkController()){m_problem=m_status="Connect a controller before starting a game.";emit changed();return;}
    resetNavigation();m_problem.clear();m_current=id;m_stopping=false;m_status="Switching audio source…";updateControllerWatch();emit changed();emit audioRequested();
}
void GamesClient::audioReady(bool ready){
    if(!busy()||m_game.state()!=QProcess::NotRunning)return;
    if(!ready){finish("Finish the current call or cast before playing");return;}
#if defined(THINKSMART_GAMES_TESTING) || defined(THINKSMART_VOICE_TESTING)
    const auto profile=root()+"/saves/"+m_current;
#else
    const auto profile=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/games/"+m_current;
#endif
    if(!QDir().mkpath(profile)){finish("Could not create game save folder");return;}
    QFile::setPermissions(profile,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    for(const auto &name:{QString("data"),QString("gamecontrollerdb.txt"),QString("images"),QString("sounds"),QString("res.pak")}){
        const auto source=root()+"/"+m_current+"/"+name,target=profile+"/"+name;
        if(QFileInfo::exists(source)&&!QFileInfo::exists(target)&&!QFile::link(source,target)){finish("Could not prepare game data");return;}
    }
    auto env=QProcessEnvironment::systemEnvironment();
    if(m_current=="opengw")env.insert("OPENGW_DATA_DIR",profile);
    if(m_current=="ascentdx"){env.insert("XDG_DATA_HOME",profile);env.insert("ALSOFT_LOGLEVEL","0");}
    if(m_current=="pinball"){env.insert("XDG_DATA_HOME",profile);env.insert("SDL_RENDER_DRIVER","opengles2");}
    if(m_current=="gunroar"&&!QDir().mkpath(profile+"/replay")){finish("Could not create replay folder");return;}
    env.insert("SDL_VIDEODRIVER","wayland");env.insert("SDL_AUDIODRIVER","alsa");
    env.insert("SDL_JOYSTICK_HIDAPI","0");env.insert("SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS","1");env.insert("CCLESTE_START_FULLSCREEN","1");
    if(QFileInfo::exists(root()+"/gamecontrollerdb.txt"))env.insert("SDL_GAMECONTROLLERCONFIG_FILE",root()+"/gamecontrollerdb.txt");
    m_game.setProcessEnvironment(env);m_game.setWorkingDirectory(profile);
    m_game.start(root()+"/"+m_current+"/game",m_current=="hcl"?QStringList{"-d"}:QStringList{});updateMonitor();
}
void GamesClient::stop(){
    if(!busy())return;
    m_stopping=true;
    if(m_game.state()==QProcess::NotRunning){finish("Ready to play");return;}
    m_status="Closing game…";m_game.terminate();m_kill.start();emit changed();
}
void GamesClient::finish(const QString &message){
    m_kill.stop();m_current.clear();resetNavigation();m_status=message;m_problem=message=="Ready to play"?QString():message;updateControllerWatch();emit changed();emit gameEnded();
}
void GamesClient::setTesting(bool active){if(m_testing!=(m_enabled&&active))resetNavigation();m_testing=m_enabled&&active;updateControllerWatch();}
void GamesClient::setActive(bool active){if(m_active!=(m_enabled&&active))resetNavigation();m_active=m_enabled&&active;updateControllerWatch();}
QString GamesClient::inputPath()const{
#if defined(THINKSMART_GAMES_TESTING) || defined(THINKSMART_VOICE_TESTING)
    return root()+"/input";
#else
    return "/sys/class/input";
#endif
}
QString GamesClient::nodePath()const{
#if defined(THINKSMART_GAMES_TESTING) || defined(THINKSMART_VOICE_TESTING)
    return root()+"/input-nodes";
#else
    return "/dev/input";
#endif
}
bool GamesClient::capability(const QByteArray &value,int bit){
    const auto words=value.simplified().split(' ');const int bits=int(sizeof(unsigned long)*8),word=words.size()-1-bit/bits;
    if(word<0||word>=words.size())return false;
    bool ok=false;const auto flags=words[word].toULongLong(&ok,16);return ok&&(flags&(quint64(1)<<(bit%bits)));
}
bool GamesClient::checkController(){
    QSet<QString> controllers;
    if(m_enabled)for(const auto &name:QDir(inputPath()).entryList({"event*"},QDir::Dirs|QDir::NoDotAndDotDot)){
        if(!QFileInfo(nodePath()+"/"+name).isReadable())continue;
        const auto base=inputPath()+"/"+name+"/device/capabilities/";
        QFile keys(base+"key"),axes(base+"abs");if(!keys.open(QIODevice::ReadOnly)||!axes.open(QIODevice::ReadOnly))continue;
        const auto keyBits=keys.read(2048),axisBits=axes.read(256);
        const bool hasAxes=(capability(axisBits,ABS_X)&&capability(axisBits,ABS_Y))||(capability(axisBits,ABS_HAT0X)&&capability(axisBits,ABS_HAT0Y));
        const bool dpad=capability(keyBits,BTN_DPAD_UP)&&capability(keyBits,BTN_DPAD_DOWN)&&capability(keyBits,BTN_DPAD_LEFT)&&capability(keyBits,BTN_DPAD_RIGHT);
        if(!hasAxes&&!dpad)continue;
        for(int key=BTN_JOYSTICK;key<BTN_DIGI;++key)if(capability(keyBits,key)){controllers.insert(name);break;}
    }
    const bool connected=!controllers.isEmpty();
    const bool arrived=m_controllerNodesKnown&&std::any_of(controllers.begin(),controllers.end(),[this](const QString &node){return !m_controllerNodes.contains(node);});
    m_controllerNodes=controllers;m_controllerNodesKnown=true;
    if(m_controllerConnected!=connected){m_controllerConnected=connected;if(connected&&m_problem=="Connect a controller before starting a game.")m_problem.clear();emit changed();}
    if(arrived)emit controllerArrived();
    return connected;
}
void GamesClient::updateControllerWatch(){
    if(m_enabled){
        if(m_controllerWatch.directories().isEmpty()&&QDir(nodePath()).exists())m_controllerWatch.addPath(nodePath());
        checkController();
    }else{
        const auto paths=m_controllerWatch.directories();if(!paths.isEmpty())m_controllerWatch.removePaths(paths);
        if(m_controllerConnected){m_controllerConnected=false;emit changed();}
    }
    updateMonitor();
}
void GamesClient::updateMonitor(){
    if(m_enabled&&(m_testing||busy()||(m_active&&m_controllerConnected))){
        if(m_monitor.state()==QProcess::NotRunning){resetNavigation();m_buffer.clear();auto env=QProcessEnvironment::systemEnvironment();env.insert("SDL_GAMECONTROLLERCONFIG_FILE",root()+"/gamecontrollerdb.txt");m_monitor.setProcessEnvironment(env);m_monitor.start(root()+"/thinksmart-gamepad",{});}
        // The helper emits changes only: a known released pad is already safe
        // when returning from a game/dialog, without discarding the next press.
        else if(!busy()&&!m_testing&&!m_navigationArmed)handleInput(m_input);
    }else{if(m_monitor.state()!=QProcess::NotRunning){m_monitorStopping=true;m_monitor.terminate();}resetNavigation();m_input.clear();emit inputChanged();}
}
void GamesClient::resetNavigation(){m_navigationRepeat.stop();m_navigationDirection=0;m_navigationArmed=false;m_navigationAccept=false;m_navigationBack=false;}
void GamesClient::handleInput(const QVariantMap &state){
    m_input=state;emit inputChanged();
    if(busy()){resetNavigation();if(state.value("exit").toBool())stop();return;}
    if(!m_enabled||!m_active||m_testing||!state.value("connected").toBool()||!state.value("mapped").toBool()){resetNavigation();return;}
    const auto buttons=state.value("buttons").toStringList();const auto axes=state.value("axes").toList();const int y=axes.size()>1?axes[1].toInt():0;
    const bool up=buttons.contains("dpup")||y<-7,down=buttons.contains("dpdown")||y>7;
    const int direction=up==down?0:up?-1:1;
    if(!m_navigationArmed){if(buttons.isEmpty()&&!direction)m_navigationArmed=true;return;}
    const bool accept=buttons.contains("a"),back=buttons.contains("b");
    const bool pressedAccept=accept&&!m_navigationAccept,pressedBack=back&&!m_navigationBack;
    m_navigationAccept=accept;m_navigationBack=back;
    if(direction!=m_navigationDirection){m_navigationDirection=direction;m_navigationRepeat.stop();if(direction)m_navigationRepeat.start(420);if(direction)emit navigationAction(direction<0?"up":"down");}
    if(pressedBack)emit navigationAction("back");else if(pressedAccept)emit navigationAction("play");
}
QJsonObject GamesClient::snapshot()const{return {{"enabled",m_enabled},{"busy",busy()},{"controllerConnected",m_controllerConnected},{"currentId",m_current},{"status",m_status},{"problem",m_problem},{"games",QJsonArray::fromVariantList(m_games)},{"input",QJsonObject::fromVariantMap(m_input)}};}

