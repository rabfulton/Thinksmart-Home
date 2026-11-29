#include "wordgamedata.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

static QByteArray resource(const QString &name){QFile f(":/wordlists/games/"+name);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
static void initialiseResources(){Q_INIT_RESOURCE(word_games);}
QJsonArray WordGameData::pack(const QString &game,QString &error){
    initialiseResources();
    static QJsonObject crosswords,synonyms;
    auto &cache=game=="synonyms"?synonyms:crosswords;
    if(cache.isEmpty()){
        const QString name=game=="synonyms"?"synonyms.json":"crosswords.json";
        const auto manifest=QJsonDocument::fromJson(resource("manifest.json")).object();
        const auto bytes=resource(name);
        if(bytes.isEmpty()||QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())!=manifest.value("files").toObject().value(name).toString()){
            error="The bundled word-game pack is missing or damaged.";return {};
        }
        cache=QJsonDocument::fromJson(bytes).object();
        if(cache.value("version").toInt()!=1){error="Unsupported word-game pack.";cache={};return {};}
    }
    auto entries=cache.value(game=="synonyms"?"questions":game).toArray();
    if(entries.isEmpty())error="No puzzles are available.";
    return entries;
}
QString WordGameData::licence(){initialiseResources();return QString::fromUtf8(resource("LICENSE"));}
QString WordGameData::savePath(const QString &game){return qEnvironmentVariable("THINKSMART_PUZZLES_DIR",QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/puzzles")+"/"+game+".json";}
bool WordGameData::write(const QString &game,const QJsonObject &state,QString &error){
    const auto path=savePath(game),folder=QFileInfo(path).absolutePath();bool ok=QDir().mkpath(folder);
    QFile::setPermissions(folder,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QSaveFile file(path);const auto bytes=QJsonDocument(state).toJson(QJsonDocument::Compact);
    ok=ok&&file.open(QIODevice::WriteOnly)&&file.setPermissions(QFile::ReadOwner|QFile::WriteOwner)&&file.write(bytes)==bytes.size()&&file.commit();
    error=ok?QString():QString("Cannot save progress. Check available storage.");return ok;
}
bool WordGameData::archive(const QString &game,QString &error){
    const auto path=savePath(game);if(!QFile::exists(path))return true;
    QString target=path+".invalid";for(int i=1;QFile::exists(target);++i)target=path+".invalid-"+QString::number(i);
    if(QFile::copy(path,target))return true;error="Cannot preserve the damaged save.";return false;
}
