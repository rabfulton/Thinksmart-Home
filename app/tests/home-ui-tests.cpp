#include "../wordgamedata.h"
#include "../display.h"
#include "../vrm.h"
#include "../library.h"
#include "../jellyfinimages.h"
#include "../weather.h"
#include <QScopeGuard>
#include "../news.h"
#include "../chessgame.h"
#include "../radio.h"
#include "radio-server.h"
#include "../controller.h"
#include <QtTest>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QAbstractTextDocumentLayout>
#include <QQuickWindow>
#include <QFont>
#include <QQuickItem>
#include <QQmlApplicationEngine>
#include "../cards/cardart.h"
#include <QQmlContext>
#include <QTemporaryDir>
#include <QProcess>
#include <QFile>
#include <QDir>
#include <memory>
#include <QWebSocketServer>
#include <QHostAddress>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QDataStream>
#include <QQmlPropertyMap>
#include <QMetaProperty>
#include <QBuffer>
#include <QPainter>

class HomeUiTests : public QObject {
    Q_OBJECT
    QTemporaryDir directory;
    QProcess helper;
    QLocalServer wifiServer;
    QList<QJsonObject> wifiRequests;
    std::unique_ptr<ScreenController> screen;
    std::unique_ptr<Controller> media;
    std::unique_ptr<VrmClient> energy;
    std::unique_ptr<WeatherClient> weather;
    std::unique_ptr<HeadlinesClient> headlines;
    std::unique_ptr<HackerNewsClient> hackerNews;
    std::unique_ptr<ChessGame> chessGame;
    std::unique_ptr<RadioCatalog> radio;
    std::unique_ptr<MediaLibrary> music,video;
    std::unique_ptr<QTcpServer> musicFixture,videoFixture;
    int musicRequests=0,musicDelay=0;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QQuickWindow *window=nullptr;
    QStringList warnings;
    void startVideoFixture(){
        videoFixture=std::make_unique<QTcpServer>();
        QVERIFY(videoFixture->listen(QHostAddress::LocalHost));
        connect(videoFixture.get(),&QTcpServer::newConnection,videoFixture.get(),[this](){
            while(auto socket=videoFixture->nextPendingConnection()){
                connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
                connect(socket,&QTcpSocket::readyRead,socket,[socket](){
                    const auto input=socket->property("input").toByteArray()+socket->readAll();
                    socket->setProperty("input",input);
                    if(!input.contains("\r\n\r\n"))return;
                    const auto path=QUrl::fromEncoded(input.split(' ').value(1)).path();
                    QByteArray body,type="application/json";
                    if(path.startsWith("/Items/")&&path.endsWith("/Images/Primary")){
                        const int index=path.section('/',2,2).toInt();
                        const int hue=(index*53+190)%360;
                        QImage poster(200,300,QImage::Format_RGB32);
                        poster.fill(QColor::fromHsv(hue,155,65));
                        QPainter painter(&poster);
                        painter.setRenderHint(QPainter::Antialiasing);
                        painter.setPen(Qt::NoPen);
                        painter.setBrush(QColor::fromHsv((hue+48)%360,120,220));
                        painter.drawEllipse(QRect(40,45+index*5,120,120));
                        painter.setBrush(QColor::fromHsv(hue,145,115));
                        painter.drawPolygon(QPolygon{{0,245},{95+index*7,125},{200,265},{200,300},{0,300}});
                        painter.end();
                        QBuffer buffer(&body);
                        buffer.open(QIODevice::WriteOnly);
                        QVERIFY(poster.save(&buffer,"PNG"));
                        type="image/png";
                    }else{
                        QJsonArray items;
                        if(path=="/Users/demo/Items"){
                            const QStringList titles{"The Last Beacon","Paper Planets","A River in Winter","The Quiet Hours",
                                                     "Copper Sky","The Night Train","Beyond the Ridge","Small Wonders"};
                            for(int i=0;i<titles.size();++i)
                                items.append(QJsonObject{{"Id",QString::number(i)},{"Name",titles[i]},
                                    {"Type","Movie"},{"ProductionYear",2005+i*2},{"ImageTags",QJsonObject{{"Primary","demo"}}}});
                        }
                        body=QJsonDocument(QJsonObject{{"Items",items},{"TotalRecordCount",items.size()}}).toJson(QJsonDocument::Compact);
                    }
                    socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: "+type+
                                  "\r\nContent-Length: "+QByteArray::number(body.size())+"\r\n\r\n"+body);
                    socket->disconnectFromHost();
                });
            }
        });
        const QJsonObject connection{{"url",QString("http://127.0.0.1:%1/").arg(videoFixture->serverPort())},
                                     {"accessToken","fixture-only"},{"userId","demo"},{"allowHttp",true}};
        write("demo-video.json",QJsonDocument(QJsonObject{{"jellyfin",connection}}).toJson());
        const auto configPath=directory.filePath("demo-video.json");
        QVERIFY(QFile::setPermissions(configPath,QFile::ReadOwner|QFile::WriteOwner));
        qputenv("THINKSMART_MEDIA_CONFIG",configPath.toUtf8());
    }
    void startMusicFixture(){
        musicFixture=std::make_unique<QTcpServer>();QVERIFY(musicFixture->listen(QHostAddress::LocalHost));musicRequests=0;musicDelay=0;
        connect(musicFixture.get(),&QTcpServer::newConnection,musicFixture.get(),[this](){while(musicFixture->hasPendingConnections()){
            auto socket=musicFixture->nextPendingConnection();connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
            connect(socket,&QTcpSocket::readyRead,socket,[this,socket](){
                const auto input=socket->property("input").toByteArray()+socket->readAll();socket->setProperty("input",input);if(!input.contains("\r\n\r\n"))return;
                ++musicRequests;const QUrl url=QUrl::fromEncoded(input.split(' ').value(1));const QUrlQuery query(url);QJsonObject response{{"status","ok"}};
                if(url.path().endsWith("getGenres.view"))response.insert("genres",QJsonObject{{"genre",QJsonArray{QJsonObject{{"value","Jazz & Blues"},{"albumCount",3}},QJsonObject{{"value","Folk"},{"albumCount",4}}}}});
                else if(url.path().endsWith("getArtist.view"))response.insert("artist",QJsonObject{{"album",QJsonArray{QJsonObject{{"id","album-0"},{"name","Album 1"},{"artist","Fixture artist"}}}}});
                else if(url.path().endsWith("getAlbum.view"))response.insert("album",QJsonObject{{"song",QJsonArray{QJsonObject{{"id","song-1"},{"title","First track"},{"artist","Fixture artist"}},QJsonObject{{"id","song-2"},{"title","Second track"},{"artist","Fixture artist"}}}}});
                else {
                    const bool search=url.path().endsWith("search3.view");const auto mode=query.queryItemValue("type");const int total=search?1:mode=="byGenre"?3:mode=="byYear"?4:130;
                    const int offset=query.queryItemValue(search?"songOffset":"offset").toInt();QJsonArray rows;
                    for(int i=offset;i<qMin(offset+60,total);i++)rows.append(QJsonObject{{"id",QString("%1-%2").arg(search?"song":"album").arg(i)},{"name",QString("Album %1").arg(i+1)},{"title",search?QString("A search result"):QString("Album %1").arg(i+1)},{"artist",QString("Artist %1").arg(i%8+1)}});
                    QJsonObject found{{search?"song":"album",rows}};
                    if(search){found.insert("artist",QJsonArray{QJsonObject{{"id","artist-1"},{"name","Fixture artist"}}});found.insert("album",QJsonArray{QJsonObject{{"id","album-0"},{"name","Album 1"},{"artist","Fixture artist"}}});}
                    response.insert(search?"searchResult3":"albumList2",found);
                }
                const auto body=QJsonDocument(QJsonObject{{"subsonic-response",response}}).toJson(QJsonDocument::Compact);
                const QByteArray reply="HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+QByteArray::number(body.size())+"\r\n\r\n"+body;
                QTimer::singleShot(musicDelay,socket,[socket,reply](){socket->write(reply);socket->disconnectFromHost();});
            });
        }});
        write("no-media.json",QJsonDocument(QJsonObject{{"navidrome",QJsonObject{{"url",QString("http://127.0.0.1:%1/").arg(musicFixture->serverPort())},{"apiKey","fixture-music-key"},{"allowHttp",true}}}}).toJson());QFile::setPermissions(directory.filePath("no-media.json"),QFile::ReadOwner|QFile::WriteOwner);
    }
    void seedNews(){
        const auto path=QStandardPaths::writableLocation(QStandardPaths::CacheLocation)+"/news/";QDir().mkpath(path);
        auto save=[&](const QString &name,const QJsonObject &o){QFile f(path+name+".json");if(f.open(QIODevice::WriteOnly)){f.setPermissions(QFile::ReadOwner|QFile::WriteOwner);f.write(QJsonDocument(o).toJson(QJsonDocument::Compact));}};
        const auto now=QDateTime::currentSecsSinceEpoch();
        QJsonArray items;
        for(int i=0;i<8;i++)items.append(QJsonObject{{"id",QString::number(i)},{"title",i%2?"Markets look ahead to the next economic outlook":"International talks focus on cooperation and trade"},{"source",i%2?"Finance desk":"World desk"},{"section",i%2?"FINANCE":"WORLD"},{"when","13 Nov · 16:30"},{"summary","A sample feed summary, presented as native text."}});
        save("headlines-WORLD_FINANCE",{{"updated",now},{"items",items}});
        save("hn-stories",{{"updated",now},{"items",QJsonArray{QJsonObject{{"id","101"},{"title","Building small, useful software"},{"domain","example.test"},{"by","sample_author"},{"points",127},{"count",2},{"kids",QJsonArray{201}}},QJsonObject{{"id","102"},{"title","A closer look at how modern compilers work"},{"domain","example.test"},{"by","another_author"},{"points",83},{"count",0},{"kids",QJsonArray{}}}}}});
        save("hn-thread-101",{{"id","101"},{"updated",now},{"roots",10},{"nodes",QJsonObject{
            {"201",QJsonObject{{"id","201"},{"by","sample_reader"},{"when","13 Nov · 16:32"},{"text","A useful discussion with a reply below."},{"kids",QJsonArray{202}}}},
            {"202",QJsonObject{{"id","202"},{"by","another_reader"},{"when","13 Nov · 16:34"},{"text","This nested reply stays inside the native reader."},{"kids",QJsonArray{}}}}
        }}});
    }
    void write(const QString &name,const QByteArray &value) {
        QFile file(directory.filePath(name));QVERIFY(file.open(QIODevice::WriteOnly));file.write(value);
    }
    QObject *object(const char *name) {
        const auto key=QString::fromUtf8(name);if(auto found=window->findChild<QObject *>(key))return found;
        // ListView delegates have a visual parent, but need not be QObject children of the window.
        std::function<QQuickItem *(QQuickItem *)> find=[&](QQuickItem *item)->QQuickItem *{if(item->objectName()==key)return item;for(auto child:item->childItems())if(auto found=find(child))return found;return nullptr;};
        return find(window->contentItem());
    }
    void click(const char *name) {
        auto item=qobject_cast<QQuickItem *>(object(name));
        QVERIFY2(item,name);QVERIFY2(item->isVisible(),name);if(!screen->sleeping())QVERIFY2(item->isEnabled(),name);
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,item->mapToScene(QPointF(item->width()/2,item->height()/2)).toPoint());
        QCoreApplication::processEvents();
    }
    void prepareWakeAssets(){
        QDir().mkpath(directory.filePath("wake-model"));
        for(const auto &name:{"encoder.onnx","decoder.onnx","joiner.onnx","tokens.txt"})write("wake-model/"+QString(name),"fixture");
        write("sheila.txt","fixture");write("wake-trigger","");
    }
    QByteArray action() {
        QFile file(directory.filePath("action"));if(!file.open(QIODevice::ReadOnly))return {};return file.readAll();
    }
private slots:
    void initTestCase() {
        registerVideoTypes();
        QVERIFY(directory.isValid());QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,directory.filePath("settings"));
        QCoreApplication::setOrganizationName("ThinkSmartTests");QCoreApplication::setApplicationName("HomeUI");
        qputenv("THINKSMART_DISABLE_BLUETOOTH","1");
        qputenv("THINKSMART_DISABLE_WEATHER","1");
        qputenv("THINKSMART_DISABLE_MARKETS","1");
        qputenv("THINKSMART_DISABLE_NEWS","1");
        qputenv("THINKSMART_NEWS_FILE",directory.filePath("news-settings.json").toUtf8());
        qputenv("THINKSMART_DEVICE_CONFIG",directory.filePath("device.json").toUtf8());
        qputenv("THINKSMART_CHESS_ENGINE",(QCoreApplication::applicationDirPath()+"/fake-chess-engine").toUtf8());
        qputenv("XDG_CACHE_HOME",directory.filePath("cache").toUtf8());
        qputenv("XDG_DATA_HOME",directory.filePath("data").toUtf8());
        qputenv("THINKSMART_PERSONAL_DIR",directory.filePath("personal").toUtf8());
        qputenv("THINKSMART_ASSISTANT_DIR",directory.filePath("assistant").toUtf8());
        qputenv("THINKSMART_WAKEWORD_AUDIO",(QCoreApplication::applicationDirPath()+"/fake-wakeword").toUtf8());
        qputenv("THINKSMART_WAKEWORD_MODEL",directory.filePath("wake-model").toUtf8());
        qputenv("THINKSMART_WAKEWORD_KEYWORDS",directory.filePath("sheila.txt").toUtf8());
        qputenv("THINKSMART_WAKE_TEST_TRIGGER",directory.filePath("wake-trigger").toUtf8());
        qputenv("THINKSMART_VOICE_CONFIG",directory.filePath("voice.json").toUtf8());
        qputenv("THINKSMART_VOICE_AUDIO",(QCoreApplication::applicationDirPath()+"/fake-voice-audio").toUtf8());
        qputenv("THINKSMART_VRM_CONFIG",directory.filePath("not-configured.json").toUtf8());
        qputenv("THINKSMART_WIFI_SOCKET",directory.filePath("wifi.sock").toUtf8());
        QVERIFY(wifiServer.listen(directory.filePath("wifi.sock")));
        connect(&wifiServer,&QLocalServer::newConnection,this,[this](){while(wifiServer.hasPendingConnections()){
            auto client=wifiServer.nextPendingConnection();client->setParent(this);connect(client,&QLocalSocket::disconnected,client,&QObject::deleteLater);
            connect(client,&QLocalSocket::readyRead,this,[this,client](){
                const auto bytes=client->property("input").toByteArray()+client->readAll();client->setProperty("input",bytes);if(!bytes.contains('\n'))return;
                const auto request=QJsonDocument::fromJson(bytes.trimmed()).object();wifiRequests.append(request);
                QJsonObject response{{"ok",true},{"message","Saved"}};
                if(request.value("action")=="status")response={{"ok",true},{"status","Connected"},{"addresses","192.0.2.10"},{"connecting",false},
                    {"networks",QJsonArray{QJsonObject{{"id","fixture-access-point"},{"ssid","Studio Wi-Fi"},{"strength",82},{"security","wpa-psk"},{"connected",false},{"savedId",""}}}},
                    {"saved",QJsonArray{QJsonObject{{"id","fixture-profile"},{"ssid","Saved network"},{"name","Saved network"},{"autoconnect",true},{"priority",100},{"security","wpa-psk"},{"connected",true}}}}};
                client->write(QJsonDocument(response).toJson(QJsonDocument::Compact)+'\n');client->disconnectFromServer();
            });
        }});
        qputenv("THINKSMART_POWER_SOCKET",directory.filePath("control.sock").toUtf8());
        qputenv("THINKSMART_CONTROL_SOCKET",directory.filePath("home.sock").toUtf8());
        write("fake-audio",R"SH(#!/bin/sh
printf '%s\n' '{"event":"started"}' '{"event":"levels","rawDbfs":-25,"cleanDbfs":-45,"linearDbfs":-35,"elapsed":1,"clippedPercent":0,"cpuPercent":12}'
exec sleep 20
)SH");
        QFile::setPermissions(directory.filePath("fake-audio"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        write("fake-preview",R"SH(#!/bin/sh
printf '%s\n' "$@" > "$THINKSMART_VOICE_PREVIEW_LOG"
exec sleep 20
)SH");
        QFile::setPermissions(directory.filePath("fake-preview"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        qputenv("THINKSMART_VOICE_PREVIEW_DIR",directory.filePath("previews").toUtf8());
        qputenv("THINKSMART_VOICE_PREVIEW_LOG",directory.filePath("preview.log").toUtf8());
        write("reference.s16",QByteArray(960,'\0'));
        qputenv("THINKSMART_AUDIO_LAB",directory.filePath("fake-audio").toUtf8());
        qputenv("THINKSMART_AUDIO_REFERENCE",directory.filePath("reference.s16").toUtf8());
        write("brightness","2048\n");write("maximum","4095\n");write("action","");
        helper.start(QCoreApplication::applicationDirPath()+"/thinksmart-power",{"--test-directory",directory.path()});
        QVERIFY(helper.waitForStarted());QTRY_VERIFY(QFile::exists(directory.filePath("control.sock")));
    }
    void init() {
        qputenv("THINKSMART_MEDIA_CONFIG",directory.filePath("no-media.json").toUtf8());
        qunsetenv("THINKSMART_CALLS_TEST_CAMERA");
        qputenv("THINKSMART_WEATHER_CONFIG",directory.filePath("weather-location.json").toUtf8());QFile::remove(DeviceConfig::weatherPath());
        QFile::remove(directory.filePath("news-settings.json"));
        QSettings settings;settings.clear();settings.sync();warnings.clear();wifiRequests.clear();write("action","");
        qputenv("THINKSMART_DASHBOARD_CONFIG",directory.filePath("dashboard.json").toUtf8());
        QFile::remove(directory.filePath("dashboard.json"));QFile::remove(directory.filePath("dashboard.json.bak"));
        qputenv("THINKSMART_WAKE_CHIME_PLAYER","/usr/bin/true");
        qputenv("THINKSMART_WAKE_TEST_ARGUMENTS",directory.filePath("wake-arguments.json").toUtf8());
        QFile::remove(directory.filePath("assistant/wakeword.json"));
        QDir(directory.filePath("personal")).removeRecursively();
        const bool publicScreenshots=QByteArray(QTest::currentTestFunction())=="capturePublicScreenshots";
        QJsonObject modules;
        if(publicScreenshots)
            for(const auto &id:{"bluetooth","calls","cast","jellyfin","vrm"})modules.insert(id,true);
        if(QByteArray(QTest::currentTestFunction()).startsWith("cards")){
            modules.insert("cards",true);
            qputenv("THINKSMART_CARDS_DIR",directory.filePath("cards").toUtf8());
            QDir(directory.filePath("cards")).removeRecursively();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("puzzles"))modules.insert("puzzles",true);
        qputenv("THINKSMART_PUZZLES_DIR",directory.filePath("puzzles").toUtf8());
        QDir(directory.filePath("puzzles")).removeRecursively();
        if(QByteArray(QTest::currentTestFunction()).startsWith("games"))modules.insert("games",true);
        qputenv("THINKSMART_GAMES_ROOT",directory.filePath("games").toUtf8());
        if(QByteArray(QTest::currentTestFunction()).startsWith("games")){
            QFile::remove(directory.filePath("games/saves/recent.json"));
            QDir().mkpath(directory.filePath("games/input/event0/device/capabilities"));QDir().mkpath(directory.filePath("games/input-nodes"));
            write("games/input/event0/device/capabilities/key","1000000000000 0 0 0 0\n");write("games/input/event0/device/capabilities/abs","3\n");write("games/input-nodes/event0","");
            QDir().mkpath(directory.filePath("games/ccleste/data"));
            write("games/ccleste/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(directory.filePath("games/ccleste/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
            QDir().mkpath(directory.filePath("games/hcl/data"));
            write("games/hcl/game","#!/bin/sh\nexec sleep 30\n");QFile::setPermissions(directory.filePath("games/hcl/game"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
            write("games/catalogue.json",QJsonDocument(QJsonObject{{"version",1},{"games",QJsonArray{
                QJsonObject{{"id","hcl"},{"title","Hydra Castle Labyrinth"},{"controls","D-pad / left stick: move · A: jump · X: attack · Start: menu"}},
                QJsonObject{{"id","ccleste"},{"title","Celeste Classic"},{"controls","D-pad / left stick: move · A: jump · B: dash · Start: menu"}},
                QJsonObject{{"id","opengw"},{"title","OpenGW"},{"controls","Left stick: move · Right stick: aim/fire · A: select · LB/RB: bomb · Start: pause"}}
            }}}).toJson());
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("calls"))modules.insert("calls",true);
        if(QByteArray(QTest::currentTestFunction()).startsWith("cast")){modules.insert("cast",true);modules.insert("calls",true);}
        qputenv("THINKSMART_CAST_SOCKET",directory.filePath("cast.sock").toUtf8());qputenv("THINKSMART_CAST_TEST_NO_VIDEO","1");
        QDir().mkpath(directory.filePath("runtime"));qputenv("XDG_RUNTIME_DIR",directory.filePath("runtime").toUtf8());
        qputenv("THINKSMART_CALLS_CONFIG",directory.filePath("no-calls.json").toUtf8());
        if(QByteArray(QTest::currentTestFunction())=="moduleProfiles"){
            QFETCH(QStringList,enabledModules);for(const auto &name:DeviceConfig::names())modules.insert(name,enabledModules.contains(name));
        }
        if(QByteArray(QTest::currentTestFunction())=="moduleSpeechSchemas")for(const auto &id:{"radio","weather","vrm","notes","iptv","navidrome"})modules.insert(id,false);
        qputenv("THINKSMART_RECIPES_FILE",directory.filePath("recipes.json").toUtf8());qputenv("THINKSMART_RECIPES_CONFIG",directory.filePath("recipe-settings.json").toUtf8());
        QFile::remove(directory.filePath("recipes.json"));QFile::remove(directory.filePath("recipe-settings.json"));
        if(publicScreenshots||QByteArray(QTest::currentTestFunction()).startsWith("recipes")||QByteArray(QTest::currentTestFunction()).startsWith("wakeConversation"))modules.insert("recipes",true);
        qputenv("THINKSMART_MARKETS_FILE",directory.filePath("markets.json").toUtf8());qputenv("THINKSMART_MARKETS_CACHE",directory.filePath("markets-cache.json").toUtf8());
        QFile::remove(directory.filePath("markets.json"));QFile::remove(directory.filePath("markets-cache.json"));
        if(publicScreenshots||QByteArray(QTest::currentTestFunction()).startsWith("markets"))modules.insert("markets",true);
        qputenv("THINKSMART_AUDIOBOOKS_FILE",directory.filePath("audiobooks.json").toUtf8());qputenv("THINKSMART_AUDIOBOOKS_CACHE",directory.filePath("audiobooks-cache").toUtf8());qputenv("THINKSMART_DISABLE_AUDIOBOOKS","1");QFile::remove(directory.filePath("audiobooks.json"));QDir(directory.filePath("audiobooks-cache")).removeRecursively();
        qunsetenv("THINKSMART_MEDIA_TEST_PLAYER");
        if(QByteArray(QTest::currentTestFunction()).startsWith("audiobooks")){
            modules.insert("audiobooks",true);qputenv("THINKSMART_MEDIA_TEST_PLAYER","/usr/bin/true");QDir().mkpath(directory.filePath("audiobooks-cache/books"));
            QJsonArray tracks;for(int i=0;i<2;i++)tracks.append(QJsonObject{{"id",QString::number(i+1)},{"number",i+1},{"title",i?"Loomings":"Etymology and Extracts"},{"duration",180},{"url","https://archive.org/example-test.mp3"}});
            auto book=AudiobooksClient::initialBook();book.insert("tracks",tracks);book.insert("description","A voyage aboard the Pequod, narrated by Ishmael.");book.insert("chapterCount",2);write("audiobooks-cache/books/753.json",QJsonDocument(book).toJson());
            auto recommendation=book;recommendation.remove("tracks");recommendation.insert("id","catalog:moby-dick-by-herman-melville");recommendation.insert("genres",QJsonArray{"Adventure"});recommendation.insert("rank",1);
            write("audiobooks-cache/discovery.json",QJsonDocument(QJsonObject{{"top",QJsonArray{recommendation}},{"picks",QJsonArray{QJsonObject{{"id","catalog:moby-dick-by-herman-melville"},{"title","Moby Dick"},{"catalogUrl",book.value("catalogUrl")},{"period","202508"}}}},{"periods",QJsonArray{QJsonObject{{"id","202508"},{"label","Aug 2025 · Monthly picks"}}}}}).toJson());
        }
        qputenv("THINKSMART_TVARCHIVE_FILE",directory.filePath("tvarchive-state.json").toUtf8());qputenv("THINKSMART_TVARCHIVE_CACHE",directory.filePath("tvarchive-cache.json").toUtf8());qputenv("THINKSMART_DISABLE_TVARCHIVE","1");qunsetenv("THINKSMART_TVARCHIVE_TEST_AUDIO");QFile::remove(directory.filePath("tvarchive-state.json"));QFile::remove(directory.filePath("tvarchive-cache.json"));
        if(publicScreenshots||QByteArray(QTest::currentTestFunction()).startsWith("tvArchive")){
            modules.insert("tvarchive",true);qputenv("THINKSMART_TVARCHIVE_TEST_AUDIO","1");qputenv("THINKSMART_MEDIA_TEST_PLAYER","/usr/bin/true");
            QJsonArray files;for(int n=1;n<=3;n++)files.append(QJsonObject{{"name",QString("Example Show/Season %1/Example Show S%1E01 - Pilot.mp4").arg(n)},{"size","50000000"},{"length","1200"}});
            write("tvarchive-cache.json",QJsonDocument(QJsonObject{{"version",1},{"collection",TvArchiveClient::collection()},{"updated",QDateTime::currentSecsSinceEpoch()},{"episodes",TvArchiveClient::parseCatalogue({{"files",files}})}}).toJson());
        }
        const bool iptvTest=QByteArray(QTest::currentTestFunction()).startsWith("iptv") || QByteArray(QTest::currentTestFunction())=="wifiDialogKeyboardAndSavedPreferences";
        qputenv("THINKSMART_IPTV_FILE",directory.filePath("iptv-favourites.json").toUtf8());
        qputenv("THINKSMART_IPTV_CACHE",directory.filePath("iptv-cache.json").toUtf8());
        qputenv("THINKSMART_RADIO_FAVOURITES_FILE",directory.filePath("radio-favourites.json").toUtf8());QFile::remove(directory.filePath("radio-favourites.json"));
        QFile::remove(directory.filePath("iptv-favourites.json"));QFile::remove(directory.filePath("iptv-cache.json"));
        if(publicScreenshots||iptvTest){
            modules.insert("iptv",true);
            const QJsonArray rows{QJsonObject{{"id","fixture-tv"},{"name","World News"},{"country","GB"},{"categories",QJsonArray{"news"}},{"quality","720p"},{"labels",QJsonArray{}},{"origin","custom"},{"url","http://127.0.0.1:1/private-test.m3u8?token=fixture-secret"}}};
            write("iptv-cache.json",QJsonDocument(QJsonObject{{"version",1},{"updated",double(QDateTime::currentSecsSinceEpoch())},{"channels",rows}}).toJson());
            write("iptv-favourites.json",QJsonDocument(QJsonObject{{"version",1},{"favourites",rows}}).toJson());
        }
        write("device.json",QJsonDocument(QJsonObject{{"version",1},{"modules",modules}}).toJson());DeviceConfig::reload();
        if(QByteArray(QTest::currentTestFunction()).startsWith("games")){
            auto config=DashboardConfig::defaults(DeviceConfig::modules());auto pages=config.value("pages").toArray();
            pages.append(QJsonObject{{"id","games"},{"title","Games"},{"kind","widgets"},{"widgets",QJsonArray{"games"}}});config.insert("pages",pages);
            QString error;QVERIFY(DashboardConfig::write(config,error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("cards")){
            QJsonArray pages{QJsonObject{{"id","home"},{"title","Home"},{"kind","widgets"},{"widgets",QJsonArray{"chess","cards"}}}};
            if(QByteArray(QTest::currentTestFunction())=="cardsFullPage")
                pages.append(QJsonObject{{"id","table"},{"title","Cards"},{"kind","module"},{"module","cards"}});
            QString error;QVERIFY(DashboardConfig::write({{"version",1},{"modules",QJsonObject{}},{"pages",pages}},error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("application")){
            const QJsonArray pages{QJsonObject{{"id","home"},{"title","Home"},{"kind","widgets"},{"widgets",QJsonArray{"news","notes","chess"}}}};
            QString error;QVERIFY(DashboardConfig::write({{"version",1},{"modules",QJsonObject{}},{"pages",pages}},error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction())=="iptvBrowserSavesCustomStreams"){
            auto config=DashboardConfig::defaults(DeviceConfig::modules());auto pages=config.value("pages").toArray();
            pages.append(QJsonObject{{"id","tv"},{"title","TV"},{"kind","widgets"},{"widgets",QJsonArray{"iptv"}}});config.insert("pages",pages);
            QString error;QVERIFY(DashboardConfig::write(config,error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("audiobooks")){
            auto config=DashboardConfig::defaults(DeviceConfig::modules());auto pages=config.value("pages").toArray();pages.append(QJsonObject{{"id","dev-books"},{"title","Dev"},{"kind","widgets"},{"widgets",QJsonArray{"audiobooks"}}});config.insert("pages",pages);QString error;QVERIFY(DashboardConfig::write(config,error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("recipes")){
            auto config=DashboardConfig::defaults(DeviceConfig::modules());auto pages=config.value("pages").toArray();pages.append(QJsonObject{{"id","dev-recipes"},{"title","Dev"},{"kind","widgets"},{"widgets",QJsonArray{"recipes"}}});config.insert("pages",pages);QString error;QVERIFY(DashboardConfig::write(config,error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("tvArchive")){
            auto config=DashboardConfig::defaults(DeviceConfig::modules());auto pages=config.value("pages").toArray();pages.append(QJsonObject{{"id","dev-tv"},{"title","Dev"},{"kind","widgets"},{"widgets",QJsonArray{"tvarchive"}}});config.insert("pages",pages);QString error;QVERIFY(DashboardConfig::write(config,error));DeviceConfig::reload();
        }
        if(QByteArray(QTest::currentTestFunction()).startsWith("markets")){
            auto config=DashboardConfig::defaults(DeviceConfig::modules());auto pages=config.value("pages").toArray();pages.append(QJsonObject{{"id","markets-room"},{"title","Markets"},{"kind","widgets"},{"widgets",QJsonArray{"markets"}}});config.insert("pages",pages);QString error;QVERIFY(DashboardConfig::write(config,error));DeviceConfig::reload();
        }
        if(publicScreenshots||QByteArray(QTest::currentTestFunction()).startsWith("markets")){
            QJsonObject quotes,charts;const auto now=QDateTime::currentSecsSinceEpoch();
            for(const auto &symbol:{"^GSPC","DX-Y.NYB","NVDA","BTC-USD","ETH-USD"}){
                const QString name=symbol;const double value=name=="NVDA"?155.0:name=="BTC-USD"?64000.0:name=="ETH-USD"?1800.0:name=="DX-Y.NYB"?103.0:7340.0;
                quotes.insert(name,QJsonObject{{"symbol",name},{"label",name=="^GSPC"?"S&P 500":name=="DX-Y.NYB"?"DXY":name},{"name",name=="NVDA"?"NVIDIA Corporation":name=="^GSPC"?"S&P 500":name},{"price",value},{"percent",1.23},{"currency","USD"},{"quoteTime",now},{"fetchedAt",now},{"instrumentType","CRYPTOCURRENCY"},{"changePeriod","day"}});
                if(publicScreenshots){
                    auto quote=quotes.value(name).toObject();
                    quote.insert("instrumentType",name.endsWith("-USD")?"CRYPTOCURRENCY":name=="NVDA"?"EQUITY":"INDEX");
                    quote.insert("marketStatus","Open");
                    if(name=="DX-Y.NYB")quote.insert("percent",-0.24);
                    quotes.insert(name,quote);
                }
                QJsonArray points;for(int i=0;i<40;i++)points.append(QJsonObject{{"time",now-(40-i)*300},{"value",value*(0.98+i*0.0005+std::sin(i*0.6)*0.002)}});
                for(const auto &range:{"1D","1W","1M","1Y"})charts.insert(name+":"+range,QJsonObject{{"points",points},{"fetchedAt",now}});
            }
            write("markets-cache.json",QJsonDocument(QJsonObject{{"version",1},{"quotes",quotes},{"charts",charts}}).toJson());
        }
        if(QByteArray(QTest::currentTestFunction())=="configuredPagesRenderAndRouteModules"){
            const QJsonArray pages{QJsonObject{{"id","home"},{"title","Home"},{"kind","widgets"},{"widgets",QJsonArray{"radio"}}},QJsonObject{{"id","room"},{"title","Room"},{"kind","widgets"},{"widgets",QJsonArray{"assistant","weather"}}},QJsonObject{{"id","games"},{"title","Games"},{"kind","module"},{"module","chess"}},QJsonObject{{"id","games2"},{"title","Second board"},{"kind","module"},{"module","chess"}}};
            QString error;QVERIFY(DashboardConfig::write({{"version",1},{"modules",QJsonObject{}},{"pages",pages}},error));DeviceConfig::reload();
        }
        qputenv("THINKSMART_VOICE_PREVIEW_PLAYER",directory.filePath("fake-preview").toUtf8());write("preview.log","");
        QDir().mkpath(directory.filePath("previews"));
        QByteArray preview;QDataStream wav(&preview,QIODevice::WriteOnly);wav.setByteOrder(QDataStream::LittleEndian);
        wav.writeRawData("RIFF",4);wav<<quint32(36+4800);wav.writeRawData("WAVEfmt ",8);wav<<quint32(16)<<quint16(1)<<quint16(1)<<quint32(24000)<<quint32(48000)<<quint16(2)<<quint16(16);wav.writeRawData("data",4);wav<<quint32(4800);preview.append(QByteArray(4800,'\0'));
        for(const auto &name:{"cedar.wav","marin.wav","willow.wav","echo.wav","shimmer.wav"}){
            write("previews/"+QString(name),preview);
        }
        QDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation)+"/radio-browser").removeRecursively();
        seedNews();
        QDir(directory.filePath("wake-model")).removeRecursively();QFile::remove(directory.filePath("sheila.txt"));
        write("voice.json",R"({"provider":"openai","apiKey":"test-local-only","model":"gpt-realtime-2.1-mini","voice":"marin"})");
        QFile::setPermissions(directory.filePath("voice.json"),QFile::ReadOwner|QFile::WriteOwner);
        QDir().mkpath(directory.filePath("assistant/personalities"));
        for(const auto &file:QDir(directory.filePath("assistant/personalities")).entryList(QDir::Files))QFile::remove(directory.filePath("assistant/personalities/"+file));
        write("assistant/system.md","# Common system\nUse local tools for device data.\n");
        write("assistant/household.md","# Household\nTest person prefers jazz.\n");
        QFile livePolicy(QFINDTESTDATA("../deploy/assistant/live.md"));QVERIFY(livePolicy.open(QIODevice::ReadOnly));write("assistant/live.md",livePolicy.readAll());
        QFile backendPolicy(QFINDTESTDATA("../deploy/assistant/backend.md"));QVERIFY(backendPolicy.open(QIODevice::ReadOnly));write("assistant/backend.md",backendPolicy.readAll());
        write("assistant/personalities/warm.md","# Warm companion\nBe warm and considerate.\n");
        write("assistant/personalities/brief.md","# Brief and practical\nBe very brief.\n");
        if(QByteArray(QTest::currentTestFunction())=="musicLibraryCompactBrowsing"||QByteArray(QTest::currentTestFunction())=="musicQueueControls"||QByteArray(QTest::currentTestFunction())=="musicVoiceTools")startMusicFixture();
        if(publicScreenshots)startVideoFixture();
        screen=std::make_unique<ScreenController>();media=std::make_unique<Controller>(screen.get());
        energy=std::make_unique<VrmClient>();
        weather=std::make_unique<WeatherClient>();radio=std::make_unique<RadioCatalog>();
        headlines=std::make_unique<HeadlinesClient>();hackerNews=std::make_unique<HackerNewsClient>();
        media->newsSettings()->setClients(headlines.get(),hackerNews.get());
        chessGame=std::make_unique<ChessGame>();chessGame->newGame();if(!chessGame->playerWhite())chessGame->switchSides();chessGame->setRating(1200);
        media->setDataSources(weather.get(),radio.get(),energy.get());
        music=std::make_unique<MediaLibrary>("navidrome");video=std::make_unique<MediaLibrary>("jellyfin");media->setVideoLibrary(video.get());media->setMusicLibrary(music.get());
        for(auto library:{music.get(),video.get()})connect(library,&MediaLibrary::connectionSaved,media.get(),&Controller::restartDashboard);
        engine=std::make_unique<QQmlApplicationEngine>();
        engine->addImageProvider("cards",new CardArt);
        engine->addImageProvider("jellyfin",new JellyfinImages(video->imageSettings()));
        connect(engine.get(),&QQmlApplicationEngine::warnings,this,[this](const QList<QQmlError> &errors){for(const auto &error:errors)warnings<<error.toString();});
        engine->rootContext()->setContextProperty("home",media.get());
        engine->rootContext()->setContextProperty("weather",weather.get());
        engine->rootContext()->setContextProperty("headlines",headlines.get());
        engine->rootContext()->setContextProperty("hackerNews",hackerNews.get());
        engine->rootContext()->setContextProperty("chessGame",chessGame.get());
        engine->rootContext()->setContextProperty("radio",radio.get());
        engine->rootContext()->setContextProperty("phoneAudio",media->phone());
        engine->rootContext()->setContextProperty("audioLab",media->audioLab());
        engine->rootContext()->setContextProperty("assistant",media->assistant());
        engine->rootContext()->setContextProperty("musicLibrary",music.get());
        engine->rootContext()->setContextProperty("videoLibrary",video.get());
        engine->rootContext()->setContextProperty("energy",energy.get());
        engine->rootContext()->setContextProperty("screenControl",screen.get());
        engine->load(QUrl("qrc:/qml/Main.qml"));QVERIFY(!engine->rootObjects().isEmpty());
        window=qobject_cast<QQuickWindow *>(engine->rootObjects().first());QVERIFY(window);
        window->setVisibility(QWindow::Windowed);window->resize(800,1280);window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
    }
    void wakeTapDoesNotActivateHiddenControlAndScreenOffWorks() {
        QVERIFY(screen->sleeping());
        click("radioPlayButton");QVERIFY(!screen->sleeping());QCOMPARE(media->state(),QString("stopped"));
        click("screenOffButton");QVERIFY(screen->sleeping());
        click("screenOffButton");QVERIFY(!screen->sleeping());
        click("screenOffButton");QVERIFY(screen->sleeping());
    }
    void callsOwnMicrophoneAndRestoreWake(){
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        QWebSocketServer server("mock calls guard",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        auto calls=media->calls();calls->m_ready=true;calls->m_allowedUris.insert("sip:thinksmart@100.64.0.2:5060");
        calls->receive({{"event",true},{"type","CALL_INCOMING"},{"id","test-call"},{"peeruri","sip:thinksmart@100.64.0.2:5060"}});
        QTRY_VERIFY(object("callAnswer"));QCOMPARE(object("callAnswer")->property("text").toString(),QString("Audio only"));
        QCOMPARE(object("callAnswerVideo")->property("text").toString(),QString("Answer with video"));
        QTRY_VERIFY(!voice->wakeListening());QVERIFY(!media->wakeWordAllowed());QTRY_VERIFY(voice->released());
        voice->start();QVERIFY(!voice->active());QVERIFY(!server.hasPendingConnections());
        QVERIFY(!object("radioPlayButton")->property("enabled").toBool());
        const auto source=media->source();media->play();media->useBluetooth();media->playRadio("test",QUrl("https://example.test/radio"),"Test","");media->next();media->previous();QCOMPARE(media->source(),source);QVERIFY(media->state()!="playing"&&media->state()!="connecting");
        calls->finish("Call ended");QTRY_VERIFY(voice->wakeListening());QVERIFY(voice->enabled());QVERIFY(!voice->active());
    }
    void callsVideoActuallyRendersBackendPixels(){
        screen->wake();auto calls=media->calls();calls->m_runtime=directory.filePath("calls-frame");QDir().mkpath(calls->m_runtime);
        // libre's RGB32 converter writes B,G,R,0. Exercise actual pixels,
        // not just the arrival of a bounded frame/header.
        QByteArray pixels;pixels.reserve(1280*960*4);for(int i=0;i<1280*960;++i){pixels.append(char(0));pixels.append(char(0));pixels.append(char(240));pixels.append(char(0));}
        quint32 header[5]={0x31565354,1280,960,5120,1};QFile frame(calls->framePath());QVERIFY(frame.open(QIODevice::WriteOnly));frame.write(reinterpret_cast<const char*>(header),sizeof(header));frame.write(pixels);frame.close();
        calls->m_ready=true;calls->setState("connected","In call");QVERIFY(media->openApplication("calls"));
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTRY_VERIFY(object("callVideo"));auto view=qobject_cast<QQuickItem*>(object("callVideo"));QVERIFY(view);
            QTRY_VERIFY(view->property("hasFrame").toBool());QVERIFY(view->property("active").toBool());QVERIFY(view->width()>100&&view->height()>100);
            QTRY_VERIFY(!object("systemTopBar")->property("visible").toBool());QVERIFY(!object("mediaBottomBar")->property("visible").toBool());
            QCOMPARE(view->mapToScene(QPointF()),QPointF(0,0));QTRY_COMPARE(view->width(),qreal(size.width()));QTRY_COMPARE(view->height(),qreal(size.height()));
            QVERIFY(object("callVolume")->property("visible").toBool());QVERIFY(object("callHangup")->property("visible").toBool());
            QTest::qWait(100);const QImage image=window->grabWindow();QVERIFY(!image.isNull());
            const QPoint centre=view->mapToScene(QPointF(view->width()/2,view->height()/2)).toPoint();const QColor pixel=image.pixelColor(centre);
            QVERIFY2(pixel.red()>200&&pixel.green()<30&&pixel.blue()<30,qPrintable(pixel.name(QColor::HexArgb)));
            // The 4:3 picture must fit both screen orientations without
            // stretching or filling the letterbox area with cropped pixels.
            QSizeF fitted(1280,960);fitted.scale(QSizeF(view->width(),view->height()),Qt::KeepAspectRatio);
            const qreal side=(view->width()-fitted.width())/2,top=(view->height()-fitted.height())/2;
            if(qMax(side,top)>4){
                const QPointF letterbox=side>top?QPointF(side/2,view->height()/2):QPointF(view->width()/2,top/2);
                const QColor bar=image.pixelColor(view->mapToScene(letterbox).toPoint());
                QVERIFY2(!(bar.red()>200&&bar.green()<30&&bar.blue()<30),qPrintable(bar.name(QColor::HexArgb)));
            }
        }
        calls->finish("Call ended");
    }
    void callsModuleNativePage(){
        screen->wake();QVERIFY(media->modules().value("calls").toBool());QVERIFY(media->openApplication("calls"));
        QTRY_COMPARE(window->property("selectedApp").toString(),QString("calls"));
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(60);auto page=window->findChild<QQuickItem*>("callsAppPage");QVERIFY(page);QVERIFY(page->isVisible());
            auto back=window->findChild<QQuickItem*>("callsBack");QVERIFY(back);QVERIFY(back->isVisible());QVERIFY(back->width()>=48);QVERIFY(back->height()>=48);
            auto picture=window->findChild<QQuickItem*>("callPictureArea");auto controls=window->findChild<QQuickItem*>("callControls");QVERIFY(picture&&controls);
            QCOMPARE(back->parentItem(),picture);QCOMPARE(picture->y(),qreal(0));QVERIFY(picture->height()>140);
            auto contacts=qobject_cast<QQuickItem*>(object("callsContactsPanel"));QVERIFY(contacts);QVERIFY(contacts->width()>=240);QVERIFY(contacts->height()>=140);
            if(size.width()>size.height())QVERIFY(contacts->x()>picture->x()+picture->width());else QVERIFY(contacts->y()>picture->y());
            auto bottom=qobject_cast<QQuickItem*>(object("mediaBottomBar"));QVERIFY(bottom&&bottom->isVisible());
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+(size.width()>size.height()?"/calls-landscape.png":"/calls-portrait.png")));}
            auto video=window->findChild<QObject*>("callVideo");QVERIFY(video);QVERIFY(!video->property("active").toBool());
        }
        QVERIFY(!media->calls()->busy());QVERIFY(!media->assistant()->active());click("callsBack");QTRY_COMPARE(window->property("selectedApp").toString(),QString(""));
    }
    void cardsFullPage(){
        screen->wake();auto client=media->cards();QVERIFY(!client->active());
        click("cardsTile");QTRY_VERIFY(client->active());QVERIFY(object("cardsFullPage"));
        click("cardsChoice_hearts");client->start(42,1);
        QVERIFY(client->act(client->state()["hand"].toList().mid(0,3)));
        QVERIFY(client->state()["autoTurn"].toBool());screen->sleep();
        QTRY_VERIFY(!client->active());QTest::qWait(900);
        QCOMPARE(client->state()["moves"].toInt(),1);screen->wake();
        QTRY_VERIFY(client->state()["moves"].toInt()>1);
        QVERIFY(!object("systemTopBar")->property("visible").toBool());
        click("cardsBack");QTRY_VERIFY(object("systemTopBar")->property("visible").toBool());
        click("homePageButton");QTRY_VERIFY(!client->active());
    }
    void cardsGinRummy(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_gin");
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto shot=[&](QString name){
            QTest::qWait(200);
            if(!capture.isEmpty()){
                QDir().mkpath(capture);
                QVERIFY(window->grabWindow().save(capture+QString("/gin-%1-%2.png").arg(name).arg(window->width())));
            }
        };
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");
            client->start(36,1);shot("offer");
            QVERIFY(!object("ginStock")->property("enabled").toBool());
            click("ginUp");shot("draw");
            click("ginCard_11");QVERIFY(!object("ginDiscard")->property("enabled").toBool());
            click("ginCard_35");QVERIFY(!object("ginKnock")->property("enabled").toBool());
            click("ginDiscard");QVERIFY(client->state()["autoTurn"].toBool());
            click("cardsHelp");const auto paused=client->state();
            QTest::qWait(1050);QCOMPARE(client->state(),paused);
            click("guideResume");
            QTRY_VERIFY_WITH_TIMEOUT(!client->state()["autoTurn"].toBool(),5000);
            QVERIFY(!client->state().contains("rival"));
            click("ginStock");QCOMPARE(client->state()["hand"].toList().size(),11);
            click("cardsBack");const auto empty=client->state();QVERIFY(empty["id"].toString().isEmpty());
            click("cardsChoice_gin");QCOMPARE(client->state()["phase"].toString(),QString("drop"));
            client->start(111,1);QTest::qWait(160);click("ginUp");QTest::qWait(160);
            click("ginCard_46");shot("knock");
            click("ginKnock");shot("result");
            QCOMPARE(client->state()["phase"].toString(),QString("round"));
            click("ginNext");QCOMPARE(client->state()["round"].toInt(),1);
            client->start(7470,1);QTest::qWait(160);click("ginUp");QTest::qWait(160);
            click("ginCard_25");shot("go");
            QCOMPARE(object("ginKnock")->property("text").toString(),QString("Go gin"));
            click("ginKnock");shot("gin");
            QCOMPARE(client->state()["mine"].toMap()["deadwood"].toInt(),0);
            QCOMPARE(client->state()["rival"].toMap()["cards"].toList().size(),10);
            client->start(42,1);QTest::qWait(100);click("ginPass");
            QVERIFY(client->state()["autoTurn"].toBool());
        }
    }
    void cardsCribbageTrainer(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_cribbage");
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto count=[&](int seed){
            client->start(seed,1);
            QVERIFY(client->act(client->state()["hand"].toList().mid(0,2)));
            while(client->state()["phase"]=="peg"){
                const auto legal=client->state()["legal"].toList();
                QVERIFY(client->act({legal.isEmpty() ? QVariant(-1) : legal.first()}));
            }
            QVERIFY(!client->state().contains("breakdown"));
            QTest::qWait(100);
            click("cardsCount");
            QTRY_VERIFY(object("cribTrainer"));
        };
        auto score=[&](){return client->state()["breakdown"].toMap();};
        auto inspect=[&](QString name,const char *button="cardsCount"){
            QTest::qWait(220);
            auto next=qobject_cast<QQuickItem*>(object(button));QVERIFY(next);QVERIFY(next->isVisible());
            QVERIFY(QRectF(QPointF(),window->size()).contains(next->mapRectToScene(next->boundingRect())));
            if(!capture.isEmpty()){
                QDir().mkpath(capture);
                QVERIFY(window->grabWindow().save(capture+QString("/crib-%1-%2.png").arg(name).arg(window->width())));
            }
        };
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");
            client->start(26,1);
            QTest::qWait(240);
            const auto hand=client->state()["hand"].toList();
            const auto tip=client->cribHint()["cards"].toList();
            click("handCard_0");click("handCard_1");click("cribHint");
            inspect("discard","cribHint");
            for(int i=0;i<6;++i){
                auto card=object(("handCard_"+QString::number(i)).toUtf8());QVERIFY(card);
                QCOMPARE(card->property("suggested").toBool(),tip.contains(hand[i]));
                QCOMPARE(card->property("selected").toBool(),i<2);
            }
            QCOMPARE(client->state()["moves"].toInt(),0);
            click("cribHint");
            QVERIFY(object("cardsPass")->property("enabled").toBool());
            click("cardsPass");
            QTRY_COMPARE(client->state()["phase"].toString(),QString("peg"));
            click("cribHint");
            inspect("peg","cribHint");
            QVERIFY(object("cardStatus")->property("text").toString().contains("Try"));
            QCOMPARE(client->state()["moves"].toInt(),1);
            click("cribTrainerToggle");
            QVERIFY(!object("cribHint")->property("visible").toBool());
            click("cribTrainerToggle");
            QVERIFY(!object("cribHint")->property("selected").toBool());
            count(2);
            const auto groups=score()["rows"].toList();
            int group=-1;
            for(int i=0;i<groups.size();++i)
                if(groups[i].toMap()["kind"]=="pair" && groups[i].toMap()["points"].toInt()==6)group=i;
            QVERIFY(group>=0);
            const auto entry=("cribCombination_"+QString::number(group)).toUtf8();
            QTRY_VERIFY(object(entry));
            click(entry);
            inspect("three");
            QVERIFY(object("cribExplanation")->property("text").toString().contains("3 × 2 = 6"));
            count(26);
            inspect("hand");
            QCOMPARE(score()["player"].toInt(),0);
            const auto rows=score()["rows"].toList();
            QCOMPARE(rows.size(),4);
            auto ledger=object("cribCombinations");QVERIFY(ledger);
            QCOMPARE(ledger->property("currentIndex").toInt(),0);
            for(int i=0;i<rows.size();++i){
                click(("cribCombination_"+QString::number(i)).toUtf8());
                QCOMPARE(ledger->property("currentIndex").toInt(),i);
                const auto cards=rows[i].toMap()["cards"].toList();
                for(int j=0;j<5;++j){
                    auto face=object(("cribFace_"+QString::number(j)).toUtf8());QVERIFY(face);
                    QCOMPARE(face->property("selected").toBool(),cards.contains(face->property("card")));
                }
            }
            const auto before=client->state();
            click("cribTrainerToggle");QTRY_VERIFY(!object("cribTrainer"));
            click("cribTrainerToggle");QTRY_VERIFY(object("cribTrainer"));
            QCOMPARE(client->state(),before);
            click("cardsCount");inspect("rival");
            QCOMPARE(score()["player"].toInt(),1);
            QVERIFY(!score()["crib"].toBool());
            click("cardsCount");inspect("crib");
            QVERIFY(score()["crib"].toBool());
            QCOMPARE(score()["player"].toInt(),1);
            click("cardsCount");QTRY_VERIFY(!object("cribTrainer"));
            QCOMPARE(client->state()["phase"].toString(),QString("discard"));
        }
        count(11);inspect("zero");
        QVERIFY(score()["rows"].toList().isEmpty());
        QCOMPARE(score()["total"].toInt(),0);
        window->resize(1280,800);
        count(1109);inspect("many");
        auto ledger=object("cribCombinations");QVERIFY(ledger);
        QVERIFY(ledger->property("contentHeight").toReal()>ledger->property("height").toReal());
        QVERIFY(QMetaObject::invokeMethod(ledger,"positionViewAtEnd"));
        QTest::qWait(80);click("cribCombination_8");
        QCOMPARE(ledger->property("currentIndex").toInt(),8);
        const auto saved=client->state();
        click("cardsBack");click("cardsChoice_cribbage");
        QTRY_VERIFY(object("cribTrainer"));
        QCOMPARE(client->state(),saved);
    }
    void cardsHeartsResults(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_hearts");
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto checkResult=[&](QString title,QString button,QString shot){
            for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
                window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");
                QTest::qWait(240);
                auto heading=qobject_cast<QQuickItem*>(object("heartsResultTitle"));QVERIFY(heading);
                auto action=qobject_cast<QQuickItem*>(object("heartsContinue"));QVERIFY(action);
                QCOMPARE(heading->property("text").toString(),title);
                QCOMPARE(action->property("text").toString(),button);
                QVERIFY(heading->property("font").value<QFont>().pixelSize()>=48);
                QVERIFY(action->width()>=260 && action->height()>=80);
                QVERIFY(QRectF(QPointF(),size).contains(action->mapRectToScene(action->boundingRect())));
                QVERIFY(heading->mapToScene(QPointF(0,heading->height())).y()<action->mapToScene(QPointF()).y());
                if(!capture.isEmpty()){
                    QDir().mkpath(capture);
                    QVERIFY(window->grabWindow().save(capture+QString("/hearts-%1-%2.png").arg(shot).arg(size.width())));
                }
            }
        };
        // This pass and sequence win every point against Standard opponents.
        client->start(153,1);
        QVERIFY(client->act({41,42,5}));
        for(int card:{0,13,12,25,11,26,36,35,32,31,23,9,47}){
            while(client->state()["autoTurn"].toBool())QVERIFY(client->act({-1}));
            QVERIFY(client->act({card}));
        }
        while(client->state()["autoTurn"].toBool())QVERIFY(client->act({-1}));
        QCOMPARE(client->state()["taken"].toList().first().toInt(),26);
        QTest::qWait(1500);
        checkResult("You shot the moon!","Next hand","moon");
        click("heartsContinue");
        QTRY_COMPARE(client->state()["round"].toInt(),1);
        QVERIFY(!object("heartsResultTitle"));

        client->start(70,1);
        for(int i=0;i<1500 && !client->state()["finished"].toBool();++i){
            const auto state=client->state();
            if(state["phase"]=="pass")QVERIFY(client->act(state["hand"].toList().mid(0,3)));
            else if(state["phase"]=="round")QVERIFY(client->act({-2}));
            else if(state["autoTurn"].toBool())QVERIFY(client->act({-1}));
            else QVERIFY(client->act({state["legal"].toList().first()}));
        }
        QVERIFY(client->state()["won"].toBool());
        QVERIFY(!client->state()["taken"].toList().contains(26));
        checkResult("You won!","New game","win");
        click("heartsContinue");
        QTRY_COMPARE(client->state()["phase"].toString(),QString("pass"));
        QCOMPARE(client->state()["round"].toInt(),0);
        QVERIFY(!object("heartsResultTitle"));
    }
    void cardsBlackjackTrainer(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_blackjack");
        auto stats=[&](){return client->state()["training"].toMap();};
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto guide=object("blackjackAdvice");QVERIFY(guide);
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");
            auto shot=[&](QString name){
                QTest::qWait(230);
                if(!capture.isEmpty())QVERIFY(window->grabWindow().save(capture+QString("/trainer-%1-%2.png").arg(name).arg(size.width())));
            };
            int baseline=stats()["attempts"].toInt();
            client->start(1,1);QTest::qWait(300);
            auto hint=qobject_cast<QQuickItem*>(object("blackjackCoach"));QVERIFY(hint);
            const auto hintRect=hint->mapRectToScene(hint->boundingRect());
            qreal right=0;
            for(auto name:{"blackjack_0","blackjack_1","blackjack_2"}){
                auto button=qobject_cast<QQuickItem*>(object(name));QVERIFY(button);
                const auto rect=button->mapRectToScene(button->boundingRect());
                QVERIFY(QRectF(QPointF(),size).contains(rect));
                QVERIFY(rect.width()>=size.width()*.28 && rect.height()>=96);
                QVERIFY(rect.left()>=right && rect.top()>hintRect.bottom());
                right=rect.right();
            }
            click("blackjack_1");
            QTRY_COMPARE(stats()["attempts"].toInt(),baseline+1);
            QVERIFY(!object("blackjack_2")->property("enabled").toBool());
            QVERIFY(!guide->property("visible").toBool());
            QCOMPARE(stats()["streak"].toInt(),1);
            shot("correct");
            click("blackjack_0");
            QTRY_VERIFY(guide->property("visible").toBool());
            QCOMPARE(guide->property("mode").toString(),QString("correction"));
            QCOMPARE(stats()["attempts"].toInt(),baseline+2);
            QCOMPARE(stats()["streak"].toInt(),0);
            shot("correction");click("coachBack");shot("score");
            const auto before=client->state();
            click("trainerRetry");
            QTRY_VERIFY(guide->property("ready").toBool());
            QCOMPARE(guide->property("mode").toString(),QString("retry"));
            QVERIFY(!guide->property("revealed").toBool());
            shot("retry");
            click("retryChoice_1");QVERIFY(guide->property("revealed").toBool());
            shot("answer");click("coachBack");
            QCOMPARE(client->state(),before);
        }
    }
    void cardsBlackjackAutoDeal(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_blackjack");
        client->start(1,1);
        auto toggle=object("blackjackAutoDeal");QVERIFY(toggle);
        auto deal=object("blackjackDeal");QVERIFY(deal);
        auto coach=object("blackjackAdvice");QVERIFY(coach);
        QVERIFY(!toggle->property("selected").toBool());
        click("blackjackAutoDeal");
        QVERIFY(toggle->property("selected").toBool());
        click("blackjack_0");
        QTRY_VERIFY(client->state()["finished"].toBool());
        QTRY_VERIFY(coach->property("visible").toBool());
        const auto result=client->state();
        auto label=[&](){return deal->property("text").toString();};
        QCOMPARE(label(),QString("Deal again"));
        click("coachBack");
        QTRY_COMPARE(label(),QString("Deal again (2)"));
        click("blackjackCoach");
        QTRY_VERIFY(coach->property("visible").toBool());
        QCOMPARE(label(),QString("Deal again"));
        QTest::qWait(3100);
        QCOMPARE(client->state(),result);
        click("coachBack");
        QTRY_COMPARE(label(),QString("Deal again (3)"));
        click("cardsHelp");
        QTRY_COMPARE(label(),QString("Deal again"));
        click("guideResume");
        QTRY_COMPARE(label(),QString("Deal again (3)"));
        screen->sleep();QTRY_VERIFY(!client->active());
        QCOMPARE(label(),QString("Deal again"));
        screen->wake();QTRY_VERIFY(client->active());
        QTRY_COMPARE(label(),QString("Deal again (3)"));
        QTRY_COMPARE(client->state()["moves"].toInt(),0);
        QCOMPARE(client->state()["training"],result["training"]);

        // A natural ends on the deal, without a move to start the countdown.
        Cards::Game sample;
        for(int n=1;n<500;++n){
            QVERIFY(sample.start("blackjack",n,1));
            if(sample.finished()){client->start(n,1);break;}
        }
        QVERIFY(client->state()["finished"].toBool());
        QTRY_COMPARE(label(),QString("Deal again (2)"));
        click("blackjackAutoDeal");
        QCOMPARE(label(),QString("Deal again"));
        QSignalSpy changes(client,&CardsClient::changed);
        click("blackjackDeal");
        QCOMPARE(changes.size(),1);
        QVERIFY(!toggle->property("selected").toBool());
    }
    void cardsBlackjackCoach(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_blackjack");
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");
            // A two-decision hand exercises the before/after view without revealing the next draw.
            Cards::Game sample;
            int seed=1;
            while(seed<500){
                QVERIFY(sample.start("blackjack",seed,1));
                if(!sample.finished() && sample.play({1}) && !sample.finished())break;
                ++seed;
            }
            QVERIFY(seed<500);
            client->start(seed,1);QTest::qWait(300);
            auto show=[&](QString name,int actions){
                click("blackjackCoach");
                auto popup=object("blackjackAdvice");QVERIFY(popup);
                QTRY_VERIFY(popup->property("ready").toBool());
                QTRY_COMPARE(popup->property("actionCount").toInt(),actions);
                QTest::qWait(70);
                auto close=qobject_cast<QQuickItem*>(object("coachBack"));QVERIFY(close);
                QVERIFY(QRectF(QPointF(),size).contains(close->mapRectToScene(close->boundingRect())));
                if(!capture.isEmpty())QVERIFY(window->grabWindow().save(capture+QString("/coach-%1-%2.png").arg(name).arg(size.width())));
            };
            const auto initial=client->state();
            show("hint",3);click("coachBack");QCOMPARE(client->state()["hand"],initial["hand"]);
            QVERIFY(client->state()["training"].toMap()["assisted"].toBool());
            click("blackjack_1");QTRY_COMPARE(client->state()["moves"].toInt(),1);QVERIFY(!client->state()["finished"].toBool());
            show("hit",2);click("coachBack");click("blackjack_0");
            QTRY_VERIFY(client->state()["finished"].toBool());
            if(object("blackjackAdvice")->property("visible").toBool())click("coachBack");
            const auto result=client->state();
            show("review",3);
            auto popup=object("blackjackAdvice");
            click("coachNext");QTRY_VERIFY(popup->property("ready").toBool());
            QCOMPARE(popup->property("actionCount").toInt(),2);
            click("coachPrev");QTRY_VERIFY(popup->property("ready").toBool());
            QCOMPARE(popup->property("actionCount").toInt(),3);
            click("coachBack");QCOMPARE(client->state(),result);
            for(int n=1;n<500;++n){
                QVERIFY(sample.start("blackjack",n,1));
                if(sample.finished()){client->start(n,1);break;}
            }
            QVERIFY(client->state()["finished"].toBool());
            QVERIFY(!object("blackjackCoach")->property("visible").toBool());
        }
    }
    void cardsTutorials(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto item=[&](const char *name){return qobject_cast<QQuickItem*>(object(name));};
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");QTest::qWait(100);
            for(const auto &id:Cards::ids){
                click(("cardsChoice_"+id).toUtf8());
                client->start(id=="blackjack"?9:42,id=="spider"?4:1);
                QTest::qWait(120);
                if(id=="hearts"){
                    QVERIFY(client->act(client->state()["hand"].toList().mid(0,3)));
                    QVERIFY(client->state()["autoTurn"].toBool());
                }
                if(id=="freecell")click("playingCard_0_6");
                const auto before=client->state();
                click("cardsHelp");
                auto guide=object("cardsRules");QVERIFY(guide);
                QTRY_VERIFY(guide->property("visible").toBool());
                QTRY_VERIFY(item("guidePractice"));
                QCOMPARE(guide->property("width").toInt(),size.width());
                QCOMPARE(guide->property("height").toInt(),size.height());
                const int steps=guide->property("stepCount").toInt();
                QVERIFY(steps>=4);
                if(id=="hearts")QTest::qWait(950);
                for(int i=0;i<steps;++i){
                    QTest::qWait(60);
                    QCOMPARE(guide->property("step").toInt(),i);
                    QCOMPARE(guide->property("answer").toInt(),-1);
                    const auto context=QString("%1 %2 chapter %3").arg(id).arg(size.width()).arg(i+1).toUtf8();
                    auto body=item("guideBody");QVERIFY(body);
                    QVERIFY2(body->property("contentHeight").toReal()<=body->height()+1,context);
                    for(auto name:{"guideHeading","guideNext","guideResume","guideAnswer_0","guideAnswer_1","guidePractice"}){
                        auto control=item(name);QVERIFY2(control && control->isVisible(),name);
                        auto rect=control->mapRectToScene(control->boundingRect());
                        QVERIFY2(QRectF(QPointF(),size).contains(rect),context);
                        if(control->inherits("QQuickAbstractButton"))QVERIFY2(control->height()>=48,context);
                    }
                    auto shot=[&](QString suffix){
                        if(capture.isEmpty())return;
                        QDir().mkpath(capture);
                        QVERIFY(window->grabWindow().save(capture+QString("/guide-%1-%2-%3%4.png").arg(id).arg(size.width()).arg(i).arg(suffix)));
                    };
                    if(i==0)shot("");
                    click("guideAnswer_0");QCOMPARE(guide->property("answer").toInt(),0);
                    auto feedback=item("guideFeedback");QVERIFY(feedback);
                    auto first=feedback->property("text").toString();QVERIFY(!first.isEmpty());
                    click("guideAnswer_1");QCOMPARE(guide->property("answer").toInt(),1);
                    QTest::qWait(40);
                    QVERIFY(first!=feedback->property("text").toString());
                    QVERIFY2(feedback->property("contentHeight").toReal()<=feedback->height()+1,context);
                    shot("-answer");
                    QCOMPARE(client->state(),before);
                    if(i+1<steps)click("guideNext");
                }
                click("guidePrev");QCOMPARE(guide->property("step").toInt(),steps-2);
                click("guideChapter_0");QCOMPARE(guide->property("step").toInt(),0);
                click(("guideChapter_"+QString::number(steps-1)).toUtf8());
                click("guideNext");QTRY_VERIFY(!guide->property("visible").toBool());
                QCOMPARE(client->state(),before);
                if(id=="freecell"){
                    QVERIFY(item("playingCard_0_6")->property("selected").toBool());
                    click("cardsHelp");QTRY_COMPARE(guide->property("step").toInt(),0);
                    click("guideResume");QTRY_VERIFY(!guide->property("visible").toBool());
                }
                click("cardsBack");QTRY_VERIFY(client->state()["id"].toString().isEmpty());
            }
        }
    }
    void cardsFoundationRefresh(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_freecell");
        client->start(29,1);QTest::qWait(460);
        // The ace and two of clubs are exposed. Covering the ace used to replay the deal.
        click("playingCard_6_5");click("playingCard_6_5");
        QCOMPARE(client->state()["progress"].toInt(),1);
        QPointer<QQuickItem> still=qobject_cast<QQuickItem*>(object("playingCard_0_6"));
        QVERIFY(still);
        auto region=still->mapRectToScene(still->boundingRect()).toAlignedRect();
        auto before=window->grabWindow().copy(region);
        click("playingCard_7_5");click("playingCard_7_5");
        QCOMPARE(client->state()["progress"].toInt(),2);
        for(int frame=0;frame<4;++frame){
            QTest::qWait(32);
            QCOMPARE(window->grabWindow().copy(region),before);
            QVERIFY(still && still==object("playingCard_0_6"));
            QCOMPARE(still->opacity(),1.);
        }
        click("cardsUndo");QCOMPARE(client->state()["progress"].toInt(),1);
        QVERIFY(still && still==object("playingCard_0_6"));
    }
    void cardsTouchPrecision(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());click("cardsChoice_freecell");
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);client->start(42,1);QTest::qWait(460);
            auto board=qobject_cast<QQuickItem*>(object("solitaireBoard"));
            auto six=qobject_cast<QQuickItem*>(object("playingCard_0_6"));
            auto seven=qobject_cast<QQuickItem*>(object("playingCard_3_6"));
            QVERIFY(board && six && seven);
            QVERIFY(client->targets(0,6).contains(3));
            QVERIFY(client->targets(0,5).isEmpty());
            const auto w=six->width(),pitch=(seven->x()-six->x())/3;
            auto point=[&](qreal x,qreal y){return board->mapToScene(QPointF(x,y)).toPoint();};
            const auto start=point(six->x()+w/2,six->y()+45);
            const auto end=point(seven->x()+w/2,seven->y()+45);
            const auto gap=point(six->x()+(w+pitch)/2,50);
            const auto cell=point(six->x()+w/2,six->height()+7);
            const auto edge=point(seven->x()+w+(pitch-w)*.7,seven->y()+32);
            const auto grab=point(six->x()+w-4,six->y()+45);
            const auto drop=point(seven->x()+w*1.3,seven->y()+45);
            const auto seam=point(six->x()+w/2,six->y()-7);
            const auto touch=QTest::createTouchDevice();
            auto gesture=[&](QPoint from,QPoint to){
                QTest::touchEvent(window,touch).press(0,from,window);
                QTest::touchEvent(window,touch).move(0,to,window);QTest::qWait(30);
                QTest::touchEvent(window,touch).release(0,to,window);
                QCoreApplication::processEvents();
            };
            auto tap=[&](QPoint p){QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,p);};
            auto count=[&](){return client->state()["moves"].toInt();};
            auto sizeOf=[&](int p){return client->state()["piles"].toList().at(p).toList().size();};

            gesture(start,start+QPoint(13,4));
            gesture(end,end-QPoint(13,4));
            QCOMPARE(count(),1);QCOMPARE(sizeOf(3),8);client->undo();
            tap(seam);tap(edge);
            QCOMPARE(count(),1);QCOMPARE(sizeOf(3),8);client->undo();

            // Leave the selection intact between two equally close cells and on a missed drag.
            tap(start);tap(gap);QCOMPARE(count(),0);
            tap(cell);QCOMPARE(sizeOf(8),1);client->undo();
            gesture(start,end+QPoint(qRound(pitch*2),0));QCOMPARE(count(),0);
            tap(end);QCOMPARE(sizeOf(3),8);client->undo();

            // The finger is outside the target but the centre of the dragged card is over it.
            QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,grab);
            QTest::mouseMove(window,drop,25);
            auto outline=qobject_cast<QQuickItem*>(object("cardTarget_3"));
            QVERIFY(outline);QTRY_VERIFY(outline->property("preview").toBool());
            QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,drop);
            QCOMPARE(count(),1);QCOMPARE(sizeOf(3),8);
        }
    }
    void cardsTouchAndLayout(){
        screen->wake();click("cardsTile");
        auto client=media->cards();QTRY_VERIFY(client->active());
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);media->setTheme(size.width()==1280?"spring":"dusk");QTest::qWait(100);
            auto shot=[&](QString name){
                if(capture.isEmpty())return;
                QDir().mkpath(capture);
                QVERIFY(window->grabWindow().save(capture+QString("/cards-%1-%2.png").arg(name).arg(size.width())));
            };
            shot("picker");
            for(const auto &id:Cards::ids){
                click(("cardsChoice_"+id).toUtf8());QTRY_COMPARE(client->state()["id"].toString(),id);
                client->start(id=="blackjack"?9:42,1);QTest::qWait(440);shot(id);
                auto page=qobject_cast<QQuickItem*>(object("cardsAppPage"));QVERIFY(page);
                QCOMPARE(page->size(),QSizeF(window->size()));
                QVERIFY(!object("systemTopBar")->property("visible").toBool());
                if(id=="cribbage"){
                    QVERIFY(object("pegScore_0"));QCOMPARE(object("pegScore_0")->property("text").toString(),QString("You   0"));
                }
                if(id=="freecell"){
                    click("cardsAwake");QTRY_VERIFY(screen->idleInhibited());
                    click("playingCard_0_6");
                    auto board=qobject_cast<QQuickItem*>(object("solitaireBoard"));QVERIFY(board);
                    auto first=qobject_cast<QQuickItem*>(object("playingCard_0_6"));QVERIFY(first);
                    auto cell=board->mapToScene(QPointF(first->x()+first->width()/2,45)).toPoint();
                    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell);
                    QTRY_COMPARE(client->state()["moves"].toInt(),1);
                    click("cardsUndo");QCOMPARE(client->state()["moves"].toInt(),0);
                    click("cardsHint");click("cardsAwake");QTRY_VERIFY(!screen->idleInhibited());
                    click("cardsNew");QTest::qWait(100);shot("deal");click("cardsDeal");
                    QTRY_COMPARE(client->state()["moves"].toInt(),0);
                    client->start(42,1);QTest::qWait(80);
                    QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,first->mapToScene(QPointF(20,40)).toPoint());
                    QTest::mouseMove(window,cell,30);
                    QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,cell);
                    QTRY_COMPARE(client->state()["moves"].toInt(),1);
                }
                if(id=="hearts" || id=="cribbage"){
                    for(int i=0;i<(id=="hearts"?3:2);++i){
                        auto card=qobject_cast<QQuickItem*>(object(("handCard_"+QString::number(i)).toUtf8()));
                        QVERIFY(card);
                        const auto touch=card->mapToScene(QPointF(4,42)).toPoint();
                        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,touch);
                        QTest::mouseMove(window,touch-QPoint(14,0),20);
                        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,touch-QPoint(14,0));
                        QVERIFY(card->property("selected").toBool());
                    }
                    click("cardsPass");QTRY_COMPARE(client->state()["moves"].toInt(),1);
                    QTRY_VERIFY_WITH_TIMEOUT(!client->state()["autoTurn"].toBool(),6000);
                    QTest::qWait(240);shot(id+"-play");
                    const auto hand=client->state()["hand"].toList(),legal=client->state()["legal"].toList();
                    QVERIFY(!legal.isEmpty());int index=hand.indexOf(legal.first());QVERIFY(index>=0);
                    auto card=qobject_cast<QQuickItem*>(object(("handCard_"+QString::number(index)).toUtf8()));
                    QVERIFY(card);auto previous=client->state()["moves"].toInt();
                    QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,card->mapToScene(QPointF(20,50)).toPoint());
                    QTRY_COMPARE(client->state()["moves"].toInt(),previous+1);
                }
                if(id=="blackjack"&&!client->state()["finished"].toBool()){
                    click("blackjack_0");QTRY_VERIFY(client->state()["finished"].toBool());
                    if(object("blackjackAdvice")->property("visible").toBool())click("coachBack");
                }
                click("cardsBack");QTRY_VERIFY(client->state()["id"].toString().isEmpty());QTest::qWait(70);
                QVERIFY(object("systemTopBar")->property("visible").toBool());
            }
        }
        click("cardsBack");QTRY_VERIFY(!client->active());
    }
    void puzzlesTouchAndLayout(){
        screen->wake();media->openApplication("puzzles");QTRY_COMPARE(window->property("selectedApp").toString(),QString("puzzles"));
        auto client=media->puzzles();QVERIFY(client->choosing());QVERIFY(!client->ready());
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(100);click("puzzleChoice_keen");
            QTRY_VERIFY_WITH_TIMEOUT(client->ready()&&!client->busy(),10000);QCOMPARE(client->order(),6);
            auto board=qobject_cast<QQuickItem *>(object("puzzleBoard"));auto controls=qobject_cast<QQuickItem *>(object("puzzleControls"));QVERIFY(board);QVERIFY(controls);
            QCOMPARE(qRound(board->width()),qRound(board->height()));QVERIFY(board->width()>500);
            auto boardPos=board->mapToScene(QPointF());auto panelPos=controls->mapToScene(QPointF());
            if(size.width()>size.height()){QVERIFY(panelPos.x()>=boardPos.x()+board->width());QVERIFY(board->height()>window->height()*.7);QVERIFY(controls->width()>=390);}
            else QVERIFY(panelPos.y()>=boardPos.y()+board->height());
            for(const auto *name:{"puzzlesHelp","puzzleKeepAwake","puzzleNumber_4","puzzleErase","puzzlePencil","puzzleUndo","puzzleRedo","puzzleNew"}){
                auto item=qobject_cast<QQuickItem *>(object(name));QVERIFY(item);const auto pos=item->mapToScene(QPointF());QVERIFY(pos.x()>=0);QVERIFY(pos.y()>=0);QVERIFY(pos.x()+item->width()<=window->width());QVERIFY(pos.y()+item->height()<=window->height());QVERIFY(item->height()>=60);
            }
            if(!client->keepAwake())click("puzzleKeepAwake");QVERIFY(client->keepAwake());QVERIFY(screen->idleInhibited());
            click("puzzleNumber_4");client->setPencil(false);click("puzzlePencil");
            const auto cell=board->mapToScene(QPointF(board->width()/12,board->height()/12)).toPoint();
            QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell);QTRY_VERIFY(client->canUndo());click("puzzleUndo");QVERIFY(client->canRedo());click("puzzleRedo");
            click("puzzleNew");QTest::qWait(60);click("puzzleConfirmNew");QTRY_VERIFY_WITH_TIMEOUT(!client->busy(),10000);QCOMPARE(client->order(),6);
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
            auto shot=[&](const QString &name){if(capture.isEmpty())return;QDir().mkpath(capture);QTest::qWait(100);QVERIFY(window->grabWindow().save(capture+QString("/%1-%2.png").arg(name).arg(size.width())));};shot("keen");
            click("puzzleChooseBack");QVERIFY(client->choosing());QVERIFY(!screen->idleInhibited());QCOMPARE(client->games()[0].toMap().value("id").toString(),QString("keen"));
            click("puzzleChoice_solo");QTRY_VERIFY_WITH_TIMEOUT(client->ready()&&!client->busy(),10000);shot("sudoku");click("puzzleChooseBack");
            click("puzzleChoice_2048");QVERIFY(client->tiles()->ready());click("puzzleNew");QTest::qWait(60);click("puzzleConfirmNew");
            auto tileBoard=qobject_cast<QQuickItem *>(object("board2048"));QVERIFY(tileBoard);
            const auto start=tileBoard->mapToScene(QPointF(tileBoard->width()*.7,tileBoard->height()*.5)).toPoint();
            const auto end=tileBoard->mapToScene(QPointF(tileBoard->width()*.2,tileBoard->height()*.5)).toPoint();
            const auto touch=QTest::createTouchDevice();
            QTest::touchEvent(window,touch).press(0,start,window);
            QTest::touchEvent(window,touch).move(0,end,window);QTest::qWait(30);
            QTest::touchEvent(window,touch).release(0,end,window);QCoreApplication::processEvents();
            if(!client->tiles()->canUndo()){QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,end);QTest::mouseMove(window,start,40);QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,start);}
            QTRY_VERIFY(client->tiles()->canUndo());click("puzzleUndo");QVERIFY(client->tiles()->canRedo());click("puzzleRedo");shot("2048");
            if(!client->keepAwake())click("puzzleKeepAwake");QVERIFY(screen->idleInhibited());click("puzzleChooseBack");QVERIFY(!screen->idleInhibited());
            QCOMPARE(client->games()[0].toMap().value("id").toString(),QString("2048"));shot("puzzle-picker");
        }
        click("puzzlesBack");QTRY_COMPARE(window->property("selectedApp").toString(),QString());QVERIFY(!client->active());QVERIFY(!screen->idleInhibited());
    }
    void puzzlesScreenAwakePreferenceRestoresWithoutBlockingManualSleep(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("wordfall");QTRY_VERIFY(client->ready());
        click("fallKeepAwake");QVERIFY(client->keepAwake());QTRY_VERIFY(screen->idleInhibited());
        click("fallBack");QVERIFY(client->choosing());QTRY_VERIFY(!screen->idleInhibited());
        client->selectGame("wordfall");QVERIFY(client->keepAwake());QTRY_VERIFY(screen->idleInhibited());QVERIFY(object("fallKeepAwake")->property("selected").toBool());
        screen->sleep();QTRY_VERIFY(!client->active());QTRY_VERIFY(!screen->idleInhibited());
        screen->wake();QTRY_VERIFY(client->active());QTRY_VERIFY(client->keepAwake());QTRY_VERIFY(screen->idleInhibited());
        click("fallKeepAwake");QVERIFY(!client->keepAwake());QTRY_VERIFY(!screen->idleInhibited());
        click("fallBack");client->selectGame("wordfall");QVERIFY(!client->keepAwake());QVERIFY(!object("fallKeepAwake")->property("selected").toBool());
    }
    void puzzlesWordGuessTouchAndLayout(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();QVERIFY(!client->words()->ready());QTest::qWait(100);QVERIFY(QMetaObject::invokeMethod(object("puzzleSelectionList"),"positionViewAtIndex",Q_ARG(int,4),Q_ARG(int,1)));QTest::qWait(80);click("puzzleChoice_wordguess");auto game=client->words();QVERIFY(game->ready());QVERIFY(game->canHint());
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(100);click("wordNew");QTest::qWait(60);click("puzzleConfirmNew");QCOMPARE(game->guessCount(),0);
            for(const auto *name:{"wordKey_Q","wordKey_P","wordKey_Z","wordEnter","wordDelete","wordNew","wordHint"}){auto item=qobject_cast<QQuickItem *>(object(name));QVERIFY(item);QVERIFY(item->isVisible());const auto rect=item->mapRectToScene(QRectF(0,0,item->width(),item->height()));QVERIFY(QRectF(0,0,window->width(),window->height()).contains(rect));QVERIFY(item->width()>=44);QVERIFY(item->height()>=54);}
            click("wordHint");QVERIFY(game->message().startsWith("Hint:"));QCOMPARE(game->guessCount(),0);
            click("wordKey_R");click("wordKey_A");click("wordKey_I");click("wordKey_S");click("wordKey_E");QCOMPARE(game->draft(),QString("raise"));click("wordEnter");QCOMPARE(game->guessCount(),1);QVERIFY(game->draft().isEmpty());
            auto board=qobject_cast<QQuickItem *>(object("wordGuessBoard"));auto keys=qobject_cast<QQuickItem *>(object("wordGuessKeyboard"));QVERIFY(board&&keys);QVERIFY(board->height()>500);
            if(size.width()>size.height())QVERIFY(keys->mapToScene(QPointF()).x()>board->mapToScene(QPointF()).x()+board->width());else QVERIFY(keys->mapToScene(QPointF()).y()>board->mapToScene(QPointF()).y()+board->height());
            if(!client->keepAwake())click("puzzleKeepAwake");QVERIFY(screen->idleInhibited());QCOMPARE(game->guessCount(),1);
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QTest::qWait(100);QVERIFY(window->grabWindow().save(capture+QString("/wordguess-%1.png").arg(size.width())));}
            click("puzzleChooseBack");QVERIFY(!screen->idleInhibited());QCOMPARE(client->games()[0].toMap().value("id").toString(),QString("wordguess"));QVERIFY(QMetaObject::invokeMethod(object("puzzleSelectionList"),"positionViewAtBeginning"));QTest::qWait(80);click("puzzleChoice_wordguess");
        }
        click("puzzleChooseBack");click("puzzlesBack");QVERIFY(!client->active());game->typeLetter("Z");QVERIFY(game->draft().isEmpty());
    }
    void puzzlesNewWordGamesTouchAndLayout(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();
        auto saved=[&](const QString &id){QFile f(WordGameData::savePath(id));if(!f.open(QIODevice::ReadOnly))return QJsonObject();return QJsonDocument::fromJson(f.readAll()).object();};
        auto packPuzzle=[&](const QString &id){QString error;for(auto v:WordGameData::pack(id,error))if(v.toObject().value("id")==saved(id).value("pack"))return v.toObject();return QJsonObject();};
        for(const auto &id:{QString("letterlinks"),QString("codeword"),QString("synonyms")}){
            for(const auto &theme:{"spring","dusk"})for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
                media->setTheme(theme);
                client->selectGame(id);QTRY_VERIFY(client->ready());window->resize(size);QTest::qWait(100);
                auto visibleRect=[&](const char *name){auto item=qobject_cast<QQuickItem *>(object(name));if(!item||!item->isVisible())return false;return QRectF(0,0,window->width(),window->height()).contains(item->mapRectToScene(QRectF(0,0,item->width(),item->height())));};
                QVERIFY(visibleRect("newWordBack"));QVERIFY(visibleRect("newWordKeepAwake"));
                if(id!="synonyms"){
                    click("newWordNew");QTest::qWait(60);click("newWordConfirm");QTest::qWait(80);
                    QVERIFY(visibleRect("newWordHint"));const auto p=packPuzzle(id);QVERIFY(!p.isEmpty());
                    if(id=="letterlinks"){
                        QVERIFY(visibleRect("linksEnter"));QVERIFY(visibleRect("linksClear"));QVERIFY(!object("linksShuffle"));
                        QCOMPARE(object("linksDraft")->property("text").toString(),QString());
                        QVERIFY(!object("linksClear")->property("enabled").toBool());
                        auto board=qobject_cast<QQuickItem *>(object("newWordBoardFrame"));
                        auto controls=qobject_cast<QQuickItem *>(object("newWordControls"));QVERIFY(board&&controls);
                        const auto boardRect=board->mapRectToScene(QRectF(0,0,board->width(),board->height()));
                        const auto controlsRect=controls->mapRectToScene(QRectF(0,0,controls->width(),controls->height()));
                        QVERIFY(visibleRect("newWordBoardFrame"));QVERIFY(!boardRect.intersects(controlsRect));
                        if(size.width()>size.height()){QVERIFY(controls->width()<=440);QVERIFY(board->width()>board->height());}
                        const auto letters=client->links()->letters();
                        for(QChar c:letters.left(3)){const auto name=("linkLetter_"+QString(c)).toUtf8();click(name.constData());}
                        QCOMPARE(client->links()->draft(),letters.left(3));click("linksClear");
                        QVERIFY(client->links()->draft().isEmpty());QVERIFY(saved(id).value("draft").toString().isEmpty());
                        QCOMPARE(object("linksDraft")->property("text").toString(),QString());
                        const auto word=p.value("words").toArray()[0].toObject().value("word").toString();
                        for(QChar c:word){const auto name=("linkLetter_"+QString(c).toUpper()).toUtf8();QVERIFY(visibleRect(name.constData()));click(name.constData());}
                        QCOMPARE(client->links()->draft(),word.toUpper());click("linksEnter");QVERIFY(saved(id).value("found").toArray().contains(word));
                    }else{
                        auto game=client->codeword();const auto cells=game->cells();int cell=-1;
                        for(int i=0;i<cells.size();++i)if(cells[i].toMap().value("open").toBool()&&!cells[i].toMap().value("given").toBool()){cell=i;break;}
                        QVERIFY(cell>=0);const auto name=("crosswordCell_"+QString::number(cell)).toUtf8();QVERIFY(visibleRect(name.constData()));click(name.constData());
                        const auto letter=p.value("grid").toString().mid(cell,1).toUpper();const auto key=("codeKey_"+letter).toUtf8();QVERIFY(visibleRect(key.constData()));click(key.constData());
                        QCOMPARE(game->cells()[cell].toMap().value("letter").toString(),letter);QVERIFY(visibleRect("codeEnter"));click("codeEnter");click("codewordUndo");QVERIFY(game->cells()[cell].toMap().value("letter").toString().isEmpty());
                        click("newWordHint");
                    }
                }else{
                    auto quiz=client->synonyms();for(int i=0;i<4;++i){auto name=("synonymOption_"+QString::number(i)).toUtf8();QVERIFY(visibleRect(name.constData()));}
                    QVERIFY(visibleRect("synonymNext"));click("synonymOption_0");QVERIFY(quiz->answered());QVERIFY(!quiz->explanation().isEmpty());
                    auto explanation=qobject_cast<QQuickItem *>(object("synonymExplanation"));auto prompt=qobject_cast<QQuickItem *>(object("synonymWord"));QVERIFY(explanation&&prompt);QVERIFY(explanation->isVisible());QVERIFY(explanation->property("font").value<QFont>().pixelSize()>=22);QTRY_VERIFY(explanation->mapToScene(QPointF()).y()>prompt->mapToScene(QPointF()).y());
                    if(size.width()>size.height())QVERIFY(explanation->mapToScene(QPointF()).x()<qobject_cast<QQuickItem *>(object("newWordControls"))->mapToScene(QPointF()).x());
                }
                if(!client->keepAwake())click("newWordKeepAwake");QVERIFY(screen->idleInhibited());
                const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QTest::qWait(100);QVERIFY(window->grabWindow().save(capture+QString("/%1-%2-%3.png").arg(id).arg(theme).arg(size.width())));}
                if(id=="synonyms"){click("synonymNext");QVERIFY(!client->synonyms()->answered());}
                click("newWordBack");QVERIFY(client->choosing());QVERIFY(!screen->idleInhibited());QCOMPARE(client->games()[0].toMap().value("id").toString(),id);
            }
        }
        click("puzzlesBack");QVERIFY(!client->active());
    }
    void puzzlesWordFallTouchAndLayout(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("wordfall");QTRY_VERIFY(client->ready());auto game=client->fall();
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(100);if(game->endless())click("fallClearMode");
            auto rect=[&](const char *name){auto item=qobject_cast<QQuickItem *>(object(name));return item?item->mapRectToScene(QRectF(0,0,item->width(),item->height())):QRectF();};
            for(const auto *name:{"fallBack","fallKeepAwake","fallClearMode","fallEndlessMode","fallTitanMode","fallNew","fallRetry","fallUndo","fallHelp","fallShuffle","fallEnter"}){QVERIFY(QRectF(0,0,window->width(),window->height()).contains(rect(name)));}
            auto equalButtons=[&](const QStringList &names){for(const auto &name:names){QTRY_VERIFY(qAbs(rect(name.toUtf8().constData()).width()-rect(names[0].toUtf8().constData()).width())<=1);QCOMPARE(rect(name.toUtf8().constData()).height(),rect(names[0].toUtf8().constData()).height());}};
            QCOMPARE(object("fallClearMode")->property("text").toString(),QString("Normal"));
            equalButtons({"fallClearMode","fallEndlessMode","fallTitanMode"});equalButtons({"fallNew","fallRetry"});equalButtons({"fallUndo","fallHelp","fallShuffle"});
            QTRY_VERIFY(qAbs(rect("fallNew").left()-rect("fallClearMode").left())<=1);QTRY_VERIFY(qAbs(rect("fallRetry").right()-rect("fallTitanMode").right())<=1);
            QVERIFY(!object("fallHelpDialog")->property("visible").toBool());
            QVERIFY(!qobject_cast<QQuickItem *>(object("fallInstructions"))->isVisible());
            click("fallHelp");QTRY_VERIFY(object("fallHelpDialog")->property("opened").toBool());
            QVERIFY(qobject_cast<QQuickItem *>(object("fallInstructions"))->isVisible());
            click("fallHelpClose");QTRY_VERIFY(!object("fallHelpDialog")->property("visible").toBool());
            QTRY_VERIFY(qAbs(rect("fallEnter").left()-rect("fallUndo").left())<=1);
            QTRY_VERIFY(qAbs(rect("fallEnter").right()-rect("fallShuffle").right())<=1);
            QVERIFY(rect("fallEnter").height()>=80);QVERIFY(rect("fallEnter").top()>rect("fallUndo").bottom());
            auto controls=qobject_cast<QQuickItem *>(object("fallEnter"))->parentItem();
            QTRY_VERIFY(qAbs(rect("fallEnter").bottom()-controls->mapToScene(QPointF(0,controls->height())).y())<=1);
            for(const auto &pair:{QPair<const char *,const char *>{"fallClearMode","fallUndo"},{"fallEndlessMode","fallHelp"},{"fallTitanMode","fallShuffle"}})QTRY_VERIFY(qAbs(rect(pair.first).left()-rect(pair.second).left())<=1);
            game->hint();QVERIFY(game->word().size()>=3);const int expectedPoints=game->selectionScore();const auto path=game->selection();QVERIFY(path.size()>=3);QVERIFY(rect(("fallCell_"+QString::number(path[0].toInt())).toUtf8().constData()).width()>=44);game->cancel();
            auto point=[&](int i){const auto name=("fallCell_"+QString::number(i)).toUtf8();return rect(name.constData()).center().toPoint();};
            QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,point(path[0].toInt()));for(int i=1;i<path.size();++i)QTest::mouseMove(window,point(path[i].toInt()),20);QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,point(path.last().toInt()));QCOMPARE(game->score(),expectedPoints);QVERIFY(game->tilesLeft()<64);
            const int best=game->best();click("fallUndo");QCOMPARE(game->tilesLeft(),64);QCOMPARE(game->best(),best);click("fallRetry");QTest::qWait(60);click("fallConfirm");QCOMPARE(game->score(),0);QCOMPARE(game->tilesLeft(),64);
            if(!client->keepAwake())click("fallKeepAwake");QVERIFY(screen->idleInhibited());
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QTest::qWait(100);QVERIFY(window->grabWindow().save(capture+QString("/wordfall-clear-%1.png").arg(size.width())));}
            click("fallEndlessMode");QVERIFY(game->endless());QVERIFY(game->paused());QVERIFY(QRectF(0,0,window->width(),window->height()).contains(rect("fallPause")));click("fallPause");QVERIFY(!game->paused());QMetaObject::invokeMethod(game,"dropLetter");QVERIFY(game->tilesLeft()>=25);
            equalButtons({"fallNew","fallRetry","fallPause"});equalButtons({"fallUndo","fallHelp","fallShuffle"});
            for(const auto &pair:{QPair<const char *,const char *>{"fallNew","fallUndo"},{"fallRetry","fallHelp"},{"fallPause","fallShuffle"}})QTRY_VERIFY(qAbs(rect(pair.first).left()-rect(pair.second).left())<=1);
            click("fallHelp");QTRY_VERIFY(object("fallHelpDialog")->property("opened").toBool());QVERIFY(game->paused());click("fallHelpClose");QTRY_VERIFY(!object("fallHelpDialog")->property("visible").toBool());
            if(!capture.isEmpty()){game->setPaused(true);QTest::qWait(80);QVERIFY(window->grabWindow().save(capture+QString("/wordfall-endless-%1.png").arg(size.width())));}
            click("fallBack");QVERIFY(client->choosing());QVERIFY(game->paused());QVERIFY(!screen->idleInhibited());QCOMPARE(client->games()[0].toMap().value("id").toString(),QString("wordfall"));client->selectGame("wordfall");QTest::qWait(60);
        }
        click("fallBack");click("puzzlesBack");QVERIFY(!client->active());
    }
    void puzzlesTwentyQuestionsVisualFamilies_data(){
        QTest::addColumn<QStringList>("families");
        QTest::newRow("counts-and-shapes")<<QStringList{"count","shape"};
        QTest::newRow("rotations-and-corners")<<QStringList{"turn","corner"};
    }
    void puzzlesTwentyQuestionsVisualFamilies(){
        QFETCH(QStringList,families);
        QFile file(":/questions/bank.json");QVERIFY(file.open(QIODevice::ReadOnly));const auto bank=QJsonDocument::fromJson(file.readAll()).object().value("questions").toArray();
        QMap<QString,int> remaining{{"synonym",2},{"antonym",2},{"definition",2},{"context",4},{"usage",3},{"connection",3},{"argument",1},{"deduction",1}};QJsonArray cards;
        auto card=[](const QJsonObject &q){QJsonArray choices{q.value("correct")};for(auto v:q.value("distractors").toArray())choices.append(v);return QJsonObject{{"id",q.value("id")},{"options",choices},{"answer",-1}};};
        for(const auto &family:families)for(auto v:bank){const auto q=v.toObject();if(q.value("id").toString()=="pattern-v1-"+family+"-05"){cards.append(card(q));break;}}
        QCOMPARE(cards.size(),2);for(auto v:bank){auto q=v.toObject();auto kind=q.value("kind").toString();if(remaining.value(kind)>0&&!q.value("retired").toBool()){cards.append(card(q));--remaining[kind];}}
        QCOMPARE(cards.size(),20);QDir().mkpath(directory.filePath("puzzles"));write("puzzles/twentyquestions.json",QJsonDocument(QJsonObject{{"version",1},{"index",0},{"reviewing",false},{"best",0},{"reviewBest",0},{"rounds",0},{"progress",QJsonObject()},{"recent",QJsonArray()},{"cards",cards}}).toJson());
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("twentyquestions");auto game=client->quiz();QVERIFY(game->ready());const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        for(const auto &family:families){
            for(const auto &theme:{"spring","dusk"})for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
                media->setTheme(theme);window->resize(size);QTest::qWait(100);QVERIFY(object("quizSequence")->property("visible").toBool());QCOMPARE(game->sequence().size(),4);
                for(int i=0;i<4;++i){auto name=("quizOption_"+QString::number(i)).toUtf8();auto item=qobject_cast<QQuickItem *>(object(name.constData()));QVERIFY(item&&item->isVisible());QVERIFY(item->width()>100&&item->height()>=120);}
                if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/visual-%1-%2-%3.png").arg(family).arg(theme).arg(size.width())));}
            }
            click("quizOption_0");QVERIFY(game->answered());QCOMPARE(game->score(),families.indexOf(family)+1);QTRY_VERIFY(!object("quizChoices")->property("visible").toBool());QVERIFY(!game->answerSymbol().isEmpty());QTest::qWait(80);
            if(!capture.isEmpty())QVERIFY(window->grabWindow().save(capture+QString("/visual-feedback-%1.png").arg(family)));
            click("quizNext");
        }
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void puzzlesTwentyQuestionsTouchThemesAndResume(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("twentyquestions");QTRY_VERIFY(client->ready());auto game=client->quiz();
        QFile bankFile(":/questions/bank.json");QVERIFY(bankFile.open(QIODevice::ReadOnly));QMap<QString,QJsonObject> bank;for(auto v:QJsonDocument::fromJson(bankFile.readAll()).object().value("questions").toArray())bank.insert(v.toObject().value("id").toString(),v.toObject());
        auto saved=[&](){QFile f(WordGameData::savePath("twentyquestions"));if(!f.open(QIODevice::ReadOnly))return QJsonObject();return QJsonDocument::fromJson(f.readAll()).object();};
        auto visibleRect=[&](const char *name){auto item=qobject_cast<QQuickItem *>(object(name));return item&&item->isVisible()&&QRectF(0,0,window->width(),window->height()).contains(item->mapRectToScene(QRectF(0,0,item->width(),item->height())));};
        for(const auto &theme:{"spring","dusk"})for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            media->setTheme(theme);window->resize(size);game->newRound();QTest::qWait(100);
            for(const char *name:{"quizBack","quizNew","quizNext","quizReview","quizStats","quizKeepAwake"})QVERIFY(visibleRect(name));
            for(int n=0;n<20;++n){
                const auto state=saved();const auto card=state.value("cards").toArray()[n].toObject();const auto q=bank.value(card.value("id").toString());int right=-1;const auto options=game->options();for(int i=0;i<4;++i)if(options[i].toMap().value("text").toString()==q.value("correct").toString())right=i;QVERIFY(right>=0);
                const auto captures=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
                if(!captures.isEmpty()){QDir().mkpath(captures);QTest::qWait(30);QVERIFY(window->grabWindow().save(captures+QString("/twenty-%1-%2-%3.png").arg(q.value("kind").toString()).arg(theme).arg(size.width())));}
                const auto name=("quizOption_"+QString::number(n%2?((right+1)%4):right)).toUtf8();QTRY_VERIFY(object(name.constData()));
                auto item=qobject_cast<QQuickItem *>(object(name.constData()));auto scroll=qobject_cast<QQuickItem *>(object("quizBody"));auto flick=qvariant_cast<QObject *>(scroll->property("contentItem"));QVERIFY(flick);
                const auto rect=item->mapRectToScene(QRectF(0,0,item->width(),item->height()));const auto viewport=scroll->mapRectToScene(QRectF(0,0,scroll->width(),scroll->height()));
                if(!viewport.contains(rect)){const double y=flick->property("contentY").toDouble()+rect.center().y()-viewport.center().y();flick->setProperty("contentY",qBound(0.,y,qMax(0.,flick->property("contentHeight").toDouble()-scroll->height())));QTest::qWait(30);}
                if(q.value("kind")!="pattern"){auto label=object(("quizOptionText_"+QString::number(n%2?((right+1)%4):right)).toUtf8().constData());QVERIFY(label);QCOMPARE(label->property("text").toString(),item->property("text").toString());QCOMPARE(label->property("horizontalAlignment").toInt(),int(Qt::AlignHCenter));QVERIFY(label->property("font").value<QFont>().pixelSize()>=24);}
                QVERIFY(object("quizPrompt")->property("font").value<QFont>().pixelSize()>=28);
                QVERIFY(item->height()>=60);QVERIFY(visibleRect(name.constData()));QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,item->mapToScene(QPointF(item->width()/2,item->height()/2)).toPoint());QTRY_VERIFY(game->answered());QVERIFY(!game->explanation().isEmpty());
                QVERIFY(!object(name.constData())->property("enabled").toBool());
                QTRY_VERIFY(!object("quizChoices")->property("visible").toBool());QVERIFY(object("quizChosenAnswer")->property("text").toString().contains(game->chosenAnswer()));
                if(q.value("source").toString().startsWith("book:")){click("quizSource");QTest::qWait(40);QVERIFY(object("quizSourceDetails")->property("text").toString().contains(q.value("reference").toObject().value("publishedAnswer").toString()));click("quizSourceClose");}
                if(q.value("kind")=="pattern"){QVERIFY(visibleRect("quizSequence"));QVERIFY(visibleRect("quizCorrectSymbol"));}
                if(!captures.isEmpty()){QTest::qWait(30);QVERIFY(window->grabWindow().save(captures+QString("/twenty-feedback-%1-%2-%3.png").arg(q.value("kind").toString()).arg(theme).arg(size.width())));}
                if(n==0){const auto prompt=game->prompt();click("quizBack");QVERIFY(!screen->idleInhibited());client->selectGame("twentyquestions");QTest::qWait(50);QCOMPARE(game->prompt(),prompt);QVERIFY(game->answered());}
                click("quizNext");QTest::qWait(25);
            }
            QVERIFY(game->finished());QCOMPARE(game->score(),10);QTRY_VERIFY(visibleRect("quizResult"));QVERIFY(object("quizResult")->property("text").toString().contains("10 / 20"));
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/twenty-results-%1-%2.png").arg(theme).arg(size.width())));}
            click("quizHelp");QTest::qWait(50);click("quizLicences");QTest::qWait(50);click("quizLicencesClose");click("quizHelpClose");
            click("quizStats");QTest::qWait(50);click("quizProgressClose");click("quizReview");QTest::qWait(50);click("quizConfirm");QVERIFY(game->reviewing());QVERIFY(!game->answered());QCOMPARE(game->score(),0);QVERIFY(game->reviewCount()>0);
            if(!capture.isEmpty()){QTest::qWait(80);QVERIFY(window->grabWindow().save(capture+QString("/twenty-question-%1-%2.png").arg(theme).arg(size.width())));}
        }
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));click("quizBack");QVERIFY(client->choosing());QCOMPARE(client->games()[0].toMap().value("id").toString(),QString("twentyquestions"));
    }
    void puzzlesWordFallTitanAndModeGoals(){
        const auto initial=QString(48,'.')+"cat.....planet..";QDir().mkpath(directory.filePath("puzzles"));
        const QJsonObject state{{"board",initial},{"score",0},{"lastWord",""},{"lastPoints",0},{"words",0},{"over",false}};
        auto round=[&](int best){return QJsonObject{{"initial",initial},{"best",best},{"state",state},{"undo",QJsonArray()}};};
        write("puzzles/wordfall.json",QJsonDocument(QJsonObject{{"version",3},{"mode","clear"},{"clear",round(11)},{"endless",round(22)},{"titan",round(0)}}).toJson());
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("wordfall");QTRY_VERIFY(client->ready());auto game=client->fall();
        for(const auto &theme:{"spring","dusk"})for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            media->setTheme(theme);window->resize(size);game->setMode("clear");QTest::qWait(80);
            QTRY_VERIFY(object("fallInstructions")->property("text").toString().startsWith("Normal:"));QCOMPARE(game->best(),11);
            click("fallEndlessMode");QTRY_VERIFY(object("fallInstructions")->property("text").toString().startsWith("Endless:"));QCOMPARE(game->best(),22);
            click("fallTitanMode");game->retry();QTRY_VERIFY(object("fallInstructions")->property("text").toString().startsWith("Titan:"));QVERIFY(game->titan());QVERIFY(game->message().isEmpty());QVERIFY(!object("fallPause")->property("visible").toBool());
            QTRY_COMPARE(object("fallScoreLabel")->property("text").toString(),QString("LONGEST"));
            auto tap=[&](int index){const auto name=("fallCell_"+QString::number(index)).toUtf8();auto cell=qobject_cast<QQuickItem *>(object(name.constData()));QVERIFY(cell);QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell->mapToScene(QPointF(cell->width()/2,cell->height()/2)).toPoint());};
            for(int i=56;i<=61;++i)tap(i);QCOMPARE(game->word(),QString("PLANET"));QTRY_COMPARE(object("fallSelectionScore")->property("text").toString(),QString("6 letters"));click("fallEnter");QCOMPARE(game->score(),6);
            for(int i=56;i<=58;++i)tap(i);click("fallEnter");QCOMPARE(game->score(),6);QCOMPARE(game->best(),6);QTRY_COMPARE(object("fallCurrentScore")->property("text").toString(),QString("6"));
            QVERIFY(object("fallInstructions")->property("text").toString().startsWith("Titan:"));click("fallUndo");QCOMPARE(game->score(),6);
            click("fallRetry");QTest::qWait(50);click("fallConfirm");QCOMPARE(game->score(),0);QCOMPARE(game->best(),6);
        }
        game->newGame();const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        if(!capture.isEmpty())for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(100);QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/titan-%1.png").arg(size.width())));}
    }
    void puzzlesWordFallWildcardsTouchAndThemes(){
        const auto initial=QString(56,'.')+"c*t.....";QDir().mkpath(directory.filePath("puzzles"));
        const QJsonObject state{{"board",initial},{"score",0},{"lastWord",""},{"lastPoints",0},{"words",0},{"over",false}};
        const QJsonObject round{{"initial",initial},{"best",0},{"state",state},{"undo",QJsonArray()}};
        write("puzzles/wordfall.json",QJsonDocument(QJsonObject{{"version",2},{"mode","clear"},{"clear",round}}).toJson());
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("wordfall");QTRY_VERIFY(client->ready());auto game=client->fall();
        for(const auto &theme:{"spring","dusk"})for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            media->setTheme(theme);window->resize(size);game->retry();QTest::qWait(100);
            auto star=object("fallGlyph_57");QVERIFY(star);QCOMPARE(star->property("text").toString(),QString::fromUtf8("★"));
            auto glyphColor=[&](){auto glyph=object("fallGlyph_57");return glyph?glyph->property("color").value<QColor>():QColor();};
            QTRY_COMPARE(glyphColor(),QColor(media->themePalette().value("secondary").toString()));
            for(int index:{56,57,58}){const auto name=("fallCell_"+QString::number(index)).toUtf8();auto cell=qobject_cast<QQuickItem *>(object(name.constData()));QVERIFY(cell);QVERIFY(cell->width()>=44);QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell->mapToScene(QPointF(cell->width()/2,cell->height()/2)).toPoint());}
            QVERIFY(!game->word().contains('*'));QCOMPARE(game->selectionScore(),4);QTRY_COMPARE(object("fallSelectionScore")->property("text").toString(),QString("+4"));
            QTRY_COMPARE(glyphColor(),QColor(media->themePalette().value("accentInk").toString()));
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/wildcards-%1-%2.png").arg(theme).arg(size.width())));}
            click("fallEnter");QCOMPARE(game->score(),54);QTRY_COMPARE(object("fallCurrentScore")->property("text").toString(),QString("54"));QVERIFY(game->message().contains("+50 bonus"));QCOMPARE(game->tilesLeft(),0);click("fallUndo");QCOMPARE(game->tilesLeft(),3);QVERIFY(game->cells()[57].toMap().value("wildcard").toBool());
            QTRY_VERIFY(object("fallStatus")->property("text").toString().contains("clear bonus +50"));
            click("fallShuffle");QTRY_VERIFY(object("fallStatus")->property("text").toString().contains("clear bonus +40"));
            click("fallUndo");QTRY_VERIFY(object("fallStatus")->property("text").toString().contains("clear bonus +50"));
            QTRY_COMPARE(object("fallShuffle")->property("text").toString(),QString("Shuffle (5)"));
            for(int left=5;left>0;--left){click("fallShuffle");QCOMPARE(game->shufflesLeft(),left-1);}
            QTRY_COMPARE(object("fallShuffle")->property("text").toString(),QString("Shuffle (0)"));QVERIFY(!object("fallShuffle")->property("enabled").toBool());
            click("fallUndo");QVERIFY(!object("fallShuffle")->property("enabled").toBool());
            click("fallRetry");QTest::qWait(50);click("fallConfirm");QTRY_VERIFY(object("fallShuffle")->property("enabled").toBool());QCOMPARE(game->shufflesLeft(),6);
        }
    }
    void puzzlesWordFallDiagonalJitterAndTapEditing(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();client->selectGame("wordfall");QTRY_VERIFY(client->ready());auto game=client->fall();
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);game->cancel();
            auto cell=[&](int index){auto name=("fallCell_"+QString::number(index)).toUtf8();return qobject_cast<QQuickItem *>(object(name.constData()));};
            auto point=[&](qreal x,qreal y){auto grid=qobject_cast<QQuickItem *>(object("wordFallGrid"));return grid->mapToScene(QPointF(x*grid->width()/8,y*grid->height()/8)).toPoint();};
            // The intermediate sample lies in a vertical neighbour, just over
            // the corner: it must not steal a diagonally intended gesture.
            QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,point(.5,.5));QTest::mouseMove(window,point(.98,1.04),20);QCOMPARE(game->selection(),QVariantList{0});QTest::mouseMove(window,point(1.5,1.5),20);QCOMPARE(game->selection(),QVariantList({0,9}));QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,point(1.5,1.5));
            const auto first=cell(9);QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,first->mapToScene(QPointF(first->width()/2,first->height()/2)).toPoint());QCOMPARE(game->selection(),QVariantList{0});
            auto start=cell(0);QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,start->mapToScene(QPointF(start->width()/2,start->height()/2)).toPoint());QVERIFY(game->selection().isEmpty());
        }
    }
    void puzzlesNetTouchAndLayout(){
        screen->wake();media->openApplication("puzzles");auto client=media->puzzles();
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);click("puzzleChoice_net");QTRY_VERIFY_WITH_TIMEOUT(client->ready()&&!client->busy(),10000);
            auto board=qobject_cast<QQuickItem *>(object("puzzleBoard"));QVERIFY(board);QVERIFY(board->width()>500);
            for(const auto *name:{"netClockwise","netAnticlockwise","netLock","puzzleNew"}){auto item=qobject_cast<QQuickItem *>(object(name));QVERIFY(item);QVERIFY(item->isVisible());const auto rect=item->mapRectToScene(QRectF(0,0,item->width(),item->height()));QVERIFY(QRectF(0,0,window->width(),window->height()).contains(rect));}
            click("netClockwise");const auto original=client->image();const QPoint cell=board->mapToScene(QPointF(board->width()*.1,board->height()*.1)).toPoint();
            QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell);QVERIFY(client->image()!=original);
            click("netAnticlockwise");QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell);QCOMPARE(client->image(),original);
            const auto touch=QTest::createTouchDevice();QTest::touchEvent(window,touch).press(0,cell,window);QTest::qWait(650);QTest::touchEvent(window,touch).release(0,cell,window);QCoreApplication::processEvents();
            const auto locked=client->image();QVERIFY(locked!=original);QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell);QCOMPARE(client->image(),locked);
            click("netLock");QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,cell);QCOMPARE(client->image(),original);
            click("puzzleUndo");QCOMPARE(client->image(),locked);click("puzzleRedo");QCOMPARE(client->image(),original);
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QTest::qWait(80);QVERIFY(window->grabWindow().save(capture+QString("/net-%1.png").arg(size.width())));}
            click("puzzleChooseBack");QVERIFY(client->choosing());QCOMPARE(client->games()[0].toMap().value("id").toString(),QString("net"));
        }
    }
    void gamesNativePageAndControllerDialog(){
        screen->wake();QFile layout(DashboardConfig::path());QVERIFY(layout.open(QIODevice::ReadOnly));const auto saved=layout.readAll();layout.close();
        auto rect=[this](const char *name){auto item=qobject_cast<QQuickItem*>(object(name));return item?item->mapRectToScene(QRectF(0,0,item->width(),item->height())):QRectF();};
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto shot=[&](const QString &name){if(capture.isEmpty())return;QDir().mkpath(capture);QTest::qWait(80);QVERIFY(window->grabWindow().save(capture+"/"+name+".png"));};
        media->phone()->m_controllers={QVariantMap{{"name","Flydigi Vader 5"},{"path","/fixture/vader"},{"paired",true},{"connected",true}},QVariantMap{{"name","Second controller"},{"path","/fixture/other"},{"paired",false},{"connected",false}}};emit media->phone()->changed();
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            const QString orientation=size.width()>size.height()?"landscape":"portrait";
            window->resize(size);object("dashboardPages")->setProperty("currentIndex",media->dashboardPages().indexOf("games"));QTest::qWait(300);
            click("gamesTile");QTRY_COMPARE(window->property("selectedApp").toString(),QString("games"));QTRY_VERIFY(object("gamePlay_ccleste"));QTest::qWait(80);
            const auto first=rect("gamesGameRow_hcl"),second=rect("gamesGameRow_ccleste");
            QVERIFY(first.width()>500);QVERIFY(first.height()>=96&&first.height()<145);QVERIFY(second.top()>=first.bottom()+8);
            for(const auto &id:{"hcl","ccleste"}){
                const auto row=rect((QByteArray("gamesGameRow_")+id).constData()),title=rect((QByteArray("gamesGameTitle_")+id).constData()),controls=rect((QByteArray("gamesGameControls_")+id).constData()),play=rect((QByteArray("gamePlay_")+id).constData());
                QVERIFY(title.width()>200);QVERIFY(title.height()>25);QVERIFY(controls.height()>=20);
                QVERIFY(controls.top()>=title.bottom()+6);QVERIFY(play.left()>=controls.right()+16);
                QVERIFY(row.contains(title));QVERIFY(row.contains(controls));QVERIFY(row.contains(play));
            }
            QVERIFY(media->games()->controllerConnected());QVERIFY(object("gamePlay_ccleste")->property("enabled").toBool());
            const auto hint=rect("gamesExitHint"),controllerButton=rect("gamesControllersButton");
            QVERIFY(hint.top()>=controllerButton.top());QVERIFY(hint.bottom()<=controllerButton.bottom());QVERIFY(hint.right()<=controllerButton.left());
            QVERIFY(!object("gamesProblemLabel")->property("visible").toBool());
            QFile::remove(directory.filePath("games/input-nodes/event0"));QTRY_VERIFY(!media->games()->controllerConnected());QVERIFY(!object("gamePlay_ccleste")->property("enabled").toBool());
            write("games/input-nodes/event0","");QTRY_VERIFY(media->games()->controllerConnected());QVERIFY(object("gamePlay_ccleste")->property("enabled").toBool());
            shot("games-list-"+orientation);
            QVERIFY(QMetaObject::invokeMethod(object("gamesLibraryList"),"positionViewAtEnd"));QTest::qWait(100);
            QTRY_VERIFY(object("gamePlay_opengw"));QVERIFY(rect("gamesLibraryList").contains(rect("gamePlay_opengw")));
            click("gamesControllersButton");QTRY_VERIFY(object("gamesControllersDialog")->property("visible").toBool());QTest::qWait(80);
            media->games()->m_input={{"connected",true},{"mapped",true},{"name","Flydigi Vader 5"},{"buttons",QStringList{"a","leftshoulder","rightshoulder"}},{"axes",QVariantList{-10,6,0,3,12,8}}};emit media->games()->inputChanged();
            media->phone()->m_confirmationName="Second controller";media->phone()->m_confirmationCode="123456";emit media->phone()->changed();QTest::qWait(80);
            const auto header=rect("gamesControllerHeader"),scroll=rect("gamesControllerScroll"),confirmation=rect("gamesPairConfirmation");
            QVERIFY(header.height()>=64);QVERIFY(scroll.top()>=header.bottom()+12);QVERIFY(scroll.height()>300);QVERIFY(confirmation.top()>=scroll.bottom()+12);
            const auto controller1=rect("gamesControllerRow0"),controller2=rect("gamesControllerRow1");
            QCOMPARE(controller1.height(),qreal(80));QVERIFY(controller2.top()>=controller1.bottom()+8);
            shot("games-controllers-"+orientation);
            media->phone()->cancelConfirmation();object("gamesControllersDialog")->setProperty("visible",false);
            click("gamesBackButton");QTRY_COMPARE(window->property("selectedApp").toString(),QString());QVERIFY(!media->games()->m_controllerWatch.directories().isEmpty());
        }
        QVERIFY(media->openApplication("games"));QTRY_COMPARE(window->property("selectedApp").toString(),QString("games"));
        QVERIFY(layout.open(QIODevice::ReadOnly));QCOMPARE(layout.readAll(),saved);
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void gamesControllerConnectionWakesAndOpens(){
        QFile::remove(directory.filePath("games/input-nodes/event0"));QTRY_VERIFY(!media->games()->controllerConnected());
        media->openAppRequested("home");QTRY_COMPARE(window->property("selectedApp").toString(),QString());
        screen->sleep();QVERIFY(screen->sleeping());
        write("games/input-nodes/event0","");QTRY_VERIFY(!screen->sleeping());
        QTRY_COMPARE(window->property("selectedApp").toString(),QString("games"));
        QVERIFY(!media->games()->busy());QVERIFY(!media->assistant()->active());
        // Sleeping with an already-connected pad must stay asleep on rescans.
        screen->sleep();media->games()->checkController();QVERIFY(screen->sleeping());
        // Calls retain their screen and sleep state on controller arrival.
        QFile::remove(directory.filePath("games/input-nodes/event0"));QTRY_VERIFY(!media->games()->controllerConnected());
        const auto previousState=media->calls()->m_state;
        const auto restoreState=qScopeGuard([&](){media->calls()->m_state=previousState;});
        media->calls()->m_state="connected";write("games/input-nodes/event0","");QTRY_VERIFY(media->games()->controllerConnected());
        QVERIFY(screen->sleeping());screen->wake();
    }
    void gamesControllerBrowsesLaunchesAndRespectsDialogs(){
        screen->wake();QVERIFY(media->openApplication("games"));QTRY_VERIFY(object("gamesLibraryList"));QTest::qWait(100);
        auto games=media->games();
        auto feed=[&](const QStringList &buttons=QStringList{},int y=0){games->handleInput(QJsonObject::fromVariantMap({{"connected",true},{"mapped",true},{"buttons",buttons},{"axes",QVariantList{0,y}}}).toVariantMap());};
        auto selected=[&](){return object("gamesAppPage")->property("selectedGameId").toString();};
        QTRY_COMPARE(selected(),QString("hcl"));feed();feed({"dpdown"});QCOMPARE(selected(),QString("ccleste"));feed();feed({},12);QCOMPARE(selected(),QString("opengw"));feed();feed({"a"});QVERIFY(!games->busy());
        feed();feed({"dpup"});QCOMPARE(selected(),QString("ccleste"));feed();feed({"a"});QTRY_VERIFY(games->status().startsWith("Playing"));QCOMPARE(games->currentId(),QString("ccleste"));QCOMPARE(games->games().first().toMap().value("id").toString(),QString("ccleste"));
        feed({"dpdown"});QVERIFY(!games->m_navigationRepeat.isActive());games->stop();QTRY_VERIFY(!games->busy());QTest::qWait(100);QCOMPARE(selected(),QString("ccleste"));QCOMPARE(object("gamesLibraryList")->property("currentIndex").toInt(),0);
        feed({"a"});QVERIFY(!games->busy());feed();
        click("gamesControllersButton");QTRY_VERIFY(object("gamesControllersDialog")->property("visible").toBool());feed({"a"});QVERIFY(!games->busy());object("gamesControllersDialog")->setProperty("visible",false);QTest::qWait(150);feed();
        click("powerButton");QTRY_VERIFY(object("powerSheet")->property("visible").toBool());feed({"a"});QVERIFY(!games->busy());feed();feed({"b"});QCOMPARE(window->property("selectedApp").toString(),QString("games"));object("powerSheet")->setProperty("visible",false);QTest::qWait(180);
        feed();feed({"b"});QTRY_COMPARE(window->property("selectedApp").toString(),QString());QVERIFY(!games->m_active);QTRY_COMPARE(games->m_monitor.state(),QProcess::NotRunning);
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void gamesOwnAudioAndRestoreWake(){
        prepareWakeAssets();auto voice=media->assistant();voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        QVERIFY(media->openApplication("games"));media->games()->play("ccleste");QTRY_VERIFY(media->games()->status().startsWith("Playing"));
        QTRY_VERIFY(!voice->wakeListening());QVERIFY(!voice->active());QVERIFY(!media->wakeWordAllowed());voice->start();QVERIFY(!voice->active());
        media->handleVolumeKey(115,1);media->handleVolumeKey(114,1);QTest::qWait(150);QVERIFY(media->games()->busy());
        media->handleVolumeKey(114,0);QTest::qWait(1100);QVERIFY(media->games()->busy());
        media->handleVolumeKey(114,1);QTRY_VERIFY(!media->games()->busy());QTRY_VERIFY(voice->wakeListening());QVERIFY(voice->enabled());QVERIFY(!voice->active());
        media->handleVolumeKey(115,0);media->handleVolumeKey(114,0);
    }
    void castNativePageAndFullscreen(){
        QLocalServer server;QVERIFY(server.listen(directory.filePath("cast.sock")));screen->wake();QVERIFY(media->openApplication("cast"));
        auto cast=media->cast();
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);QTRY_VERIFY(object("castStartButton"));QVERIFY(object("castStartButton")->property("enabled").toBool());
            cast->setState("streaming","Demo stream");QTest::qWait(30);QVERIFY(!object("systemTopBar")->property("visible").toBool());QVERIFY(!object("mediaBottomBar")->property("visible").toBool());QVERIFY(!object("castStopButton")->property("visible").toBool());click("castShowControls");QTRY_VERIFY(object("castStopButton")->property("visible").toBool());cast->finish("Done");
        }
        click("castBackButton");QVERIFY(!cast->busy());QVERIFY(!media->assistant()->active());
    }
    void castOwnsAudioAndRestoresWake(){
        QLocalServer server;QVERIFY(server.listen(directory.filePath("cast.sock")));prepareWakeAssets();auto voice=media->assistant();voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        QVERIFY(media->openApplication("cast"));auto cast=media->cast();cast->start();QTRY_VERIFY(server.hasPendingConnections());auto peer=server.nextPendingConnection();QTRY_VERIFY(!voice->wakeListening());QVERIFY(!voice->active());QVERIFY(!media->wakeWordAllowed());
        peer->write(QJsonDocument(QJsonObject{{"state","advertising"},{"port",7236},{"name","Demo Screen"}}).toJson(QJsonDocument::Compact)+'\n');peer->flush();QTRY_COMPARE(cast->state(),QString("advertising"));voice->start();QVERIFY(!voice->active());
        cast->stop();QCOMPARE(cast->state(),QString("restoring"));peer->write(QJsonDocument(QJsonObject{{"state","idle"}}).toJson(QJsonDocument::Compact)+'\n');peer->flush();QTRY_VERIFY(!cast->busy());QTRY_VERIFY(voice->wakeListening());QVERIFY(voice->enabled());QVERIFY(!voice->active());click("castBackButton");
    }
    void callsCompactSelectionUsesOneCallButtonAndReturnsFromFullscreen(){
        screen->wake();auto calls=media->calls();calls->m_peers={QVariantMap{{"id","first"},{"name","Kitchen"},{"address","100.64.0.2"},{"uri","sip:thinksmart@100.64.0.2:5060"}},QVariantMap{{"id","second"},{"name","Living room"},{"address","100.64.0.3"},{"uri","sip:thinksmart@100.64.0.3:5060"}}};calls->m_ready=true;emit calls->changed();
        QVERIFY(media->openApplication("calls"));QTRY_VERIFY(object("callsContact1"));QVERIFY(!object("callsVideo0"));QVERIFY(!object("callsAudio0"));
        auto contact=qobject_cast<QQuickItem*>(object("callsContact1"));QVERIFY(contact);QCOMPARE(contact->height(),qreal(56));click("callsContact1");click("callsDial");
        QTRY_VERIFY(calls->busy());QCOMPARE(calls->peerName(),QString("Living room"));QVERIFY(!object("systemTopBar")->property("visible").toBool());QVERIFY(!object("mediaBottomBar")->property("visible").toBool());
        calls->finish("Call ended");QTRY_VERIFY(object("systemTopBar")->property("visible").toBool());QVERIFY(object("mediaBottomBar")->property("visible").toBool());click("callsBack");
    }
    void callsLocalPreviewRendersAndStopsWhenLeaving(){
        screen->wake();qputenv("THINKSMART_CALLS_TEST_CAMERA","1");auto calls=media->calls();calls->m_runtime=directory.filePath("local-preview");QDir().mkpath(calls->m_runtime);calls->m_ready=true;
        QVERIFY(media->openApplication("calls"));QTRY_VERIFY(calls->previewActive());
        QFile frame(calls->previewPath());QVERIFY(frame.open(QIODevice::WriteOnly));quint32 header[5]={0x31565354,2,2,8,1};frame.write(reinterpret_cast<const char*>(header),sizeof(header));QByteArray pixels;for(int i=0;i<4;++i)pixels.append(QByteArray::fromHex("f0000000"));frame.write(pixels);frame.close();
        auto view=qobject_cast<QQuickItem*>(object("callVideo"));QVERIFY(view);QTRY_VERIFY(view->property("hasFrame").toBool());QTest::qWait(80);const auto shot=window->grabWindow();const auto point=view->mapToScene(QPointF(view->width()/2,view->height()/2)).toPoint();QVERIFY(shot.pixelColor(point).blue()>200);
        click("callsBack");QTRY_VERIFY(!calls->previewActive());QVERIFY(!QFile::exists(calls->previewPath()));QVERIFY(!calls->busy());QVERIFY(!media->assistant()->active());
    }
    void callsContactAndSettingsDialogsAreThemedAndTouchSized(){
        screen->wake();QVERIFY(media->openApplication("calls"));
        for(const QSize size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);click("callsAddContact");QTRY_VERIFY(object("callContactEditor")->property("visible").toBool());
            auto name=qobject_cast<QQuickItem*>(object("callContactName"));auto address=qobject_cast<QQuickItem*>(object("callContactAddress"));QVERIFY(name&&address);QVERIFY(name->height()>=56&&address->height()>=56);QVERIFY(name->property("color").value<QColor>().isValid());
            auto port=qobject_cast<QQuickItem*>(object("callContactPort"));QVERIFY(port&&port->height()>=56);QCOMPARE(port->property("text").toString(),QString("5060"));
            port->setProperty("text","");QTRY_VERIFY(!object("callContactSave")->property("enabled").toBool());port->setProperty("text","50600");QTRY_VERIFY(object("callContactSave")->property("enabled").toBool());
            name->setProperty("text","Kitchen");address->setProperty("text","100.64.0.3");QTest::qWait(30);click("callContactCancel");
            click("callsSettings");QTRY_VERIFY(object("callSettingsDialog")->property("visible").toBool());QCOMPARE(object("callResolution")->property("currentValue").toString(),QString("1024x768"));QVERIFY(object("callRingtone")->property("height").toReal()>=56);QVERIFY(QMetaObject::invokeMethod(object("callSettingsDialog"),"close"));
        }
        click("callsBack");
    }
    void layoutEditorDraftAndApply(){
        screen->wake();click("powerButton");click("modulesSettingsButton");QCOMPARE(window->property("selectedApp").toString(),QString("layout-settings"));
        auto editor=media->layoutEditor();QCOMPARE(editor->pages().size(),4);QVERIFY(!editor->dirty());
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        auto preview=[&](const QString &name){if(capture.isEmpty())return;QDir().mkpath(capture);QTest::qWait(60);QVERIFY(window->grabWindow().save(capture+"/"+name+".png"));};
        auto settings=object("layoutSettingsPage");
        QTest::qWait(40);click("layoutAddApplication");QCOMPARE(settings->property("route").toString(),QString("add"));QVERIFY(!object("addApplication_chess"));preview("guided-add");
        QTest::qWait(40);click("addApplication_iptv");QCOMPARE(settings->property("route").toString(),QString("display"));preview("guided-display");
        QTest::qWait(40);click("applicationWidgetDisplay");QCOMPARE(settings->property("route").toString(),QString("location"));preview("guided-location");
        QTest::qWait(40);click("applicationNewPage");QCOMPARE(settings->property("route").toString(),QString("new-page"));preview("guided-new-page");
        object("applicationNewPageName")->setProperty("text","My page");QTest::qWait(40);click("applicationFinish");QCOMPARE(editor->pages().size(),5);
        QCOMPARE(editor->pages()[4].toMap().value("title").toString(),QString("My page"));QCOMPARE(editor->pages()[4].toMap().value("widgets").toList().size(),1);QVERIFY(editor->modules().value("iptv").toBool());
        click("layoutCancel");QVERIFY(!editor->dirty());QCOMPARE(editor->pages().size(),4);QVERIFY(!QFile::exists(DashboardConfig::path()));
        window->resize(1280,800);media->editLayout();QTest::qWait(40);click("layoutRemoveApplication");QTest::qWait(40);click("removeApplication_radio");click("removeApplication_weather");preview("guided-remove");click("applicationRemoveSelected");QVERIFY(!editor->modules().value("radio").toBool());QVERIFY(!editor->modules().value("weather").toBool());QVERIFY(editor->modules().value("assistant").toBool());
        QSignalSpy restart(media.get(),&Controller::dashboardRestartRequested);click("layoutApply");QCOMPARE(restart.size(),1);QVERIFY(QFile::exists(DashboardConfig::path()));QVERIFY(DeviceConfig::enabled("radio")); // Until restart.
        DeviceConfig::reload();QVERIFY(!DeviceConfig::enabled("radio"));QVERIFY(!media->toolRequest({{"action","radio.play"},{"id","radio4"}}).value("ok").toBool());
    }
    void applicationWidgetsAndTemporaryViews(){
        screen->wake();QFile layout(DashboardConfig::path());QVERIFY(layout.open(QIODevice::ReadOnly));const auto saved=layout.readAll();layout.close();
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty())QDir().mkpath(capture);
        QVERIFY(!chessGame->active());QVERIFY(!media->newsSettings()->active());
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(100);
            if(!capture.isEmpty())QVERIFY(window->grabWindow().save(capture+QString("/application-widgets-%1.png").arg(size.width())));
            for(const auto &app:{"chess","notes","news"}){
                click((QByteArray(app)+"Tile").constData());QTRY_COMPARE(window->property("selectedApp").toString(),QString(app));QVERIFY(object((QByteArray(app)+"AppPage").constData()));
                if(QString(app)=="chess")QVERIFY(chessGame->active());
                if(QString(app)=="news")QVERIFY(media->newsSettings()->active());
                if(!capture.isEmpty()){QTest::qWait(60);QVERIFY(window->grabWindow().save(capture+QString("/application-%1-%2.png").arg(app).arg(size.width())));}
                click("expandedApplicationBack");QTRY_COMPARE(window->property("selectedApp").toString(),QString());QVERIFY(!chessGame->active());QVERIFY(!media->newsSettings()->active());
            }
        }
        QVERIFY(!media->toolRequest({{"action","app.open"},{"application","recipes"}}).value("ok").toBool());
        QVERIFY(!media->toolRequest({{"action","app.open"},{"application","unknown"}}).value("ok").toBool());
        QVERIFY(layout.open(QIODevice::ReadOnly));QCOMPARE(layout.readAll(),saved);QCOMPARE(media->dashboardPages(),QStringList{"home"});
    }
    void applicationOpenVoiceTools_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void applicationOpenVoiceTools(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        prepareWakeAssets();screen->wake();window->setProperty("selectedApp","assistant");
        QFile layout(DashboardConfig::path());QVERIFY(layout.open(QIODevice::ReadOnly));const auto saved=layout.readAll();layout.close();
        QWebSocketServer server("app-open-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QJsonObject session;
        auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject event){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
            const auto e=QJsonDocument::fromJson(message.toUtf8()).object();const auto type=e.value("type").toString();
            if(type=="session.update"||type=="session.start"){session=e.value("session").toObject();send({{"type",live?"session.started":"session.updated"}});}
            if(type=="session.close")send({{"type","session.closed"}});
        });if(!live)send({{"type","session.created"}});});
        auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty()&&voice->inputLevel()>0);
        const auto tools=(live?session.value("delegation").toObject().value("responses").toObject():session).value("tools").toArray();QJsonObject opener;
        for(const auto &t:tools)if(t.toObject().value("name")=="open_application")opener=t.toObject();
        const auto applications=opener.value("parameters").toObject().value("properties").toObject().value("application").toObject().value("enum").toArray();
        QVERIFY(applications.contains("chess"));QVERIFY(!applications.contains("recipes"));QVERIFY(!applications.contains("cards"));
        const QJsonObject item{{"type","function_call"},{"name","open_application"},{"call_id","open-chess"},{"arguments","{\"application\":\"chess\"}"}};
        if(live){
            auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","app"},{"event",e}});};
            nested({{"type","response.created"},{"response",QJsonObject{{"id","open"}}}});nested({{"type","response.output_item.done"},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","open"}}}});
        }else{send({{"type","response.created"},{"response",QJsonObject{{"id","open"}}}});send({{"type","response.done"},{"response",QJsonObject{{"id","open"},{"status","completed"},{"output",QJsonArray{item}}}}});}
        QVERIFY(!media->toolRequest({{"action","app.open"},{"application","recipes"}}).value("ok").toBool());
        QTRY_COMPARE(window->property("selectedApp").toString(),QString("chess"));QVERIFY(chessGame->active());QTest::qWait(100);QVERIFY(voice->active());
        QCOMPARE(voice->snapshot().value("lastTool").toObject().value("function").toString(),QString("open_application"));
        voice->stop("quiet_timeout");QCOMPARE(window->property("selectedApp").toString(),QString("chess"));QVERIFY(chessGame->active());
        QVERIFY(layout.open(QIODevice::ReadOnly));QCOMPARE(layout.readAll(),saved);
        click("expandedApplicationBack");QVERIFY(!chessGame->active());
    }
    void moduleSpeechSchemas_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void moduleSpeechSchemas(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QPointer<QWebSocket> peer;auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();if(e.value("type")=="session.update"||e.value("type")=="session.start")session=e.value("session").toObject();});if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty());
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;
        const auto instructions=session.value("instructions").toString()+owner.value("instructions").toString();for(const auto &marker:{"Radio module","Weather module","Vrm module","Notes module","IPTV module","Markets module","markets.get","iptv.search","notes.add","radio.search","Navidrome music module"})QVERIFY(!instructions.contains(marker));
        bool device=false,personal=false;
        for(const auto &v:owner.value("tools").toArray()){
            const auto f=v.toObject();const auto props=f.value("parameters").toObject().value("properties").toObject();QVERIFY(f.value("name")!="music_action");
            if(f.value("name")=="device_action"||f.value("name")=="personal_action"){
                for(const auto &a:props.value("action").toObject().value("enum").toArray())for(const auto &prefix:{"radio.","weather.","battery.","notes.","iptv.","markets."})QVERIFY(!a.toString().startsWith(prefix));
                if(f.value("name")=="device_action")device=true;
                else{personal=true;for(const auto &a:props.value("data").toObject().value("properties").toObject().value("steps").toObject().value("items").toObject().value("properties").toObject().value("action").toObject().value("enum").toArray())QVERIFY(!a.toString().startsWith("radio."));}
            }
        }
        QVERIFY(device&&personal);voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void marketsWidgetChartWatchlistAndAlerts(){
        screen->wake();window->resize(1280,800);QTest::qWait(80);click("pageButton_markets-room");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);QTRY_VERIFY(object("marketsTile"));click("marketsTile");QTRY_COMPARE(window->property("selectedApp").toString(),QString("markets"));
        QCOMPARE(media->markets()->quotes().size(),5);QVERIFY(media->markets()->selected().value("available").toBool());
        click("marketQuote2");QTRY_COMPARE(media->markets()->focus(),QString("NVDA"));click("marketsRange1W");QCOMPARE(media->markets()->range(),QString("1W"));click("marketsMode");QCOMPARE(media->markets()->mode(),QString("focus"));
        click("marketsAddAlert");QTRY_VERIFY(object("marketsAlertDialog")->property("opened").toBool());object("marketsAlertPrice")->setProperty("text","200");click("marketsSaveAlert");QCOMPARE(media->markets()->alerts().size(),1);QTRY_VERIFY(!object("marketsAlertDialog")->property("visible").toBool());
        click("marketsAlerts");QTRY_VERIFY(object("marketsAlertsDialog")->property("opened").toBool());QTest::qWait(50);click("marketsRemoveAlert0");QTRY_COMPARE(media->markets()->alerts().size(),0);QVERIFY(QMetaObject::invokeMethod(object("marketsAlertsDialog"),"close"));QTRY_VERIFY(!object("marketsAlertsDialog")->property("visible").toBool());
        click("marketsEdit");QTRY_VERIFY(object("marketsWatchlistDialog")->property("opened").toBool());object("marketsSymbols")->setProperty("text","NVDA, BTC, DXY");click("marketsSaveSymbols");QCOMPARE(media->markets()->symbols(),(QStringList{"NVDA","BTC-USD","DX-Y.NYB"}));
        const auto destination=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(100);auto chart=qobject_cast<QQuickItem *>(object("marketsChart"));QVERIFY(chart);QVERIFY(chart->width()>200);QVERIFY(chart->height()>90);if(!destination.isEmpty()){QDir().mkpath(destination);QVERIFY(window->grabWindow().save(destination+QString("/markets-%1.png").arg(size.width())));}}
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));click("marketsBack");QCOMPARE(window->property("selectedApp").toString(),QString());QCOMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);
    }
    void marketsKeyboard(){
        if(!media->virtualKeyboardEnabled())QSKIP("Run separately with Qt Virtual Keyboard");
        screen->wake();media->openAppRequested("markets");
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);click("marketsEdit");QTRY_VERIFY(object("marketsWatchlistDialog")->property("opened").toBool());click("marketsSymbols");QTRY_VERIFY(qobject_cast<QQuickItem *>(object("virtualKeyboard"))->isVisible());click("virtualEnterKey");QTRY_VERIFY(!qobject_cast<QQuickItem *>(object("virtualKeyboard"))->isVisible());click("marketsSaveSymbols");QTRY_VERIFY(!object("marketsWatchlistDialog")->property("visible").toBool());
            click("marketsAddAlert");QTRY_VERIFY(object("marketsAlertDialog")->property("opened").toBool());click("marketsAlertPrice");QTRY_VERIFY(qobject_cast<QQuickItem *>(object("virtualKeyboard"))->isVisible());click("virtualEnterKey");QTRY_VERIFY(!qobject_cast<QQuickItem *>(object("virtualKeyboard"))->isVisible());click("marketsSaveAlert");QTRY_VERIFY(!object("marketsAlertDialog")->property("visible").toBool());
        }
        QCOMPARE(media->markets()->alerts().size(),2);
    }
    void recipesReaderHistorySettingsAndTouchTasks(){
        screen->wake();window->resize(1280,800);QTest::qWait(100);click("pageButton_dev-recipes");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);QTRY_VERIFY(!object("dashboardPages")->property("transitioning").toBool());QTRY_VERIFY(object("recipesTile"));click("recipesTile");QTRY_COMPARE(window->property("selectedApp").toString(),QString("recipes"));auto book=media->recipes();
        const QJsonObject content{{"action","recipes.show"},{"title","Lentil soup"},{"left","## Ingredients\n- [ ] 200 g lentils\n- [ ] 1 onion\n\nServes **four**."},{"right","## Method\n1. Rinse the lentils.\n2. Simmer until tender."}};
        QVERIFY(book->request(content).value("ok").toBool());QTRY_COMPARE(window->property("selectedApp").toString(),QString("recipes"));QTRY_VERIFY(object("recipeText_left"));
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(100);QCOMPARE(object("recipePanes")->property("columns").toInt(),size.width()>size.height()?2:1);
            auto ingredients=qobject_cast<QQuickItem *>(object("recipeIngredients"));QVERIFY(ingredients);QVERIFY(ingredients->height()>250);
        }
        window->resize(1280,800);QTest::qWait(100);
        auto editor=qobject_cast<QQuickItem *>(object("recipeText_left"));QVERIFY(editor);
        auto quickDoc=qvariant_cast<QQuickTextDocument *>(editor->property("textDocument"));QVERIFY(quickDoc);
        QCOMPARE(object("recipeTitle_left")->property("text").toString(),QString("Lentil soup"));
        QVERIFY(object("recipeTitle_left")->property("font").value<QFont>().pixelSize()>book->fontSize());
        const auto heading=quickDoc->textDocument()->begin();QVERIFY(heading.blockFormat().headingLevel()>0);
        const auto headingStyle=heading.begin().fragment().charFormat();QVERIFY(headingStyle.property(QTextFormat::FontPixelSize).toInt()>book->fontSize());
        QVERIFY(headingStyle.foreground().color()!=editor->property("color").value<QColor>());QVERIFY(heading.blockFormat().bottomMargin()>0);
        bool foundBold=false;
        for(auto block=quickDoc->textDocument()->begin();block.isValid();block=block.next())if(!block.blockFormat().headingLevel())for(auto fragment=block.begin();!fragment.atEnd();++fragment){const auto span=fragment.fragment();if(span.charFormat().fontWeight()>=QFont::DemiBold){foundBold=true;QVERIFY(span.charFormat().foreground().color()!=editor->property("color").value<QColor>());}}
        QVERIFY(foundBold);const auto savedMarkdown=book->current().value("left");const auto originalHeadingColor=headingStyle.foreground().color();
        media->setTheme("tide");QTRY_VERIFY(quickDoc->textDocument()->begin().begin().fragment().charFormat().foreground().color()!=originalHeadingColor);QCOMPARE(book->current().value("left"),savedMarkdown);media->setTheme("ember");QTest::qWait(30);
        QTextBlock task;for(auto block=quickDoc->textDocument()->begin();block.isValid();block=block.next())if(block.blockFormat().marker()==QTextBlockFormat::MarkerType::Unchecked){task=block;break;}
        QVERIFY(task.isValid());const auto rect=quickDoc->textDocument()->documentLayout()->blockBoundingRect(task);
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,editor->mapToScene(QPointF(22,rect.center().y()+2)).toPoint());
        QTRY_VERIFY(book->current().value("left").toString().contains("[x]"));RecipeBook restored;QVERIFY(restored.current().value("left").toString().contains("[x]"));
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,editor->mapToScene(QPointF(22,rect.center().y()+2)).toPoint());
        QTRY_VERIFY(!book->current().value("left").toString().contains("[x]"));QVERIFY(!book->current().value("left").toString().contains("<span"));QVERIFY(!book->current().value("left").toString().contains("Lentil soup"));
        auto second=content;second.insert("title","Vegetable stew");QVERIFY(book->request(second).value("ok").toBool());click("recipeOlder");QCOMPARE(book->current().value("title").toString(),QString("Lentil soup"));click("recipeNewer");QCOMPARE(book->current().value("title").toString(),QString("Vegetable stew"));
        click("recipeSettingsButton");QTRY_VERIFY(object("recipeSettings")->property("opened").toBool());QVERIFY(object("recipeFontSize")->setProperty("value",30));click("recipeSaveSettings");QCOMPARE(book->fontSize(),30);
        click("recipeDelete");QTest::qWait(80);click("recipeConfirmDelete");QCOMPARE(book->count(),1);QCOMPARE(book->current().value("title").toString(),QString("Lentil soup"));
        const auto capture=qEnvironmentVariable("THINKSMART_RECIPE_SCREENSHOTS");if(!capture.isEmpty())for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(120);QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/recipes-%1.png").arg(size.width())));}
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void recipesSwipeExitsWithoutBreakingVerticalScroll(){
        screen->wake();window->resize(1280,800);QTest::qWait(100);click("pageButton_dev-recipes");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);QTRY_VERIFY(!object("dashboardPages")->property("transitioning").toBool());
        QString ingredients="## Ingredients\n";for(int i=0;i<60;++i)ingredients+=QString("- Item %1 for the recipe\n").arg(i+1);
        QVERIFY(media->recipes()->request({{"action","recipes.show"},{"title","A long recipe"},{"left",ingredients},{"right","## Method\nTake your time."}}).value("ok").toBool());
        auto touch=QTest::createTouchDevice();
        auto swipe=[&](QPoint from,QPoint to){
            auto sequence=QTest::touchEvent(window,touch);sequence.press(0,from,window).commit();QTest::qWait(20);
            for(int i=1;i<=12;++i){sequence.move(0,from+(to-from)*i/12,window).commit();QTest::qWait(20);}
            sequence.release(0,to,window).commit();
        };
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            media->openAppRequested("recipes");window->resize(size);QTest::qWait(100);
            auto scroll=qobject_cast<QQuickItem *>(object("recipeScroll_left"));QVERIFY(scroll);
            swipe(scroll->mapToScene(QPointF(scroll->width()*.7,scroll->height()*.8)).toPoint(),scroll->mapToScene(QPointF(scroll->width()*.7,scroll->height()*.25)).toPoint());
            QTRY_VERIFY(scroll->property("contentY").toReal()>0);QCOMPARE(window->property("selectedApp").toString(),QString("recipes"));
            auto reader=qobject_cast<QQuickItem *>(object("recipesAppPage"));QVERIFY(reader);
            const bool left=size.width()>size.height();
            swipe(reader->mapToScene(QPointF(reader->width()*(left?.8:.2),reader->height()*.35)).toPoint(),reader->mapToScene(QPointF(reader->width()*(left?.2:.8),reader->height()*.35)).toPoint());
            QTRY_COMPARE(window->property("selectedApp").toString(),QString());QCOMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);
        }
    }
    void recipesVoiceTools_data(){
        QTest::addColumn<bool>("live");QTest::addColumn<bool>("compose");
        QTest::newRow("realtime-show")<<false<<false;QTest::newRow("live-show")<<true<<false;
        QTest::newRow("realtime-second-recipe")<<false<<true;QTest::newRow("live-second-recipe")<<true<<true;
    }
    void recipesVoiceTools(){
        QFETCH(bool,compose);QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QTcpServer textServer;int textCalls=0;
        auto resetTextEndpoint=qScopeGuard([](){qunsetenv("THINKSMART_RECIPES_TEST_ENDPOINT");});
        if(compose){
            QVERIFY(textServer.listen(QHostAddress::LocalHost));qputenv("THINKSMART_RECIPES_TEST_ENDPOINT",QString("http://127.0.0.1:%1/v1/responses").arg(textServer.serverPort()).toUtf8());
            connect(&textServer,&QTcpServer::newConnection,this,[&](){auto socket=textServer.nextPendingConnection();connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);connect(socket,&QTcpSocket::readyRead,this,[&,socket](){
                const auto bytes=socket->property("input").toByteArray()+socket->readAll();socket->setProperty("input",bytes);const int boundary=bytes.indexOf("\r\n\r\n");if(boundary<0||socket->property("handled").toBool())return;
                const auto length=QRegularExpression("content-length: (\\d+)",QRegularExpression::CaseInsensitiveOption).match(QString::fromLatin1(bytes.left(boundary)));if(!length.hasMatch()||bytes.size()-boundary-4<length.captured(1).toInt())return;
                socket->setProperty("handled",true);textCalls++;
                const auto input=QJsonDocument::fromJson(bytes.mid(boundary+4)).object();const auto request=QJsonDocument::fromJson(input.value("input").toString().toUtf8()).object();QVERIFY(request.value("previousOutput").toObject().isEmpty());
                const QJsonObject doc{{"title","Croatian stew"},{"left","## Ingredients\n- [ ] Vegetables"},{"right","## Method\n1. Simmer."}};
                const auto body=QJsonDocument(QJsonObject{{"status","completed"},{"output",QJsonArray{QJsonObject{{"type","message"},{"content",QJsonArray{QJsonObject{{"type","output_text"},{"text",QString::fromUtf8(QJsonDocument(doc).toJson())}}}}}}}}).toJson();
                QTimer::singleShot(200,socket,[socket,body](){socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+QByteArray::number(body.size())+"\r\n\r\n"+body);socket->disconnectFromHost();});
            });});
            QVERIFY(media->recipes()->request({{"action","recipes.show"},{"title","First recipe"},{"left","- [x] Lentils"},{"right","1. Simmer."}}).value("ok").toBool());QCOMPARE(media->recipes()->count(),1);
        }
        QJsonObject session;QPointer<QWebSocket> peer;auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();if(e.value("type")=="session.update"||e.value("type")=="session.start"){session=e.value("session").toObject();peer->sendTextMessage(live?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");}});if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();window->setProperty("selectedApp","assistant");QTest::qWait(40);auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty());
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;QVERIFY(QJsonDocument(owner.value("tools").toArray()).toJson().contains("recipe_action"));QVERIFY(owner.value("instructions").toString().contains("Recipes module"));
        const QJsonObject args=compose?QJsonObject{{"action","recipes.compose"},{"request","A classic Croatian dish"}}:QJsonObject{{"action","recipes.show"},{"title","Soup"},{"left","- [ ] Lentils"},{"right","1. Simmer."}};
        const QJsonObject item{{"type","function_call"},{"name","recipe_action"},{"call_id","recipe-call"},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}};
        auto send=[&](QJsonObject e){peer->sendTextMessage(QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)));};
        if(live){auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","d1"},{"event",e}});};nested({{"type","response.created"},{"response",QJsonObject{{"id","r-recipe"}}}});nested({{"type","response.output_item.done"},{"response_id","r-recipe"},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","r-recipe"}}}});}
        else{send({{"type","response.created"},{"response",QJsonObject{{"id","r-recipe"}}}});
            if(compose){send({{"type","response.output_audio_transcript.delta"},{"response_id","r-recipe"},{"item_id","preamble"},{"delta","Sure, let me think about a classic Croatian dish to set you up with."}});send({{"type","response.output_audio.delta"},{"response_id","r-recipe"},{"item_id","preamble"},{"content_index",0},{"delta",QString::fromLatin1(QByteArray(24000,'\0').toBase64())}});QTRY_VERIFY(!voice->transcript().isEmpty());QVERIFY(voice->active());}
            send({{"type","response.done"},{"response",QJsonObject{{"id","r-recipe"},{"status","completed"},{"output",QJsonArray{item}}}}});}
        QTRY_COMPARE(media->recipes()->count(),compose?2:1);QCOMPARE(media->recipes()->current().value("title").toString(),compose?QString("Croatian stew"):QString("Soup"));if(compose){QCOMPARE(textCalls,1);media->recipes()->navigate(1);QCOMPARE(media->recipes()->current().value("title").toString(),QString("First recipe"));QVERIFY(media->recipes()->current().value("left").toString().contains("[x]"));media->recipes()->navigate(-1);}QTRY_COMPARE(voice->snapshot().value("lastTool").toObject().value("function").toString(),QString("recipe_action"));QCOMPARE(window->property("selectedApp").toString(),QString("recipes"));QTest::qWait(80);QVERIFY(voice->active());QCOMPARE(peer->state(),QAbstractSocket::ConnectedState);voice->stop();QCOMPARE(voice->snapshot().value("lastStop").toObject().value("reason").toString(),QString("user_request"));QVERIFY(!QJsonDocument(voice->snapshot().value("lastStop").toObject()).toJson().contains("Croatian"));
    }
    void tvArchiveBrowserAndProgressControls(){
        screen->wake();window->resize(1280,800);QTest::qWait(60);click("pageButton_dev-tv");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);click("tvArchiveTile");QCOMPARE(window->property("selectedApp").toString(),QString("tvarchive"));QTRY_VERIFY(media->tvArchive()->active());QTRY_COMPARE(object("tvArchiveList")->property("count").toInt(),1);QTRY_VERIFY(object("tvArchiveRow0"));click("tvArchiveRow0");QCOMPARE(object("tvArchiveList")->property("count").toInt(),3);QCOMPARE(media->tvArchive()->seasons().size(),4);
        click("tvArchiveAutoplay");QVERIFY(media->tvArchive()->autoplay());
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(80);auto list=qobject_cast<QQuickItem *>(object("tvArchiveList"));auto random=qobject_cast<QQuickItem *>(object("tvArchiveRandom"));QVERIFY(list&&random);QVERIFY(list->height()>size.height()/2);QVERIFY(random->mapToScene(QPointF(random->width(),0)).x()<=size.width());
            click("tvArchiveSeason");QTRY_VERIFY(object("tvArchiveSeasonPopup")->property("opened").toBool());QTRY_VERIFY(object("tvArchiveSeasonOption2"));click("tvArchiveSeasonOption2");QTRY_COMPARE(media->tvArchive()->season(),QString("2"));QCOMPARE(object("tvArchiveList")->property("count").toInt(),1);QTRY_VERIFY(!object("tvArchiveSeasonPopup")->property("visible").toBool());
            click("tvArchiveSeason");QTRY_VERIFY(object("tvArchiveSeasonPopup")->property("opened").toBool());QTRY_VERIFY(object("tvArchiveSeasonOption0"));click("tvArchiveSeasonOption0");QTRY_VERIFY(media->tvArchive()->season().isEmpty());QCOMPARE(object("tvArchiveList")->property("count").toInt(),3);QTRY_VERIFY(!object("tvArchiveSeasonPopup")->property("visible").toBool());
        }
        click("tvArchiveBack");QTRY_COMPARE(object("tvArchiveList")->property("count").toInt(),1);click("tvArchiveBack");QCOMPARE(window->property("selectedApp").toString(),QString());
    }
    void tvArchiveVoiceTools_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void audiobooksWidgetAndDiscovery(){
        screen->wake();window->resize(1280,800);QTest::qWait(60);click("pageButton_dev-books");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);click("audiobooksTile");QCOMPARE(window->property("selectedApp").toString(),QString("audiobooks"));
        QTRY_COMPARE(object("audiobooksList")->property("count").toInt(),1);QTRY_VERIFY(object("audiobookRow0"));click("audiobookRow0");QCOMPARE(media->audiobooks()->detail().value("id").toString(),QString("lv:753"));QCOMPARE(object("audiobooksChapters")->property("count").toInt(),2);
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(100);
            auto chapters=qobject_cast<QQuickItem *>(object("audiobooksChapters"));auto info=qobject_cast<QQuickItem *>(object("audiobooksBookInfo"));auto resume=qobject_cast<QQuickItem *>(object("audiobooksResume"));QVERIFY(chapters&&info&&resume);
            QVERIFY(chapters->height()>300);QVERIFY(resume->width()<=200);
            if(size.width()>size.height())QVERIFY(chapters->mapToScene(QPointF()).x()>=info->mapToScene(QPointF()).x()+info->width());
            else QVERIFY(chapters->mapToScene(QPointF()).y()>=info->mapToScene(QPointF()).y()+info->height());
            if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/audiobooks-%1.png").arg(size.width())));}
        }
        click("audiobooksTab_top");QCOMPARE(media->audiobooks()->tab(),QString("top"));QTRY_COMPARE(object("audiobooksList")->property("count").toInt(),1);QTRY_VERIFY(object("audiobookRow0"));click("audiobookRow0");QCOMPARE(media->audiobooks()->chapters().size(),2);
        click("audiobooksTab_picks");QCOMPARE(media->audiobooks()->periods().size(),1);QTRY_VERIFY(object("audiobookRow0"));click("audiobookRow0");QCOMPARE(media->audiobooks()->detail().value("id").toString(),QString("lv:753"));
        QCOMPARE(object("audiobooksSave")->property("text").toString(),QString("Remove"));click("audiobooksSave");QTRY_VERIFY(object("audiobooksRemoveDialog")->property("opened").toBool());click("audiobooksCancelRemoval");QTRY_VERIFY(!object("audiobooksRemoveDialog")->property("visible").toBool());QVERIFY(media->audiobooks()->detail().value("saved").toBool());
        click("audiobooksSave");QTRY_VERIFY(object("audiobooksRemoveDialog")->property("opened").toBool());QTest::qWait(50);click("audiobooksConfirmRemoval");QTRY_VERIFY(!object("audiobooksRemoveDialog")->property("visible").toBool());QCOMPARE(object("audiobooksSave")->property("text").toString(),QString("Save"));click("audiobooksSave");QTRY_VERIFY(media->audiobooks()->detail().value("saved").toBool());QCOMPARE(object("audiobooksSave")->property("text").toString(),QString("Remove"));
        click("audiobooksBack");click("audiobooksBack");QCOMPARE(window->property("selectedApp").toString(),QString());
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void audiobooksResumeShowsLoadingUntilPlayerStarts(){
        write("book-player","#!/bin/sh\nexec sleep 20\n");QFile::setPermissions(directory.filePath("book-player"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);qputenv("THINKSMART_MEDIA_TEST_PLAYER",directory.filePath("book-player").toUtf8());
        screen->wake();window->resize(1280,800);QTest::qWait(60);click("pageButton_dev-books");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);QTRY_VERIFY(!object("dashboardPages")->property("transitioning").toBool());QTRY_VERIFY(object("audiobookWidgetResume"));click("audiobookWidgetResume");
        QCOMPARE(media->state(),QString("connecting"));QVERIFY(!media->audiobooks()->preparing());QCOMPARE(object("audiobookWidgetResume")->property("text").toString(),QString("Loading…"));QVERIFY(!object("audiobookWidgetResume")->property("enabled").toBool());
        click("audiobooksTile");QTRY_VERIFY(object("audiobookRow0"));click("audiobookRow0");QCOMPARE(object("audiobooksResume")->property("text").toString(),QString("Loading…"));QVERIFY(!object("audiobooksResume")->property("enabled").toBool());
        QTest::qWait(150);QCOMPARE(object("audiobooksResume")->property("text").toString(),QString("Loading…"));
        media->stop();QVERIFY(object("audiobooksResume")->property("enabled").toBool());QVERIFY(object("audiobooksResume")->property("text").toString()!=QString("Loading…"));
        write("book-player","#!/bin/sh\nexit 1\n");click("audiobooksResume");QCOMPARE(object("audiobooksResume")->property("text").toString(),QString("Loading…"));QTRY_COMPARE(media->state(),QString("error"));QVERIFY(object("audiobooksResume")->property("enabled").toBool());QVERIFY(object("audiobooksResume")->property("text").toString()!=QString("Loading…"));
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void tvArchiveVoiceTools(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QList<QJsonObject> messages;QPointer<QWebSocket> peer;auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();messages.append(e);if(e.value("type")=="session.update"||e.value("type")=="session.start"){session=e.value("session").toObject();peer->sendTextMessage(live?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");}});if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty());
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;QVERIFY(owner.value("instructions").toString().contains("TV Archive module"));QVERIFY(QJsonDocument(owner.value("tools").toArray()).toJson().contains("tvarchive.play"));
        const auto episodeId=media->tvArchive()->request({{"action","tvarchive.list"},{"id",media->tvArchive()->request({{"action","tvarchive.list"}}).value("items").toArray()[0].toObject().value("id")}}).value("items").toArray()[0].toObject().value("id").toString();
        const QJsonObject item{{"type","function_call"},{"name","device_action"},{"call_id","archive-call"},{"arguments",QString::fromUtf8(QJsonDocument(QJsonObject{{"action","tvarchive.play"},{"id",episodeId}}).toJson(QJsonDocument::Compact))}};
        auto send=[&](QJsonObject e){peer->sendTextMessage(QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)));};
        if(live){auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","d1"},{"event",e}});};nested({{"type","response.created"},{"response",QJsonObject{{"id","r-book"}}}});nested({{"type","response.output_item.done"},{"response_id","r-book"},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","r-book"}}}});}
        else {send({{"type","response.created"},{"response",QJsonObject{{"id","r-book"}}}});send({{"type","response.done"},{"response",QJsonObject{{"id","r-book"},{"status","completed"},{"output",QJsonArray{item}}}}});}
        QTRY_COMPARE(media->source(),QString("tvarchive"));QTRY_VERIFY(std::any_of(messages.cbegin(),messages.cend(),[](auto r){return QJsonDocument(r).toJson().contains("archive-call")&&QJsonDocument(r).toJson().contains("accepted");}));voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void audiobooksVoiceTools_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void audiobooksVoiceTools(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QList<QJsonObject> messages;QPointer<QWebSocket> peer;auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();messages.append(e);if(e.value("type")=="session.update"||e.value("type")=="session.start"){session=e.value("session").toObject();peer->sendTextMessage(live?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");}});if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty());
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;QVERIFY(owner.value("instructions").toString().contains("Audiobooks module"));QVERIFY(QJsonDocument(owner.value("tools").toArray()).toJson().contains("audiobooks.play"));
        const QJsonObject item{{"type","function_call"},{"name","device_action"},{"call_id","book-call"},{"arguments","{\"action\":\"audiobooks.play\",\"id\":\"lv:753\"}"}};
        auto send=[&](QJsonObject e){peer->sendTextMessage(QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)));};
        if(live){auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","d1"},{"event",e}});};nested({{"type","response.created"},{"response",QJsonObject{{"id","r-book"}}}});nested({{"type","response.output_item.done"},{"response_id","r-book"},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","r-book"}}}});}
        else {send({{"type","response.created"},{"response",QJsonObject{{"id","r-book"}}}});send({{"type","response.done"},{"response",QJsonObject{{"id","r-book"},{"status","completed"},{"output",QJsonArray{item}}}}});}
        QTRY_COMPARE(media->source(),QString("audiobooks"));QTRY_VERIFY(std::any_of(messages.cbegin(),messages.cend(),[](auto r){return QJsonDocument(r).toJson().contains("book-call")&&QJsonDocument(r).toJson().contains("accepted");}));voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void marketsVoiceTools_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void marketsVoiceTools(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QList<QJsonObject> messages;QPointer<QWebSocket> peer;auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();messages.append(e);if(e.value("type")=="session.update"||e.value("type")=="session.start"){session=e.value("session").toObject();peer->sendTextMessage(live?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");}});if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty());
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;QVERIFY(owner.value("instructions").toString().contains("Markets module"));QVERIFY(QJsonDocument(owner.value("tools").toArray()).toJson().contains("markets.alert.add"));
        const QJsonObject item{{"type","function_call"},{"name","device_action"},{"call_id","market-call"},{"arguments","{\"action\":\"markets.alert.add\",\"symbol\":\"NVDA\",\"direction\":\"above\",\"price\":200}"}};
        auto send=[&](QJsonObject e){peer->sendTextMessage(QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)));};
        if(live){auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","d1"},{"event",e}});};nested({{"type","response.created"},{"response",QJsonObject{{"id","r-market"}}}});nested({{"type","response.output_item.done"},{"response_id","r-market"},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","r-market"}}}});}
        else {send({{"type","response.created"},{"response",QJsonObject{{"id","r-market"}}}});send({{"type","response.done"},{"response",QJsonObject{{"id","r-market"},{"status","completed"},{"output",QJsonArray{item}}}}});}
        QTRY_COMPARE(media->markets()->alerts().size(),1);QTRY_VERIFY(std::any_of(messages.cbegin(),messages.cend(),[](auto r){return QJsonDocument(r).toJson().contains("market-call")&&QJsonDocument(r).toJson().contains("alerts");}));voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void iptvBrowserSavesCustomStreams(){
        screen->wake();
        auto musicTile=qobject_cast<QQuickItem *>(object("musicTile"));QVERIFY(musicTile);const auto musicSize=musicTile->size();
        media->openAppRequested("tv");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);QTRY_VERIFY(!object("dashboardPages")->property("transitioning").toBool());
        auto tvTile=qobject_cast<QQuickItem *>(object("iptvTile"));QVERIFY(tvTile);QVERIFY(std::abs(tvTile->width()-musicSize.width())<2);QVERIFY(std::abs(tvTile->height()-musicSize.height())<2);
        QVERIFY(!media->iptv()->active());click("iptvTile");QCOMPARE(window->property("selectedApp").toString(),QString("iptv"));
        QTRY_VERIFY(media->iptv()->active());QVERIFY(!media->iptv()->busy());QCOMPARE(media->iptv()->favourites().size(),1);
        auto page=object("iptvAppPage");QVERIFY(page);QCOMPARE(page->property("tab").toString(),QString("saved"));
        auto list=object("iptvChannels");QVERIFY(list);QTRY_COMPARE(list->property("count").toInt(),1);
        QTRY_VERIFY(object("iptvSave0"));click("iptvSave0");QTRY_COMPARE(list->property("count").toInt(),0);QCOMPARE(media->iptv()->favourites().size(),0);
        QTest::qWait(30);QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
        QVERIFY(media->iptv()->favourite("fixture-tv",true));QTRY_COMPARE(list->property("count").toInt(),1);
        page->setProperty("tab","directory");QCOMPARE(list->property("count").toInt(),1);
        click("iptvSave0");QTest::qWait(30);QCOMPARE(media->iptv()->favourites().size(),0);
        click("iptvSave0");QTest::qWait(30);QCOMPARE(media->iptv()->favourites().size(),1);

        object("iptvSearch")->setProperty("text","unmatched");QTRY_COMPARE(list->property("count").toInt(),0);
        object("iptvSearch")->setProperty("text","");QTRY_COMPARE(list->property("count").toInt(),1);
        click("iptvOptionsButton");click("iptvAddStream");QTRY_VERIFY(object("iptvCustomDialog")->property("visible").toBool());
        object("iptvCustomName")->setProperty("text","My channel");object("iptvCustomUrl")->setProperty("text","https://example.test/live.m3u8?token=private-fixture");click("iptvCustomSave");
        QTRY_VERIFY(!object("iptvCustomDialog")->property("visible").toBool());QCOMPARE(media->iptv()->favourites().size(),2);QCOMPARE(page->property("tab").toString(),QString("saved"));
        const auto json=QJsonDocument(media->toolRequest({{"action","iptv.list"}})).toJson();QVERIFY(!json.contains("private-fixture"));QVERIFY(!json.contains("fixture-secret"));
        const auto destination=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        if(!destination.isEmpty()){QDir().mkpath(destination);for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(100);QVERIFY(window->grabWindow().save(destination+QString("/iptv-%1.png").arg(size.width())));}}
        click("iptvBackButton");QCOMPARE(window->property("selectedApp").toString(),QString());QCOMPARE(object("dashboardPages")->property("currentIndex").toInt(),4);
        window->resize(1280,800);QTest::qWait(50);QVERIFY(tvTile->width()<window->width()/2);QVERIFY(tvTile->height()<window->height()/2);
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void radioDirectorySearchFavouritesAndReturn(){
        RadioServer server;server.rows={RadioServer::row("Worldwide jazz","https://radio.example.test/jazz")};qputenv("THINKSMART_RADIO_BROWSER_TEST_SERVERS",server.url().toUtf8());auto reset=qScopeGuard([](){qunsetenv("THINKSMART_RADIO_BROWSER_TEST_SERVERS");});
        screen->wake();window->setProperty("selectedApp","radio");auto page=object("radioAppPage");QVERIFY(page);QCOMPARE(page->property("category").toString(),QString("favourites"));
        auto list=object("radioResults");QVERIFY(list);QCOMPARE(list->property("count").toInt(),3);QCOMPARE(server.searches(),0);
        object("radioSearch")->setProperty("text","Jazz");QTRY_VERIFY(server.searches()>0);QTRY_VERIFY(!radio->searchBusy());QTRY_COMPARE(list->property("count").toInt(),1);QTRY_VERIFY(object("radioFavourite0"));click("radioFavourite0");QCOMPARE(radio->favouriteCount(),4);
        click("radioCategory_favourites");QCOMPARE(list->property("count").toInt(),4);QCOMPARE(server.searches(),1);
        QCOMPARE(media->toolRequest({{"action","radio.favourites"}}).value("stations").toArray().size(),4);
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        if(!capture.isEmpty()){QDir().mkpath(capture);for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(80);QVERIFY(window->grabWindow().save(capture+QString("/radio-%1.png").arg(size.width())));}}
        click("radioBackButton");window->setProperty("selectedApp","radio");QCOMPARE(page->property("category").toString(),QString("favourites"));
        window->resize(1280,800);QTest::qWait(50);QVERIFY(qobject_cast<QQuickItem *>(list)->height()>300);QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void radioPlaybackControls() {
        write("radio-player", "#!/bin/sh\nexec sleep 20\n");
        const auto player = directory.filePath("radio-player");
        QVERIFY(QFile::setPermissions(player, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        qputenv("THINKSMART_MEDIA_TEST_PLAYER", player.toUtf8());
        connect(radio.get(), &RadioCatalog::interruptPlayback, media.get(), &Controller::stop);
        connect(radio.get(), &RadioCatalog::playRequested, media.get(), &Controller::playRadio);
        screen->wake();
        window->resize(1280, 800);
        media->openAppRequested("radio");
        QTRY_VERIFY(object("radioStation0"));
        QTest::qWait(100);
        click("radioStation0");
        QCOMPARE(media->radioId(), radio->selectedId());
        QCOMPARE(media->state(), QString("connecting"));

        auto volumePopup = object("mediaVolumePopup");
        auto sleepPopup = object("mediaSleepTimerPopup");
        auto volumeButton = qobject_cast<QQuickItem *>(object("mediaVolumeButton"));
        auto sleepButton = qobject_cast<QQuickItem *>(object("mediaSleepTimerButton"));
        QVERIFY(volumePopup);
        QVERIFY(sleepPopup);
        QVERIFY(volumeButton);
        QVERIFY(sleepButton);
        for (const auto &size : {QSize(1280, 800), QSize(800, 1280)}) {
            window->resize(size);
            media->setTheme(size.width() > size.height() ? "autumn" : "tide");
            QTest::qWait(80);
            QCOMPARE(volumeButton->width(), 80);
            QCOMPARE(sleepButton->width(), 80);
            QVERIFY(volumeButton->x() >= sleepButton->x() + sleepButton->width());
            click("mediaVolumeButton");
            QTRY_VERIFY(volumePopup->property("opened").toBool());
            media->setVolume(25);
            click("mediaVolumeSlider");
            QVERIFY(qAbs(media->volume() - 50) <= 2);
            auto slider = qobject_cast<QQuickItem *>(object("mediaVolumeSlider"));
            QVERIFY(slider);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              slider->mapToScene(QPointF(slider->width() / 2, slider->height() / 4)).toPoint());
            QVERIFY(media->volume() > 65);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              slider->mapToScene(QPointF(slider->width() / 2, slider->height() * 3 / 4)).toPoint());
            QVERIFY(media->volume() < 35);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(4, 4));
            QTRY_VERIFY(!volumePopup->property("visible").toBool());

            click("mediaSleepTimerButton");
            QTRY_VERIFY(sleepPopup->property("opened").toBool());
            click("mediaSleepMinutes30");
            QVERIFY(media->sleepTimerActive());
            QVERIFY(media->sleepTimerRemainingSeconds() >= 1799);
            QTRY_VERIFY(!sleepPopup->property("visible").toBool());
            click("mediaSleepTimerButton");
            QTRY_VERIFY(sleepPopup->property("opened").toBool());
            click("mediaCancelSleepTimer");
            QVERIFY(!media->sleepTimerActive());
            QTRY_VERIFY(!sleepPopup->property("visible").toBool());
        }

        click("mediaSleepTimerButton");
        QTRY_VERIFY(sleepPopup->property("opened").toBool());
        click("mediaSleepMinutes30");
        QTRY_VERIFY(!sleepPopup->property("visible").toBool());
        click("radioPlayButton");
        QVERIFY(!media->sleepTimerActive());
        QCOMPARE(media->state(), QString("stopped"));

        click("radioStation0");
        QCOMPARE(media->state(), QString("connecting"));
        media->setSleepTimer(1);
        QVERIFY(media->sleepTimerActive());
        click("radioBackButton");
        screen->sleep();
        QVERIFY(media->sleepTimerActive());
        QTRY_COMPARE(media->state(), QString("stopped"));
        QVERIFY(!media->sleepTimerActive());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join("\n")));
    }
    void iptvVoiceToolsAndFullscreen_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void iptvVoiceToolsAndFullscreen(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QList<QJsonObject> messages;QPointer<QWebSocket> peer;auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();messages.append(e);if(e.value("type")=="session.update"||e.value("type")=="session.start"){session=e.value("session").toObject();peer->sendTextMessage(live?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");}});if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();screen->wake();window->setProperty("selectedApp","assistant");auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty());
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;
        QVERIFY(owner.value("instructions").toString().contains("IPTV module"));QVERIFY(QJsonDocument(owner.value("tools").toArray()).toJson().contains("iptv.play"));
        const QJsonObject item{{"type","function_call"},{"name","device_action"},{"call_id","tv-call"},{"arguments","{\"action\":\"iptv.play\",\"id\":\"fixture-tv\"}"}};
        auto send=[&](QJsonObject e){peer->sendTextMessage(QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)));};
        if(live){
            auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","d1"},{"event",e}});};
            nested({{"type","response.created"},{"response",QJsonObject{{"id","r-tv"}}}});
            nested({{"type","response.output_item.done"},{"response_id","r-tv"},{"item",item}});
            nested({{"type","response.completed"},{"response",QJsonObject{{"id","r-tv"}}}});
        }else{
            send({{"type","response.created"},{"response",QJsonObject{{"id","r-tv"}}}});
            send({{"type","response.done"},{"response",QJsonObject{{"id","r-tv"},{"status","completed"},{"output",QJsonArray{item}}}}});
        }
        QTRY_COMPARE(media->source(),QString("iptv"));QTRY_VERIFY(media->video()->visible());QTRY_COMPARE(window->property("selectedApp").toString(),QString("iptv"));QVERIFY(voice->active());
        QTRY_VERIFY(std::any_of(messages.cbegin(),messages.cend(),[](auto r){return QJsonDocument(r).toJson().contains("tv-call")&&QJsonDocument(r).toJson().contains("accepted");}));
        media->stop();QVERIFY(!media->video()->visible());QVERIFY(voice->active());voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void configuredPagesRenderAndRouteModules(){
        screen->wake();media->assistant()->setEnabled(true);auto pages=object("dashboardPages");QVERIFY(pages);QCOMPARE(pages->property("count").toInt(),4);QCOMPARE(pages->property("currentIndex").toInt(),0);QVERIFY(!object("moreAppsPageButton"));QVERIFY(!media->systemStats()->active());
        click("pageButton_room");QTRY_COMPARE(pages->property("currentIndex").toInt(),1);QTRY_VERIFY(!pages->property("transitioning").toBool());QTRY_VERIFY(object("dashboardAssistantVisual")->property("moving").toBool());QVERIFY(media->systemStats()->active());
        media->openAppRequested("chess");QTRY_COMPARE(pages->property("currentIndex").toInt(),2);QTRY_VERIFY(!pages->property("transitioning").toBool());QVERIFY(!object("dashboardAssistantVisual")->property("moving").toBool());QVERIFY(chessGame->active());
        window->resize(1280,800);QTest::qWait(50);click("homePageButton");QTRY_COMPARE(pages->property("currentIndex").toInt(),0);
    }
    void moduleProfiles_data(){
        QTest::addColumn<QStringList>("enabledModules");
        QTest::newRow("core-only")<<QStringList{};
        QTest::newRow("radio-only")<<QStringList{"radio"};
        QTest::newRow("without-news")<<QStringList{"radio","assistant","chess","weather"};
        QTest::newRow("without-chess")<<QStringList{"radio","assistant","news","weather"};
        QTest::newRow("all")<<DeviceConfig::names();
    }
    void moduleProfiles(){
        QFETCH(QStringList,enabledModules);screen->wake();
        auto pages=object("dashboardPages");QVERIFY(pages);
        QCOMPARE(pages->property("count").toInt(),1+int(enabledModules.contains("news"))+int(enabledModules.contains("chess"))+int(enabledModules.contains("notes")));
        for(const auto &name:DeviceConfig::names())QCOMPARE(media->modules().value(name).toBool(),enabledModules.contains(name));
        const auto actions=media->toolRequest({{"action","system.capabilities"}}).value("actions").toArray();
        for(const auto &action:actions)QVERIFY(DeviceConfig::actionEnabled(action.toObject().value("action").toString()));
        if(!enabledModules.contains("cards"))QVERIFY(!media->openApplication("cards"));
        if(!enabledModules.contains("radio"))QVERIFY(!media->toolRequest({{"action","radio.play"},{"id","radio4"}}).value("ok").toBool());
        if(!enabledModules.contains("weather"))QVERIFY(!media->toolRequest({{"action","weather.refresh"}}).value("ok").toBool());
        if(!enabledModules.contains("assistant")){media->assistant()->setEnabled(true);QVERIFY(!media->assistant()->enabled());QVERIFY(!media->assistant()->configured());}
        QCOMPARE(object("moreAppsPageButton")!=nullptr,enabledModules.contains("news"));
        QCOMPARE(object("chessPageButton")!=nullptr,enabledModules.contains("chess"));
        QCOMPARE(object("weatherTile")!=nullptr,enabledModules.contains("weather"));
    }
    void deviceConfigurationChangesLocationAndRejectsInvalidFlags(){
        write("device.json",R"({"weather":{"name":"Example city","latitude":1.2,"longitude":-3.4,"timezone":"UTC"}})");DeviceConfig::reload();
        auto query=QUrlQuery(WeatherClient::forecastUrl());QCOMPARE(query.queryItemValue("latitude"),QString("1.200000"));QCOMPARE(query.queryItemValue("timezone"),QString("UTC"));
        QCOMPARE(weather->location(),QString("Example city"));QVERIFY(DeviceConfig::problem().isEmpty());
        write("device.json",R"({"modules":{"assistant":"false"}})");DeviceConfig::reload();QVERIFY(!DeviceConfig::problem().isEmpty());
        for(const auto &name:DeviceConfig::names())QVERIFY(!DeviceConfig::enabled(name));
        write("device.json","{}");DeviceConfig::reload();
    }
    void dashboardPagesButtonsSwipesAndAppReturn() {
        constexpr int homePage=3,morePage=2,notesPage=1;
        screen->wake();window->resize(1280,800);QTest::qWait(50);
        auto pages=qobject_cast<QQuickItem *>(object("dashboardPages"));QVERIFY(pages);
        auto flickable=pages;
        QCOMPARE(pages->property("currentIndex").toInt(),homePage);
        click("moreAppsPageButton");QTRY_COMPARE(pages->property("currentIndex").toInt(),morePage);
        QCOMPARE(window->property("selectedApp").toString(),QString());
        click("homePageButton");QTRY_COMPARE(pages->property("currentIndex").toInt(),homePage);
        QTest::qWait(400);
        auto *touch=QTest::createTouchDevice();
        auto swipe=[&](bool right){
            const auto from=pages->mapToScene(QPointF(pages->width()*(right?.2:.8),pages->height()*.6)).toPoint();
            const auto to=pages->mapToScene(QPointF(pages->width()*(right?.8:.2),pages->height()*.6)).toPoint();
            auto sequence=QTest::touchEvent(window,touch);
            sequence.press(0,from,window).commit();QTest::qWait(20);
            for(int i=1;i<=12;i++){sequence.move(0,from+(to-from)*i/12,window).commit();QTest::qWait(20);}
            sequence.release(0,to,window).commit();
        };
        swipe(true);QTRY_COMPARE(pages->property("currentIndex").toInt(),morePage);
        QCOMPARE(window->property("selectedApp").toString(),QString());
        QTest::qWait(400);swipe(false);QTRY_COMPARE(pages->property("currentIndex").toInt(),homePage);
        QTRY_VERIFY(!pages->property("transitioning").toBool());
        // Finger left wraps Home -> Chess; finger right wraps Chess -> Home.
        swipe(false);QTRY_COMPARE(pages->property("currentIndex").toInt(),0);
        QTRY_VERIFY(!pages->property("transitioning").toBool());
        swipe(true);QTRY_COMPARE(pages->property("currentIndex").toInt(),homePage);
        QTRY_VERIFY(!pages->property("transitioning").toBool());
        // Complete the ring in both directions without jumping or duplicating pages.
        for(int expected:{0,notesPage,morePage,homePage}){swipe(false);QTRY_COMPARE(pages->property("currentIndex").toInt(),expected);QTRY_VERIFY(!pages->property("transitioning").toBool());}
        for(int expected:{morePage,notesPage,0,homePage}){swipe(true);QTRY_COMPARE(pages->property("currentIndex").toInt(),expected);QTRY_VERIFY(!pages->property("transitioning").toBool());}
        QVERIFY(hackerNews->selected().isEmpty());
        QTRY_VERIFY(!flickable->property("moving").toBool());
        click("radioTile");QCOMPARE(window->property("selectedApp").toString(),QString("radio"));
        click("moreAppsPageButton");QTRY_COMPARE(pages->property("currentIndex").toInt(),morePage);
        QCOMPARE(window->property("selectedApp").toString(),QString());
        window->resize(800,1280);QTest::qWait(50);
        auto selector=qobject_cast<QQuickItem *>(object("dashboardPageSelector"));QVERIFY(selector);
        QVERIFY(qAbs(selector->mapToScene(QPointF(selector->width()/2,0)).x()-window->width()/2.)<1);
        click("homePageButton");QTRY_VERIFY(!pages->property("transitioning").toBool());
        swipe(false);QTRY_COMPARE(pages->property("currentIndex").toInt(),0);QTRY_VERIFY(!pages->property("transitioning").toBool());
        swipe(true);QTRY_COMPARE(pages->property("currentIndex").toInt(),homePage);QTRY_VERIFY(!pages->property("transitioning").toBool());
    }
    void dashboardOrbPausesDuringNavigationAndWhileHidden(){
        screen->wake();media->assistant()->setEnabled(true);window->resize(1280,800);
        auto orb=object("dashboardAssistantVisual"),pages=object("dashboardPages");QVERIFY(orb);QVERIFY(pages);
        QTRY_VERIFY(orb->property("moving").toBool());
        const auto shaderPhase=orb->property("shaderPhase").toDouble(),angle=orb->property("rotation").toDouble();
        QTest::qWait(220);QCOMPARE(orb->property("shaderPhase").toDouble(),shaderPhase);QVERIFY(orb->property("rotation").toDouble()!=angle);
        click("moreAppsPageButton");QTRY_VERIFY(pages->property("transitioning").toBool());
        QVERIFY(!orb->property("moving").toBool());const auto paused=orb->property("phase").toDouble();
        QTest::qWait(80);QCOMPARE(orb->property("phase").toDouble(),paused);
        QTRY_VERIFY(!pages->property("transitioning").toBool());QVERIFY(!orb->property("moving").toBool());
        QTest::qWait(100);QCOMPARE(orb->property("phase").toDouble(),paused);
        click("homePageButton");QTRY_VERIFY(pages->property("transitioning").toBool());QVERIFY(!orb->property("moving").toBool());
        const auto returning=orb->property("phase").toDouble();QTest::qWait(80);QCOMPARE(orb->property("phase").toDouble(),returning);
        QTRY_VERIFY(!pages->property("transitioning").toBool());QTRY_VERIFY(orb->property("phase").toDouble()>returning);
        window->setProperty("selectedApp","weather");QVERIFY(!orb->property("moving").toBool());
        const auto hidden=orb->property("phase").toDouble();QTest::qWait(100);QCOMPARE(orb->property("phase").toDouble(),hidden);
        window->setProperty("selectedApp","");QTRY_VERIFY(orb->property("moving").toBool());
        screen->sleep();QVERIFY(!orb->property("moving").toBool());
    }
    void musicLibraryCompactBrowsing(){
        screen->wake();window->resize(1280,800);media->openAppRequested("music");QTRY_VERIFY(!music->busy());QTRY_COMPARE(music->genres().size(),2);
        auto list=qobject_cast<QQuickItem *>(object("musicLibraryList"));QVERIFY(list);QTRY_COMPARE(list->property("count").toInt(),60);
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);music->setMusicBrowse("all");QTRY_VERIFY(!music->busy());QTRY_COMPARE(list->property("count").toInt(),60);
            QVERIFY(list->height()>(size.width()>size.height()?300:650));
            auto input=qobject_cast<QQuickItem *>(object("musicSearchInput")),reload=qobject_cast<QQuickItem *>(object("musicReloadButton"));QVERIFY(input&&reload);QVERIFY(qAbs(input->mapToScene(QPointF()).y()-reload->mapToScene(QPointF()).y())<5);
            list->setProperty("contentY",list->property("contentHeight").toReal()-list->height()-80);QTRY_COMPARE(list->property("count").toInt(),120);QVERIFY(list->property("contentY").toReal()>100);
            list->setProperty("contentY",list->property("contentHeight").toReal()-list->height()-80);QTRY_COMPARE(list->property("count").toInt(),130);QVERIFY(!music->canNext());
            auto mode=object("musicBrowseMode");QVERIFY(mode);mode->setProperty("currentIndex",7);QVERIFY(QMetaObject::invokeMethod(mode,"activated",Q_ARG(int,7)));QTRY_VERIFY(!music->busy());QCOMPARE(music->section(),QString("byGenre"));QCOMPARE(list->property("count").toInt(),3);QVERIFY(object("musicGenre")->property("visible").toBool());
            click("musicLibraryRow0");QTRY_VERIFY(!music->busy());QVERIFY(music->inAlbum());QCOMPARE(list->property("count").toInt(),2);click("musicBackButton");QTRY_VERIFY(!music->busy());QVERIFY(!music->inAlbum());QCOMPARE(music->section(),QString("byGenre"));
            mode->setProperty("currentIndex",8);QVERIFY(QMetaObject::invokeMethod(mode,"activated",Q_ARG(int,8)));QTRY_VERIFY(!music->busy());QVERIFY(object("musicDecade")->property("visible").toBool());auto decade=object("musicDecade");const int n=(QDate::currentDate().year()/10*10-1990)/10;QVERIFY(n>=0);decade->setProperty("currentIndex",n);QVERIFY(QMetaObject::invokeMethod(decade,"activated",Q_ARG(int,n)));QTRY_VERIFY(!music->busy());QCOMPARE(music->decade(),1990);
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/music-browser-%1.png").arg(size.width())));}
            object("musicSearchInput")->setProperty("text","A search");QVERIFY(QMetaObject::invokeMethod(object("musicSearchInput"),"accepted"));QTRY_VERIFY(!music->busy());QVERIFY(music->searching());QCOMPARE(list->property("count").toInt(),1);QVERIFY(!object("musicSearchInput")->property("activeFocus").toBool());
        }
        media->openAppRequested("home");const int count=musicRequests;QTest::qWait(60);QCOMPARE(musicRequests,count);QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void musicQueueControls(){
        qputenv("THINKSMART_MEDIA_TEST_PLAYER","/usr/bin/true");
        connect(music.get(),&MediaLibrary::playRequested,media.get(),&Controller::playMedia);connect(media.get(),&Controller::advanceRequested,music.get(),&MediaLibrary::advance);connect(media.get(),&Controller::playbackEvent,music.get(),&MediaLibrary::report);
        screen->wake();window->resize(1280,800);media->openAppRequested("music");QTRY_VERIFY(!music->busy());
        QSignalSpy play(music.get(),&MediaLibrary::playRequested);click("musicLibraryRow0");QTRY_VERIFY(!music->busy());QVERIFY(music->inAlbum());
        media->playRadio("radio4",QUrl("http://127.0.0.1:9/radio"),"Fixture radio","Live radio");QCOMPARE(media->source(),QString("radio"));
        click("musicLibraryRow0");QCOMPARE(play.size(),1);QCOMPARE(media->source(),QString("navidrome"));QCOMPARE(media->title(),QString("First track"));
        click("musicLibraryRow1");QCOMPARE(music->queueCount(),2);QCOMPARE(play.size(),1);QCOMPARE(music->queueIndex(),0);
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);click("musicQueueTab");QCOMPARE(object("musicQueueList")->property("count").toInt(),2);click("musicQueuePlay");QCOMPARE(music->queueIndex(),0);QCOMPARE(media->source(),QString("navidrome"));
            const int before=play.size();click("mediaNextButton");QCOMPARE(music->queueIndex(),1);QCOMPARE(play.size(),before+1);click("mediaPreviousButton");QCOMPARE(music->queueIndex(),0);click("musicQueueRow1");QCOMPARE(music->queueIndex(),1);click("musicQueueReplay");QCOMPARE(music->queueIndex(),0);
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/music-queue-%1.png").arg(size.width())));}
        }
        click("musicQueueClear");QCOMPARE(music->queueCount(),0);QCOMPARE(media->state(),QString("stopped"));QCOMPARE(object("musicQueueList")->property("count").toInt(),0);const int count=play.size();click("radioPlayButton");QCOMPARE(play.size(),count);
        click("musicLibraryTab");click("musicQueueAlbum");QCOMPARE(music->queueCount(),2);QCOMPARE(play.size(),count+1);QCOMPARE(music->queueIndex(),0);
        media->stop();click("musicLibraryRow1");QCOMPARE(play.size(),count+2);QCOMPARE(music->queueCount(),3);QCOMPARE(media->source(),QString("navidrome"));media->stop();
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void recentConversationContext_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime-to-live")<<false;QTest::newRow("live-to-realtime")<<true;}
    void recentConversationContext(){
        QFETCH(bool,live);bool currentLive=live;qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("recent-context-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QPointer<QWebSocket> peer;QList<QPointer<QWebSocket>> peers;int sequence=0;
        auto cleanup=qScopeGuard([&](){for(auto p:peers)if(p){p->disconnect(this);delete p.data();}});
        auto send=[&](QJsonObject e){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(e).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();peers.append(peer);const auto socket=peer;
            connect(socket,&QWebSocket::textMessageReceived,this,[&,socket](const QString &text){const auto e=QJsonDocument::fromJson(text.toUtf8()).object();const auto type=e.value("type").toString();
                if(type=="session.update"||type=="session.start"){session=e.value("session").toObject();socket->sendTextMessage(type=="session.start"?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");}
                if(type=="session.close")socket->sendTextMessage("{\"type\":\"session.closed\"}");
            });if(!currentLive)send({{"type","session.created"}});
        });
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setEnabled(true);
        auto begin=[&](bool dictation=false){
            session={};voice->setModel(currentLive?"gpt-live-1.2":"gpt-realtime-2.1-mini");
            QTRY_VERIFY(([&](){if(dictation)voice->startNote();else voice->start();return voice->active();})());QTRY_VERIFY(!session.isEmpty()&&voice->inputLevel()>0);
        };
        auto stop=[&](const QString &reason="user_request"){voice->stop(reason);QTRY_VERIFY(!voice->active());QTest::qWait(90);};
        auto prompt=[&](){return session.value("instructions").toString();};
        auto turn=[&](const QString &request,const QString &answer,bool complete=true){
            const auto id=QString("turn-%1").arg(++sequence);const int start=sequence*5000;
            if(currentLive){
                send({{"type","session.input_transcript.delta"},{"event_id",id+"-u"},{"delta",request},{"start_ms",start},{"end_ms",start+300}});
                send({{"type","session.output_transcript.delta"},{"event_id",id+"-a"},{"delta",answer},{"start_ms",start+400},{"end_ms",start+800}});
            }else {
                send({{"type","input_audio_buffer.committed"},{"item_id",id}});send({{"type","response.created"},{"response",QJsonObject{{"id",id+"-reply"}}}});
                send({{"type","response.output_audio_transcript.delta"},{"response_id",id+"-reply"},{"item_id",id+"-answer"},{"delta",answer}});
                if(complete)send({{"type","response.done"},{"response",QJsonObject{{"id",id+"-reply"},{"status","completed"},{"output",QJsonArray{QJsonObject{{"type","message"},{"role","assistant"},{"content",QJsonArray{QJsonObject{{"type","output_audio"},{"transcript",answer}}}}}}}}}});
                // The final ASR event can arrive after the answer finishes.
                send({{"type","conversation.item.input_audio_transcription.completed"},{"item_id",id},{"transcript",request}});
            }
            QTRY_VERIFY(([&](){const auto rows=voice->transcript();return std::any_of(rows.cbegin(),rows.cend(),[&](auto v){return v.toMap().value("text").toString().contains(answer);});})());
            if(currentLive&&complete)QTest::qWait(950);
        };
        begin();QVERIFY(!prompt().contains("# Recent conversation"));
        if(!currentLive)QCOMPARE(session.value("audio").toObject().value("input").toObject().value("transcription").toObject().value("model").toString(),QString("gpt-transcribe"));
        turn("history-request-zero","history-answer-zero");turn("history-request-one","history-answer-one");turn("history-request-two","history-answer-two");stop();
        currentLive=!currentLive;begin();QVERIFY(prompt().contains("history-request-one"));QVERIFY(prompt().contains("history-answer-two"));QCOMPARE(prompt().count("history-answer-two"),1);QVERIFY(!prompt().contains("history-request-zero"));QVERIFY(prompt().contains("never repeat a previous action"));
        if(currentLive)QVERIFY(session.value("delegation").toObject().value("responses").toObject().value("instructions").toString().contains("history-request-two"));
        turn("overheard-television","unwanted-background-answer");stop("false_activation");begin();QVERIFY(!prompt().contains("overheard-television"));QVERIFY(prompt().contains("history-request-two"));stop();
        begin(true);QVERIFY(voice->noteDictation());QVERIFY(!prompt().contains("# Recent conversation"));
        if(!currentLive)QVERIFY(!session.value("audio").toObject().value("input").toObject().contains("transcription"));
        turn("dictated-content","dictation-acknowledgement");stop("dictation_saved");begin();QVERIFY(!prompt().contains("dictated-content"));QVERIFY(prompt().contains("history-request-two"));
        turn("interrupted-request","partial-answer",false);voice->interrupt();stop();begin();QVERIFY(!prompt().contains("interrupted-request"));
        // Same route used by the voice tool and local native API. Reset must not
        // allow the still-open session to refill history from its old context.
        QVERIFY(media->toolRequest({{"action","memory.reset"},{"confirm",true}}).value("ok").toBool());
        turn("after-reset-same-session","must-not-repopulate");stop();begin();QVERIFY(!prompt().contains("# Recent conversation"));
        turn("before-button-reset","button-reset-answer");stop();QVERIFY(media->resetAssistantMemory().value("ok").toBool());begin();QVERIFY(!prompt().contains("before-button-reset"));stop();
        // Disabling recent context also prevents enabling the extra Realtime ASR.
        QFile config(directory.filePath("voice.json"));QVERIFY(config.open(QIODevice::ReadOnly));auto settings=QJsonDocument::fromJson(config.readAll()).object();config.close();settings.insert("recentContext",false);write("voice.json",QJsonDocument(settings).toJson());QVERIFY(QFile::setPermissions(config.fileName(),QFile::ReadOwner|QFile::WriteOwner));
        currentLive=false;voice->reloadConfiguration();begin();QVERIFY(!prompt().contains("# Recent conversation"));QVERIFY(!session.value("audio").toObject().value("input").toObject().contains("transcription"));stop();voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void memoryVoiceTools_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void memoryVoiceTools(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("memory-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QList<QJsonObject> messages;QPointer<QWebSocket> peer;QList<QPointer<QWebSocket>> peers;
        auto cleanup=qScopeGuard([&](){for(auto p:peers)if(p){p->disconnect(this);delete p.data();}});
        auto send=[&](QJsonObject event){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();peers.append(peer);const auto socket=peer;
            connect(socket,&QWebSocket::textMessageReceived,this,[&,socket](const QString &text){const auto event=QJsonDocument::fromJson(text.toUtf8()).object();messages.append(event);const auto type=event.value("type").toString();
                QJsonObject ack;if(type=="session.update"||type=="session.start"){session=event.value("session").toObject();ack={{"type",live?"session.started":"session.updated"}};}if(type=="session.close")ack={{"type","session.closed"}};
                if(!ack.isEmpty())socket->sendTextMessage(QString::fromUtf8(QJsonDocument(ack).toJson(QJsonDocument::Compact)));
            });if(!live)send({{"type","session.created"}});
        });
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty()&&voice->inputLevel()>0);
        auto owner=[&](){return live?session.value("delegation").toObject().value("responses").toObject():session;};
        QVERIFY(QJsonDocument(owner().value("tools").toArray()).toJson().contains("memory_action"));QVERIFY(owner().value("instructions").toString().contains("8 KiB"));
        auto dispatch=[&](const QString &id,QJsonObject args){const QJsonObject item{{"type","function_call"},{"call_id",id},{"name","memory_action"},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}};
            if(live){auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","memory"},{"event",e}});};nested({{"type","response.created"},{"response",QJsonObject{{"id",id}}}});nested({{"type","response.output_item.done"},{"response_id",id},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id",id}}}});}
            else{send({{"type","response.created"},{"response",QJsonObject{{"id",id}}}});send({{"type","response.done"},{"response",QJsonObject{{"id",id},{"status","completed"},{"output",QJsonArray{item}}}}});}
        };
        auto result=[&](const QString &id){QJsonObject found;for(const auto &event:messages){const auto item=event.value("item").toObject();if(item.value("call_id")==id)found=QJsonDocument::fromJson(item.value("output").toString().toUtf8()).object();}return found;};
        dispatch("save",{{"action","memory.add"},{"id","preferences"},{"text","Prefers fixture folk music."}});QTRY_VERIFY(!result("save").isEmpty());QVERIFY(result("save").value("ok").toBool());
        dispatch("patch",{{"action","memory.patch"},{"id","preferences"},{"old_text","folk"},{"new_text","jazz"}});QTRY_VERIFY(!result("patch").isEmpty());QVERIFY(result("patch").value("ok").toBool());
        QVERIFY(!media->resetAssistantMemory().value("ok").toBool());
        voice->setEnabled(false);QTRY_VERIFY(voice->released());session={};voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty()&&voice->inputLevel()>0);
        QVERIFY(owner().value("instructions").toString().contains("Prefers fixture jazz music."));if(live)QVERIFY(session.value("instructions").toString().contains("Prefers fixture jazz music."));
        dispatch("bad-reset",{{"action","memory.reset"}});QTRY_VERIFY(!result("bad-reset").isEmpty());QVERIFY(!result("bad-reset").value("ok").toBool());
        dispatch("reset",{{"action","memory.reset"},{"confirm",true}});QTRY_VERIFY(!result("reset").isEmpty());QVERIFY(result("reset").value("ok").toBool());QCOMPARE(media->memory()->request({{"action","memory.list"}}).value("count").toInt(),0);
        voice->setEnabled(false);QTRY_VERIFY(voice->released());session={};voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty()&&voice->inputLevel()>0);QVERIFY(!owner().value("instructions").toString().contains("Prefers fixture jazz music."));
        voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void assistantMemoryResetButton(){
        auto save=[&](){return media->memory()->request({{"action","memory.add"},{"text","Fixture preference"}}).value("ok").toBool();};
        QVERIFY(save());screen->wake();window->setProperty("selectedApp","assistant");QTest::qWait(50);click("assistantSettingsButton");
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(50);auto button=object("assistantMemoryResetButton");QVERIFY(button);QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
            auto dialog=object("assistantMemoryResetDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());click("assistantMemoryResetCancel");QCOMPARE(media->memory()->request({{"action","memory.list"}}).value("count").toInt(),1);
            QVERIFY(QMetaObject::invokeMethod(button,"clicked"));QTRY_VERIFY(dialog->property("visible").toBool());click("assistantMemoryResetConfirm");QCOMPARE(media->memory()->request({{"action","memory.list"}}).value("count").toInt(),0);QVERIFY(save());
        }
    }
    void musicVoiceTools_data(){QTest::addColumn<bool>("live");QTest::addColumn<bool>("shared");QTest::newRow("realtime")<<false<<true;QTest::newRow("live")<<true<<true;QTest::newRow("realtime-audio-handoff")<<false<<false;}
    void musicVoiceTools(){
        QFETCH(bool,live);QFETCH(bool,shared);if(shared)qputenv("THINKSMART_SHARED_AUDIO","1");else qunsetenv("THINKSMART_SHARED_AUDIO");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        qputenv("THINKSMART_MEDIA_TEST_PLAYER","/usr/bin/true");connect(music.get(),&MediaLibrary::playRequested,media.get(),&Controller::playMedia);connect(media.get(),&Controller::playbackEvent,music.get(),&MediaLibrary::report);
        QWebSocketServer server("music-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QJsonObject session;QList<QJsonObject> messages;QPointer<QWebSocket> peer;auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject event){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &text){
            const auto event=QJsonDocument::fromJson(text.toUtf8()).object();messages.append(event);const auto type=event.value("type").toString();
            if(type=="session.update"||type=="session.start"){session=event.value("session").toObject();send({{"type",live?"session.started":"session.updated"}});}if(type=="session.close")send({{"type","session.closed"}});
        });if(!live)send({{"type","session.created"}});});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(!session.isEmpty()&&voice->inputLevel()>0);
        const auto owner=live?session.value("delegation").toObject().value("responses").toObject():session;QVERIFY(owner.value("instructions").toString().contains("Navidrome music module"));QVERIFY(QJsonDocument(owner.value("tools").toArray()).toJson().contains("music_action"));
        auto dispatch=[&](const QString &id,QJsonObject args){
            const QJsonObject item{{"type","function_call"},{"call_id",id},{"name","music_action"},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}};
            if(live){auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","music"},{"event",e}});};nested({{"type","response.created"},{"response",QJsonObject{{"id",id}}}});nested({{"type","response.output_item.done"},{"response_id",id},{"item",item}});nested({{"type","response.completed"},{"response",QJsonObject{{"id",id}}}});}
            else {send({{"type","response.created"},{"response",QJsonObject{{"id",id}}}});send({{"type","response.done"},{"response",QJsonObject{{"id",id},{"status","completed"},{"output",QJsonArray{item}}}}});}
        };
        auto result=[&](const QString &id){QJsonObject found;for(const auto &event:messages){const auto item=event.value("item").toObject();if(item.value("call_id")==id)found=QJsonDocument::fromJson(item.value("output").toString().toUtf8()).object();}return found;};
        dispatch("search",{{"action","music.search"},{"search","Fixture artist"}});QTRY_VERIFY(!result("search").isEmpty());QVERIFY(result("search").value("ok").toBool());QCOMPARE(result("search").value("items").toArray().size(),3);QCOMPARE(music->queueCount(),0);
        dispatch("artist",{{"action","music.artist"},{"id","artist-1"}});QTRY_VERIFY(!result("artist").isEmpty());QVERIFY(result("artist").value("ok").toBool());QCOMPARE(result("artist").value("items").toArray().size(),1);
        dispatch("play",{{"action","music.play"},{"id","album-0"},{"type","album"}});QTRY_VERIFY(!result("play").isEmpty());QVERIFY(result("play").value("ok").toBool());
        if(!shared){QVERIFY(result("play").value("queued").toBool());QCOMPARE(music->queueCount(),0);send({{"type","response.created"},{"response",QJsonObject{{"id","ack"}}}});send({{"type","response.done"},{"response",QJsonObject{{"id","ack"},{"status","completed"},{"output",QJsonArray{}}}}});QTRY_COMPARE(music->queueCount(),2);QTRY_VERIFY(!voice->active());voice->setEnabled(false);return;}
        QTRY_COMPARE(music->queueCount(),2);QCOMPARE(media->source(),QString("navidrome"));QVERIFY(voice->active());QVERIFY(!QJsonDocument(result("play")).toJson().contains("fixture-music-key"));
        dispatch("next",{{"action","music.next"}});QTRY_VERIFY(!result("next").isEmpty());QVERIFY(result("next").value("ok").toBool());QCOMPARE(music->queueIndex(),1);
        dispatch("bad",{{"action","music.play"},{"id","invented-id"},{"type","song"}});QTRY_VERIFY(!result("bad").isEmpty());QVERIFY(!result("bad").value("ok").toBool());QCOMPARE(music->queueCount(),2);
        musicDelay=160;const int before=musicRequests;dispatch("late",{{"action","music.play"},{"id","album-0"},{"type","album"}});QTRY_COMPARE(musicRequests,before+1);voice->setEnabled(false);QTest::qWait(210);QCOMPARE(music->queueCount(),2);QCOMPARE(music->queueIndex(),1);QVERIFY(result("late").isEmpty());media->stop();
    }
    void mediaConnectionSettingsEditor(){
        const auto file=directory.filePath("no-media.json");const QJsonObject nav{{"url","http://127.0.0.1:9/"},{"apiKey","fixture-hidden-music-key"},{"allowHttp",true}},jelly{{"url","http://127.0.0.1:9/"},{"accessToken","fixture-hidden-video-key"},{"userId","fixture-user"},{"allowHttp",true}};
        const auto original=QJsonDocument(QJsonObject{{"navidrome",nav},{"jellyfin",jelly}}).toJson();write("no-media.json",original);QFile::setPermissions(file,QFile::ReadOwner|QFile::WriteOwner);
        auto showEditor=[&](const char *button){
            auto scroll=qobject_cast<QQuickItem *>(object("layoutApplicationScroll")->property("contentItem").value<QObject *>());QVERIFY(scroll);auto item=qobject_cast<QQuickItem *>(object(button));QVERIFY(item);
            scroll->setProperty("contentY",qMax(0.,scroll->property("contentY").toReal()+item->mapToItem(scroll,QPointF()).y()-scroll->height()/2));QTest::qWait(50);click(button);
        };
        screen->wake();media->editLayout();QSignalSpy restart(media.get(),&Controller::dashboardRestartRequested);
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(50);showEditor("moduleEdit_navidrome");QTRY_VERIFY(object("layoutSettingsPage")->property("editingMedia").toBool());
            QCOMPARE(object("mediaSecret")->property("text").toString(),QString());QVERIFY(!object("mediaSecret")->property("placeholderText").toString().contains("fixture-hidden"));QCOMPARE(object("mediaSecret")->property("echoMode").toInt(),2);
            object("mediaServerUrl")->setProperty("text","not a server");click("mediaTestConnection");QVERIFY(!music->connectionBusy());QVERIFY(!music->connectionSucceeded());QVERIFY(!object("mediaConnectionMessage")->property("text").toString().isEmpty());
            click("mediaAccountMode");object("mediaUsername")->setProperty("text","new-account");object("mediaSecret")->setProperty("text","new-unsaved-secret");
            auto editor=qobject_cast<QQuickItem *>(object("layoutSettingsPage"));QVERIFY(editor);const auto fullHeight=editor->height();editor->setHeight(fullHeight-280);auto input=qobject_cast<QQuickItem *>(object("mediaSecret"));QVERIFY(input);input->forceActiveFocus();QTest::qWait(60);
            auto fields=qobject_cast<QQuickItem *>(object("mediaConnectionFields"));QVERIFY(fields);const auto position=input->mapToItem(fields,QPointF());QVERIFY(position.y()>=-1);QVERIFY(position.y()+input->height()<=fields->height()+1);editor->setHeight(fullHeight);
            click("mediaSettingsBack");QVERIFY(!object("layoutSettingsPage")->property("editingMedia").toBool());QCOMPARE(object("mediaSecret")->property("text").toString(),QString());QCOMPARE(restart.size(),0);
            showEditor("moduleEdit_jellyfin");QTRY_VERIFY(object("layoutSettingsPage")->property("editingMedia").toBool());QCOMPARE(object("mediaSecret")->property("text").toString(),QString());QVERIFY(object("mediaTokenMode")->property("checked").toBool());
            const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/media-settings-%1.png").arg(size.width())));}
            click("mediaSettingsBack");
        }
        QFile unchanged(file);QVERIFY(unchanged.open(QIODevice::ReadOnly));QCOMPARE(unchanged.readAll(),original);unchanged.close();QCOMPARE(restart.size(),0);
        QTcpServer server;QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server,&QTcpServer::newConnection,this,[&](){while(server.hasPendingConnections()){
            auto socket=server.nextPendingConnection();connect(socket,&QTcpSocket::disconnected,socket,&QObject::deleteLater);
            connect(socket,&QTcpSocket::readyRead,socket,[socket](){const auto bytes=socket->property("input").toByteArray()+socket->readAll();socket->setProperty("input",bytes);if(!bytes.contains("\r\n\r\n"))return;
                const QByteArray body=R"({"subsonic-response":{"status":"ok","albumList2":{"album":[]}}})";
                socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+QByteArray::number(body.size())+"\r\n\r\n"+body);socket->disconnectFromHost();});
        }});
        showEditor("moduleEdit_navidrome");object("mediaServerUrl")->setProperty("text",QString("http://127.0.0.1:%1/").arg(server.serverPort()));click("mediaAccountMode");object("mediaUsername")->setProperty("text","fixture-user");object("mediaSecret")->setProperty("text","fixture-password");click("mediaSaveConnection");QTRY_COMPARE(restart.size(),1);QVERIFY(music->connectionSucceeded());
        QFile updated(file);QVERIFY(updated.open(QIODevice::ReadOnly));const auto all=QJsonDocument::fromJson(updated.readAll()).object();QCOMPARE(all.value("jellyfin").toObject(),jelly);QCOMPARE(all.value("navidrome").toObject().value("username").toString(),QString("fixture-user"));
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void newsColumnSettingsEditor(){
        screen->wake();window->resize(1280,800);media->editLayout();click("moduleEdit_news");QTRY_VERIFY(object("layoutSettingsPage")->property("editingNews").toBool());
        const auto defaults=QStringList{"WORLD_FINANCE","HN"};QCOMPARE(media->newsSettings()->columns(),defaults);
        click("newsOneColumn");click("newsSettingsCancel");QCOMPARE(media->newsSettings()->columns(),defaults);QVERIFY(!QFile::exists(NewsSettings::path()));
        click("moduleEdit_news");click("newsOneColumn");
        auto choice=object("newsColumnSource0");QVERIFY(choice);const auto sources=media->newsSettings()->sources();int bbc=-1;for(int i=0;i<sources.size();i++)if(sources[i].toMap().value("id")=="BBC_WORLD")bbc=i;QVERIFY(bbc>=0);
        choice->setProperty("currentIndex",bbc);QVERIFY(QMetaObject::invokeMethod(choice,"activated",Q_ARG(int,bbc)));click("newsSettingsSave");QCOMPARE(media->newsSettings()->columns(),(QStringList{"BBC_WORLD"}));QVERIFY(QFile::exists(NewsSettings::path()));QVERIFY(!hackerNews->selectedFeed());
        click("layoutCancel");media->openAppRequested("news");QTest::qWait(300);QVERIFY(object("headlinesPanel"));QVERIFY(!object("hackerNewsPanel"));
        QVERIFY(media->newsSettings()->saveColumns({"BBC_WORLD","HN"}));QTest::qWait(40);QVERIFY(object("hackerNewsPanel"));
        media->editLayout();click("moduleEdit_news");
        const auto capture=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");for(const auto &size:{QSize(1280,800),QSize(800,1280)}){window->resize(size);QTest::qWait(100);if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/news-settings-%1.png").arg(size.width())));}}
        click("newsSettingsDefaults");click("newsSettingsSave");QCOMPARE(media->newsSettings()->columns(),defaults);click("layoutCancel");
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void newsPanelsReaderAndReplies(){
        screen->wake();window->resize(1280,800);media->openAppRequested("news");QTest::qWait(400);
        auto left=qobject_cast<QQuickItem *>(object("headlinesPanel"));auto right=qobject_cast<QQuickItem *>(object("hackerNewsPanel"));QVERIFY(left);QVERIFY(right);
        QVERIFY(qAbs(left->y()-right->y())<1);QVERIFY(right->x()>left->x()+left->width());
        // A vertical news scroll must not turn the horizontal page ring.
        auto list=qobject_cast<QQuickItem *>(object("headlineList"));QVERIFY(list);
        auto *touch=QTest::createTouchDevice();auto sequence=QTest::touchEvent(window,touch);
        const auto from=list->mapToScene(QPointF(list->width()*.5,list->height()*.8)).toPoint();
        const auto to=list->mapToScene(QPointF(list->width()*.5,list->height()*.2)).toPoint();
        sequence.press(0,from,window).commit();QTest::qWait(20);
        for(int i=1;i<=10;i++){sequence.move(0,from+(to-from)*i/10,window).commit();QTest::qWait(20);}
        sequence.release(0,to,window).commit();
        QCOMPARE(object("dashboardPages")->property("currentIndex").toInt(),media->dashboardPages().indexOf("news"));QTRY_VERIFY(list->property("contentY").toDouble()>0);
        QTRY_VERIFY(!list->property("moving").toBool());list->setProperty("contentY",0);QCoreApplication::processEvents();
        click("headlineRow0");QCOMPARE(object("newsPage")->property("readingArticle").toBool(),true);
        click("headlinesBackButton");QCOMPARE(object("newsPage")->property("readingArticle").toBool(),false);
        click("hnStoryRow0");QCOMPARE(hackerNews->selected().value("id").toString(),QString("101"));QCOMPARE(hackerNews->comments()->rowCount(),1);
        click("hnReplies201");QCOMPARE(hackerNews->comments()->rowCount(),2);
        click("hnBackButton");QVERIFY(hackerNews->selected().isEmpty());
        window->resize(800,1280);QTest::qWait(350);QVERIFY(qAbs(left->x()-right->x())<1);QVERIFY(right->y()>left->y()+left->height());
        media->openAppRequested("home");QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),3);
    }
    void chessBoardMovesUndoAndTheme(){
        screen->wake();window->resize(1280,800);click("chessPageButton");QTest::qWait(400);
        QCOMPARE(object("dashboardPages")->property("currentIndex").toInt(),0);QVERIFY(chessGame->active());
        click("chessSquare_e2");click("chessSquare_e4");QTRY_COMPARE(chessGame->moveCount(),2);QVERIFY(chessGame->error().isEmpty());
        click("chessUndoButton");QCOMPARE(chessGame->moveCount(),0);
        media->setTheme("autumn");QCoreApplication::processEvents();media->setTheme("tide");QCoreApplication::processEvents();
        window->resize(800,1280);QTest::qWait(350);auto square=qobject_cast<QQuickItem *>(object("chessSquare_e2"));QVERIFY(square);QVERIFY(square->width()>60);
        click("homePageButton");QVERIFY(!chessGame->active());QTRY_COMPARE(object("dashboardPages")->property("currentIndex").toInt(),3);
    }
    void chessSideSwitchRatingAndBlackBoardInput(){
        screen->wake();window->resize(1280,800);click("chessPageButton");QTest::qWait(400);
        click("chessSwitchSidesButton");QTRY_COMPARE(chessGame->moveCount(),1);QVERIFY(!chessGame->playerWhite());QVERIFY(chessGame->error().isEmpty());
        auto blackKing=qobject_cast<QQuickItem *>(object("chessSquare_e8"));auto whiteKing=qobject_cast<QQuickItem *>(object("chessSquare_e1"));QVERIFY(blackKing);QVERIFY(whiteKing);QVERIFY(blackKing->y()>whiteKing->y());
        click("chessRatingUpButton");QCOMPARE(chessGame->rating(),1300);click("chessRatingDownButton");QCOMPARE(chessGame->rating(),1200);
        chessGame->setRating(2400);QVERIFY(!object("chessRatingUpButton")->property("enabled").toBool());click("chessRatingDownButton");QCOMPARE(chessGame->rating(),2300);click("chessRatingUpButton");QCOMPARE(chessGame->rating(),2400);chessGame->setRating(1200);
        click("chessSquare_e7");click("chessSquare_e5");QTRY_COMPARE(chessGame->moveCount(),3);QVERIFY(chessGame->error().isEmpty());click("chessUndoButton");QCOMPARE(chessGame->moveCount(),1);
        window->resize(800,1280);QTest::qWait(350);auto button=qobject_cast<QQuickItem *>(object("chessSwitchSidesButton"));auto page=qobject_cast<QQuickItem *>(object("chessPage"));QVERIFY(button);QVERIFY(page);QVERIFY(button->mapToScene(QPointF(0,button->height())).y()<page->mapToScene(QPointF(0,page->height())).y());
    }
    void menuSettingsAndTimerSave() {
        screen->wake();click("powerButton");QTRY_VERIFY(object("powerSheet")->property("visible").toBool());
        click("displaySettingsButton");QTRY_VERIFY(object("settingsSheet")->property("visible").toBool());
        const auto originalTheme=media->themeName();click("themeButton");const auto chosenTheme=media->themeName();QVERIFY(chosenTheme!=originalTheme);
        QVERIFY(object("dimChoice")->setProperty("currentIndex",3));
        QVERIFY(object("offChoice")->setProperty("currentIndex",6));
        click("settingsSaveButton");QTRY_VERIFY(!object("settingsSheet")->property("visible").toBool());
        QCOMPARE(screen->dimSeconds(),120);QCOMPARE(screen->sleepSeconds(),600);
        QCOMPARE(media->themeName(),chosenTheme);
        window->resize(1280,800);click("powerButton");click("displaySettingsButton");
        QTRY_VERIFY(object("settingsSheet")->property("visible").toBool());
        click("themeButton");QVERIFY(media->themeName()!=chosenTheme);
        click("settingsCancelButton");QTRY_VERIFY(!object("settingsSheet")->property("visible").toBool());
        QCOMPARE(media->themeName(),chosenTheme);
    }
    void wifiDialogKeyboardAndSavedPreferences(){
        if(!media->virtualKeyboardEnabled())QSKIP("Run the isolated Wi-Fi keyboard test to avoid Qt input-context state crossing QML engines.");
        screen->wake();window->resize(800,1280);click("powerButton");click("wifiSettingsButton");
        QTRY_VERIFY(object("wifiDialog")->property("visible").toBool());QTRY_COMPARE(media->wifi()->networks().size(),1);
        QTRY_VERIFY(!media->wifi()->busy());click("wifiSelect0");
        auto password=qobject_cast<QQuickItem *>(object("wifiPasswordInput"));QVERIFY(password);QVERIFY(password->isVisible());
        click("wifiPasswordInput");QTRY_VERIFY(object("virtualKeyboard")->property("visible").toBool());
        QTRY_VERIFY(object("virtualKey_a"));click("virtualKey_a");QTRY_COMPARE(password->property("text").toString(),QString("a"));
        click("virtualShiftKey");QTRY_VERIFY(object("virtualKey_A"));click("virtualKey_A");QTRY_COMPARE(password->property("text").toString(),QString("aA"));
        click("virtualBackspaceKey");QTRY_COMPARE(password->property("text").toString(),QString("a"));
        click("virtualSymbolKey");QTRY_VERIFY(object("virtualKey_1"));click("virtualKey_1");QTRY_COMPARE(password->property("text").toString(),QString("a1"));
        const auto preview=qEnvironmentVariable("THINKSMART_WIFI_PREVIEW_DIR");
        if(!preview.isEmpty()){QVERIFY(QDir().mkpath(preview));QVERIFY(window->grabWindow().save(preview+"/wifi-keyboard-portrait.png"));}
        QVERIFY(password->property("inputMethodHints").toInt()&Qt::ImhNoPredictiveText);QCOMPARE(password->property("echoMode").toInt(),2);
        window->resize(1280,800);QTest::qWait(150);
        auto keyboard=qobject_cast<QQuickItem *>(object("virtualKeyboard"));QVERIFY(keyboard);
        QVERIFY(password->mapToScene(QPointF(0,password->height())).y()<=keyboard->mapToScene(QPointF(0,0)).y());
        if(!preview.isEmpty())QVERIFY(window->grabWindow().save(preview+"/wifi-keyboard-landscape.png"));
        click("wifiRevealPassword");QCOMPARE(password->property("echoMode").toInt(),0);
        password->setProperty("text","fixture-password");QTRY_VERIFY(!media->wifi()->busy());click("wifiConnectButton");
        QTRY_VERIFY(std::any_of(wifiRequests.cbegin(),wifiRequests.cend(),[](auto r){return r.value("action")=="connect"&&r.value("password")=="fixture-password";}));
        QTRY_VERIFY(password->property("text").toString().isEmpty());QTRY_VERIFY(!keyboard->isVisible());
        QTRY_COMPARE(object("wifiDialog")->property("view").toString(),QString("available"));QTRY_VERIFY(!media->wifi()->busy());
        click("wifiSavedTab");QTRY_VERIFY(!media->wifi()->busy());click("wifiSelect0");
        object("wifiPriority")->setProperty("value",10);object("wifiAutoconnect")->setProperty("checked",false);
        click("wifiSavePreferences");QTRY_VERIFY(std::any_of(wifiRequests.cbegin(),wifiRequests.cend(),[](auto r){return r.value("action")=="preferences"&&r.value("priority")==10&&!r.value("autoconnect").toBool();}));
        QTRY_VERIFY(!media->wifi()->busy());click("wifiHiddenButton");QTRY_VERIFY(object("wifiSsidInput")->property("activeFocus").toBool());
        QTRY_VERIFY(keyboard->isVisible());object("wifiSsidInput")->setProperty("text","Hidden fixture");
        object("wifiSecurityChoice")->setProperty("currentIndex",1);QTRY_VERIFY(!media->wifi()->busy());click("wifiConnectButton");
        QTRY_VERIFY(std::any_of(wifiRequests.cbegin(),wifiRequests.cend(),[](auto r){return r.value("action")=="connect"&&r.value("hidden").toBool()&&r.value("ssid")=="Hidden fixture"&&r.value("security")=="open";}));
        QTRY_VERIFY(!media->wifi()->busy());
        click("wifiCloseButton");QVERIFY(!media->wifi()->active());
        const auto count=wifiRequests.size();QTest::qWait(200);QCOMPARE(wifiRequests.size(),count);
        media->editLayout();media->layoutEditor()->addPage();object("layoutSettingsPage")->setProperty("selected",4);
        click("layoutPageName");QTRY_VERIFY(keyboard->isVisible());
        auto pageName=qobject_cast<QQuickItem *>(object("layoutPageName"));QVERIFY(pageName);
        QVERIFY(pageName->mapToScene(QPointF(0,pageName->height())).y()<=keyboard->mapToScene(QPointF(0,0)).y());
        const int oldLength=pageName->property("text").toString().size();
        if(!object("virtualKey_a"))click("virtualSymbolKey");QTRY_VERIFY(object("virtualKey_a"));click("virtualKey_a");QTRY_COMPARE(pageName->property("text").toString().size(),oldLength+1);
        click("layoutCancel");QTRY_VERIFY(!keyboard->isVisible());QVERIFY(!QFile::exists(DashboardConfig::path()));
        media->openAppRequested("iptv");
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(80);click("iptvSearch");QTRY_VERIFY(keyboard->isVisible());
            object("iptvSearch")->setProperty("text","World News");QTRY_COMPARE(object("iptvChannels")->property("count").toInt(),1);
            click("virtualEnterKey");QTRY_VERIFY(!keyboard->isVisible());QVERIFY(!object("iptvSearch")->property("activeFocus").toBool());
            auto channels=qobject_cast<QQuickItem *>(object("iptvChannels"));QVERIFY(channels);QTRY_VERIFY(channels->height()>window->height()*0.65);
        }

    }
    void shutdownRequiresConfirmationAndUsesHalt() {
        screen->wake();click("powerButton");QTRY_VERIFY(object("powerSheet")->property("visible").toBool());
        click("shutdownMenuButton");QTRY_VERIFY(object("confirmSheet")->property("visible").toBool());
        QVERIFY(action().isEmpty());click("confirmCancelButton");QVERIFY(!screen->powerPending());QVERIFY(action().isEmpty());
        click("powerButton");QTRY_VERIFY(object("powerSheet")->property("visible").toBool());
        click("shutdownMenuButton");QTRY_VERIFY(object("confirmSheet")->property("visible").toBool());
        click("confirmPowerButton");QVERIFY(screen->powerPending());QTRY_COMPARE(action(),QByteArray("halt\n"));
    }
    void weatherIconsLocationAndSolarLayout(){
        const auto now=QDateTime::currentSecsSinceEpoch();QJsonArray hours,codes,daylight,temperatures,days,rise,set;
        for(int i=0;i<13;i++){hours.append(now+i*3600);codes.append(i==0?0:i==1?61:i==2?71:3);daylight.append(i<3?0:1);temperatures.append(12-i/3);}
        for(int i=0;i<5;i++){
            const auto day=now-now%86400+i*86400;
            days.append(day);
            rise.append(day+8*3600+3*60);
            set.append(day+16*3600+35*60);
        }
        const auto fixture=WeatherClient::normalize({{"current",QJsonObject{{"time",now},{"temperature_2m",12},{"apparent_temperature",10},{"relative_humidity_2m",70},{"wind_speed_10m",8},{"wind_gusts_10m",14},{"weather_code",3},{"is_day",1}}},{"hourly",QJsonObject{{"time",hours},{"temperature_2m",temperatures},{"weather_code",codes},{"is_day",daylight}}},{"daily",QJsonObject{{"time",days},{"weather_code",QJsonArray{3,61,2,0,95}},{"temperature_2m_max",QJsonArray{12,13,14,12,11}},{"temperature_2m_min",QJsonArray{7,8,7,6,5}},{"sunrise",rise},{"sunset",set}}}},now);
        const auto cacheDir=QStandardPaths::writableLocation(QStandardPaths::CacheLocation);QDir().mkpath(cacheDir);QFile cache(cacheDir+"/weather-"+DeviceConfig::weatherKey()+".json");const auto removeCache=qScopeGuard([&cache](){QFile::remove(cache.fileName());});QVERIFY(cache.open(QIODevice::WriteOnly));cache.write(QJsonDocument(fixture).toJson());cache.close();QVERIFY(weather->resetLocation());
        QCOMPARE(weather->hourly().size(),12);QCOMPARE(weather->daily().size(),5);
        screen->wake();window->setProperty("selectedApp","weather");QTest::qWait(50);
        auto icon=object("weatherExpandedIcon");QVERIFY(icon);QCOMPARE(object("weatherHourIcon0")->property("kind").toString(),QString("rain"));QCOMPARE(object("weatherDayIcon0")->property("kind").toString(),QString("cloud"));
        const QList<QPair<int,QString>> cases{{0,"sun"},{2,"partly"},{3,"cloud"},{45,"fog"},{61,"rain"},{71,"snow"},{95,"thunder"},{-1,"unknown"}};
        for(const auto &row:cases){icon->setProperty("weatherCode",row.first);QCOMPARE(icon->property("kind").toString(),row.second);}
        icon->setProperty("weatherCode",0);icon->setProperty("isDay",0);QCOMPARE(icon->property("kind").toString(),QString("moon"));
        icon->setProperty("weatherCode",2);QCOMPARE(icon->property("kind").toString(),QString("partly-night"));icon->setProperty("weatherCode",3);icon->setProperty("isDay",1);
        for(const auto &size:{QSize(1280,800),QSize(800,1280)}){
            window->resize(size);QTest::qWait(70);QVERIFY(qobject_cast<QQuickItem *>(icon)->width()>=100);
            QVERIFY(object("weatherSunrise"));QVERIFY(object("weatherSunset"));
            const auto capture=qEnvironmentVariable("THINKSMART_WEATHER_SCREENSHOTS");if(!capture.isEmpty()){QDir().mkpath(capture);QVERIFY(window->grabWindow().save(capture+QString("/weather-%1.png").arg(size.width())));}
            click("weatherLocationButton");QTRY_VERIFY(object("weatherLocationDialog")->property("opened").toBool());
            object("weatherLocationQuery")->setProperty("text","G");QVERIFY(QMetaObject::invokeMethod(object("weatherLocationQuery"),"accepted"));QVERIFY(!weather->searching());QVERIFY(!weather->searchProblem().isEmpty());
            QMetaObject::invokeMethod(object("weatherLocationDialog"),"close");
            window->setProperty("selectedApp",QString());QTest::qWait(100);
            const auto tile=qobject_cast<QQuickItem *>(object("weatherTile")),strip=qobject_cast<QQuickItem *>(object("weatherHourStrip"));QVERIFY(tile);QVERIFY(strip);QVERIFY(strip->mapToItem(tile,QPointF(0,strip->height())).y()<=tile->height()-40);
            const auto temperature=qobject_cast<QQuickItem *>(object("weatherTemperature")),currentIcon=qobject_cast<QQuickItem *>(object("weatherCurrentIcon"));QVERIFY(temperature);QVERIFY(currentIcon);QVERIFY(currentIcon->x()-(temperature->x()+temperature->width())<12);
            if(!capture.isEmpty())QVERIFY(window->grabWindow().save(capture+QString("/weather-home-%1.png").arg(size.width())));
            window->setProperty("selectedApp","weather");
        }
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join("\n")));
    }
    void jsonToolsExposeCatalogAndStampedData() {
        auto stations=media->toolRequest({{"action","radio.list"},{"genre","folk"}});
        QVERIFY(stations.value("ok").toBool());QVERIFY(stations.value("stations").toArray().size()>=2);
        for(const auto &value:stations.value("stations").toArray()){
            const auto row=value.toObject();QVERIFY(!row.contains("url"));QVERIFY(row.value("genres").toArray().contains("folk"));
        }
        auto invalid=media->toolRequest({{"action","radio.play"},{"id","https://arbitrary.invalid/stream"}});
        QVERIFY(!invalid.value("ok").toBool());QCOMPARE(media->state(),QString("stopped"));
        auto weatherResult=media->toolRequest({{"action","weather.get"},{"requestId","forecast-1"}});
        QVERIFY(weatherResult.value("ok").toBool());QCOMPARE(weatherResult.value("requestId").toString(),QString("forecast-1"));
        QVERIFY(weatherResult.value("weather").toObject().value("stale").toBool());
        auto battery=media->toolRequest({{"action","battery.get"}}).value("battery").toObject();
        QVERIFY(!battery.value("available").toBool());
        const auto soc=battery.value("metrics").toObject().value("soc").toObject();
        QVERIFY(!soc.value("available").toBool());QVERIFY(soc.value("value").isNull());QCOMPARE(soc.value("unit").toString(),QString("%"));
        QVERIFY(!media->toolRequest({{"action","media.volume"},{"percent",101}}).value("ok").toBool());
        window->setProperty("selectedApp","radio");QCoreApplication::processEvents();
        window->setProperty("selectedApp","weather");QCoreApplication::processEvents();
    }
    void audioCaptureStopsOnPageExitAndScreenSleep(){
        screen->wake();window->setProperty("selectedApp","assistant");QTest::qWait(70);
        click("assistantSettingsButton");QTest::qWait(30);click("assistantAudioTestButton");QTest::qWait(30);click("audioLabStartButton");QTRY_VERIFY2(!media->audioLab()->levels().isEmpty(),qPrintable(media->audioLab()->status()+" "+media->audioLab()->problem()));
        QCOMPARE(media->audioLab()->levels().value("rawDbfs").toInt(),-25);
        QVERIFY(media->audioLab()->running());QCOMPARE(media->state(),QString("stopped"));
        click("assistantBackButton");QTRY_VERIFY(!media->audioLab()->running());
        QFile report(media->audioLab()->reportPath());QVERIFY(report.open(QIODevice::ReadOnly));
        const auto saved=QJsonDocument::fromJson(report.readAll()).object();
        QCOMPARE(saved.value("levels").toArray().size(),1);
        QCOMPARE(saved.value("summary").toObject().value("meanClippedPercent").toDouble(),0.0);
        QVERIFY(!saved.contains("audio"));QVERIFY(!(report.permissions()&QFile::ReadOther));
        window->setProperty("selectedApp","assistant");QTest::qWait(70);
        click("assistantSettingsButton");QTest::qWait(30);click("assistantAudioTestButton");QTest::qWait(30);click("audioLabStartButton");QTRY_VERIFY(!media->audioLab()->levels().isEmpty());
        screen->sleep();QTRY_VERIFY(!media->audioLab()->running());
    }
    void assistantSettingsSaveEnableAndVoice(){
        screen->wake();window->setProperty("selectedApp","assistant");QTest::qWait(50);
        QVERIFY(!media->assistant()->enabled());click("assistantEnableSwitch");QVERIFY(media->assistant()->enabled());
        QVERIFY(!media->assistant()->active());click("assistantSettingsButton");QTest::qWait(30);
        QVERIFY(!qobject_cast<QQuickItem *>(object("assistantEnableSwitch"))->isVisible());
        auto choice=object("assistantVoiceChoice");QVERIFY(choice);choice->setProperty("currentIndex",1);QVERIFY(QMetaObject::invokeMethod(choice,"activated",Q_ARG(int,1)));
        QCOMPARE(media->assistant()->voice(),QString("cedar"));QCOMPARE(QSettings().value("assistant/voices/gpt-realtime-2.1-mini").toString(),QString("cedar"));
        auto model=object("assistantModelChoice");QVERIFY(model);
        QCOMPARE(media->assistant()->model(),QString("gpt-realtime-2.1-mini"));
        model->setProperty("currentIndex",1);QVERIFY(QMetaObject::invokeMethod(model,"activated",Q_ARG(int,1)));
        QCOMPARE(media->assistant()->model(),QString("gpt-realtime-2.1"));QCOMPARE(QSettings().value("assistant/model").toString(),QString("gpt-realtime-2.1"));
        media->assistant()->reloadConfiguration();QCOMPARE(media->assistant()->model(),QString("gpt-realtime-2.1"));QCOMPARE(model->property("currentIndex").toInt(),1);
        media->assistant()->setModel("not-a-configured-model");QCOMPARE(media->assistant()->model(),QString("gpt-realtime-2.1"));
        auto profile=object("assistantPersonalityChoice");QVERIFY(profile);profile->setProperty("currentIndex",0);QVERIFY(QMetaObject::invokeMethod(profile,"activated",Q_ARG(int,0)));
        QCOMPARE(media->assistant()->personality(),QString("brief"));QCOMPARE(QSettings().value("assistant/personality").toString(),QString("brief"));
        QCOMPARE(QSettings().value("assistant/enabled").toBool(),true);QVERIFY(!media->assistant()->active());
        click("voiceBackButton");QCOMPARE(window->property("selectedApp").toString(),QString("assistant"));
        QVERIFY(qobject_cast<QQuickItem *>(object("assistantEnableSwitch"))->isVisible());
        click("assistantEnableSwitch");QVERIFY(!media->assistant()->enabled());QTRY_VERIFY(media->assistant()->released());
        click("voiceBackButton");QCOMPARE(window->property("selectedApp").toString(),QString());
    }
    void voiceChoicesPersistPerModelAndMigrate(){
        auto voice=media->assistant();QSettings settings;
        settings.setValue("assistant/voice","shimmer");voice->reloadConfiguration();
        QCOMPARE(voice->voice(),QString("shimmer"));QVERIFY(!settings.contains("assistant/voice"));
        QCOMPARE(settings.value("assistant/voices/gpt-realtime-2.1-mini").toString(),QString("shimmer"));
        voice->setModel("gpt-realtime-2.1");QCOMPARE(voice->voice(),QString("marin"));voice->setVoice("cedar");
        voice->setModel("gpt-live-1.2");QCOMPARE(voice->voice(),QString("marin"));QVERIFY(!voice->voices().contains("shida"));voice->setVoice("willow");
        voice->setModel("gpt-realtime-2.1-mini");QCOMPARE(voice->voice(),QString("shimmer"));
        voice->setModel("gpt-realtime-2.1");QCOMPARE(voice->voice(),QString("cedar"));
        voice->setModel("gpt-live-1.2");voice->reloadConfiguration();QCOMPARE(voice->voice(),QString("willow"));
        {VoiceAssistant restored(media.get(),screen.get());QCOMPARE(restored.model(),QString("gpt-live-1.2"));QCOMPARE(restored.voice(),QString("willow"));}
        // A stale global choice cannot overwrite an existing model preference.
        settings.setValue("assistant/voice","ash");voice->reloadConfiguration();QCOMPARE(voice->voice(),QString("willow"));QVERIFY(!settings.contains("assistant/voice"));
        // Live-only and unrelated TTS voices must not leak into Realtime choices.
        voice->setVoice("fable");QCOMPARE(voice->voice(),QString("willow"));
        settings.setValue("assistant/voices/gpt-realtime-2.1-mini","willow");
        voice->setModel("gpt-realtime-2.1-mini");QCOMPARE(voice->voice(),QString("marin"));
        voice->setModel("gpt-live-1.2");QCOMPARE(voice->voice(),QString("willow"));
    }
    void voicePreviewsAreLocalReplaceAndReleaseAudio(){
        qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});auto voice=media->assistant();
        auto log=[&](){QFile file(directory.filePath("preview.log"));return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray();};
        screen->wake();window->setProperty("selectedApp","assistant");QTest::qWait(40);click("assistantSettingsButton");
        QVERIFY(!voice->enabled());QVERIFY(voice->previewAvailable());
        auto choice=object("assistantVoiceChoice");QVERIFY(choice);
        choice->setProperty("currentIndex",1);QVERIFY(QMetaObject::invokeMethod(choice,"activated",Q_ARG(int,1)));
        QTRY_VERIFY(voice->previewPlaying()&&log().contains("cedar.wav"));
        QVERIFY(!voice->active());QVERIFY(!voice->snapshot().value("microphoneOpen").toBool());
        QVERIFY(voice->snapshot().value("mediaDucked").toBool());QVERIFY(log().contains("--audio-device=alsa/thinksmart_voice"));
        // A rapid change replaces the pending sample; only the latest is played.
        voice->setModel("gpt-live-1.2");voice->setVoice("willow");voice->previewVoice();voice->previewVoice();
        QTRY_VERIFY(voice->previewPlaying()&&log().contains("willow.wav"));
        click("assistantVoicePreviewButton");QTRY_VERIFY(!voice->previewPlaying());QVERIFY(!voice->snapshot().value("mediaDucked").toBool());
        voice->previewVoice();QTRY_VERIFY(voice->previewPlaying());click("assistantSettingsButton");QTRY_VERIFY(!voice->previewPlaying());
        voice->previewVoice();QTRY_VERIFY(voice->previewPlaying());screen->sleep();QTRY_VERIFY(!voice->previewPlaying());
        screen->wake();voice->setVoice("echo");QVERIFY(voice->previewAvailable());voice->setVoice("shimmer");QVERIFY(voice->previewAvailable());
        voice->setVoice("ash");QVERIFY(!voice->previewAvailable());voice->previewVoice();
        QVERIFY(!voice->previewPlaying());QVERIFY(voice->previewProblem().contains("No saved preview"));
        voice->setVoice("willow");qputenv("THINKSMART_VOICE_PREVIEW_PLAYER",directory.filePath("missing-player").toUtf8());
        voice->previewVoice();QTRY_VERIFY(!voice->previewPlaying()&&!voice->previewProblem().isEmpty());
        QVERIFY(!voice->snapshot().value("mediaDucked").toBool());QVERIFY(voice->problem().isEmpty());
        qputenv("THINKSMART_VOICE_PREVIEW_PLAYER","/usr/bin/true");voice->previewVoice();
        QTRY_VERIFY(!voice->previewPlaying());QVERIFY(voice->previewProblem().isEmpty());
        QVERIFY(!voice->snapshot().value("mediaDucked").toBool());QVERIFY(!voice->active());
    }
    void wakeSensitivityAndActivationSound(){
        qputenv("THINKSMART_SHARED_AUDIO","1");
        auto restore=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        write("assistant/wakeword.json",R"({"word":"Sheila","threshold":0.97,"score":2.0,"trailingBlanks":2,"extra":"preserved"})");
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->reloadConfiguration();
        QCOMPARE(voice->wakeThreshold(),.97);QVERIFY(!voice->wakeThresholdOverridden());
        QCOMPARE(voice->wakeSensitivity(),50.);
        for(double sensitivity:{0.,25.,50.,75.,100.}){
            voice->setWakeSensitivity(sensitivity);QVERIFY(std::abs(voice->wakeSensitivity()-sensitivity)<.000001);
            QVERIFY(voice->wakeThreshold()>=.94&&voice->wakeThreshold()<=.995);
        }
        voice->setWakeSensitivity(0);QCOMPARE(voice->wakeThreshold(),.995);
        voice->setWakeSensitivity(100);QCOMPARE(voice->wakeThreshold(),.94);
        voice->setWakeSensitivity(50);QCOMPARE(voice->wakeThreshold(),.97);
        voice->setWakeSensitivity(-1);voice->setWakeSensitivity(101);QCOMPARE(voice->wakeSensitivity(),50.);
        voice->resetWakeThreshold();QVERIFY(!voice->wakeThresholdOverridden());
        voice->setWakeThreshold(.985);QCOMPARE(voice->wakeThreshold(),.985);QVERIFY(voice->wakeThresholdOverridden());
        voice->setWakeThreshold(std::nan(""));voice->setWakeThreshold(1);QCOMPARE(voice->wakeThreshold(),.985);
        {WakeWord restored;QCOMPARE(restored.threshold(),.985);}
        voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        auto arguments=[&](){QFile f(directory.filePath("wake-arguments.json"));if(!f.open(QIODevice::ReadOnly))return QStringList{};QStringList result;for(const auto &v:QJsonDocument::fromJson(f.readAll()).array())result<<v.toString();return result;};
        QTRY_VERIFY(arguments().contains("0.985"));
        voice->setWakeThreshold(.98);QTRY_VERIFY(arguments().contains("0.98"));QTRY_VERIFY(voice->wakeListening());
        QFile file(directory.filePath("assistant/wakeword.json"));QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(file.readAll().contains("preserved"));file.close();
        voice->resetWakeThreshold();QCOMPARE(voice->wakeThreshold(),.97);QVERIFY(!voice->wakeThresholdOverridden());
        QTRY_VERIFY(arguments().contains("0.97"));QTRY_VERIFY(voice->wakeListening());
        window->setProperty("selectedApp","assistant");click("assistantSettingsButton");
        QVERIFY(object("wakeThresholdSlider"));QCOMPARE(object("wakeThresholdSlider")->property("value").toDouble(),50.);
        voice->setWakeSoundEnabled(false);QVERIFY(!QSettings().value("assistant/wakeSoundEnabled").toBool());
        voice->setWakeSoundEnabled(true);
        write("fake-chime","#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$THINKSMART_WAKE_CHIME_LOG\"\ncat > \"$THINKSMART_WAKE_CHIME_PCM\"\nsleep 0.1\n");
        QFile::setPermissions(directory.filePath("fake-chime"),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
        qputenv("THINKSMART_WAKE_CHIME_PLAYER",directory.filePath("fake-chime").toUtf8());
        qputenv("THINKSMART_WAKE_CHIME_LOG",directory.filePath("chime.log").toUtf8());qputenv("THINKSMART_WAKE_CHIME_PCM",directory.filePath("chime.pcm").toUtf8());
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        int connections=0;connect(&server,&QWebSocketServer::newConnection,this,[&](){connections++;auto peer=server.nextPendingConnection();connect(peer,&QWebSocket::disconnected,peer,&QObject::deleteLater);peer->sendTextMessage("{\"type\":\"session.created\"}");});
        auto chime=[&](){QFile f(directory.filePath("chime.pcm"));return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
        // Merely enabling, changing settings or starting manually makes no tone.
        QCOMPARE(connections,0);QVERIFY(chime().isEmpty());
        write("wake-trigger","Sheila");QTRY_VERIFY(voice->active());QTRY_COMPARE(chime().size(),17280);QTRY_COMPARE(connections,1);
        QFile log(directory.filePath("chime.log"));QVERIFY(log.open(QIODevice::ReadOnly));QVERIFY(log.readAll().contains("thinksmart_voice"));
        const auto pcm=chime();QVERIFY(pcm!=QByteArray(pcm.size(),'\0'));QCOMPARE(pcm.left(2),QByteArray(2,'\0'));QCOMPARE(pcm.right(2),QByteArray(2,'\0'));
        voice->setWakeThreshold(.99);QCOMPARE(voice->wakeThreshold(),.97); // Cannot restart capture mid-conversation.
        voice->stop();QFile::remove(directory.filePath("chime.pcm"));voice->setWakeSoundEnabled(false);
        write("wake-trigger","Sheila");QTRY_VERIFY(voice->active());QTRY_COMPARE(connections,2);QVERIFY(chime().isEmpty());
        voice->stop();voice->start();QTRY_COMPARE(connections,3);QVERIFY(chime().isEmpty());voice->stop();
        voice->setEnabled(false);QTRY_VERIFY(voice->released());voice->setWakeThreshold(.99);QTest::qWait(350);QVERIFY(voice->released());QCOMPARE(connections,3);
    }
    void wakeWordMasterSwitchAndSleepingScreenHandoff(){
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;int connections=0;
        auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){
            connections++;peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
                if(QJsonDocument::fromJson(message.toUtf8()).object().value("type")=="session.update")peer->sendTextMessage("{\"type\":\"session.updated\"}");
            });peer->sendTextMessage("{\"type\":\"session.created\"}");
        });
        prepareWakeAssets();auto voice=media->assistant();QVERIFY(screen->sleeping());
        QTest::qWait(300);QVERIFY(!voice->wakeListening());QVERIFY(voice->released());QCOMPARE(connections,0);
        voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());QVERIFY(screen->sleeping());QCOMPARE(connections,0);
        QCOMPARE(voice->status(),QString("Listening locally for Sheila"));QVERIFY(!voice->wakePreparing());
        // A queued/spoken keyword after disable cannot wake the screen or open the API.
        write("wake-trigger","Sheila");voice->setEnabled(false);QTRY_VERIFY(voice->released());QTest::qWait(80);
        QVERIFY(screen->sleeping());QVERIFY(!voice->active());QCOMPARE(connections,0);
        write("wake-trigger","");voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        write("wake-trigger","Sheila");QTRY_VERIFY(voice->active());QTRY_COMPARE(connections,1);
        QTRY_VERIFY(!voice->released());QVERIFY(!voice->wakeListening());QVERIFY(!screen->sleeping());QCOMPARE(window->property("selectedApp").toString(),QString("assistant"));
        voice->setEnabled(false);QTRY_VERIFY(voice->released());QVERIFY(!voice->wakeListening());QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);
    }
    void wakeConversationReturnsToPreviousView_data(){
        QTest::addColumn<bool>("live");QTest::addColumn<QString>("scenario");
        for(bool live:{false,true})for(const auto &scenario:{"dashboard","expanded","back","navigation","recipe","error","manual","already-assistant"})
            QTest::newRow(qPrintable(QString(live?"live-":"realtime-")+scenario))<<live<<QString(scenario);
    }
    void wakeConversationReturnsToPreviousView(){
        QFETCH(bool,live);QFETCH(QString,scenario);
        qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        prepareWakeAssets();screen->wake();
        QWebSocketServer server("wake-return-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;int connections=0;
        auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){
            ++connections;auto accepted=server.nextPendingConnection();peer=accepted;
            connect(accepted,&QWebSocket::disconnected,accepted,&QObject::deleteLater);
            connect(accepted,&QWebSocket::textMessageReceived,this,[accepted](const QString &message){
                const auto type=QJsonDocument::fromJson(message.toUtf8()).object().value("type").toString();
                if(type=="session.update")accepted->sendTextMessage("{\"type\":\"session.updated\"}");
                if(type=="session.start")accepted->sendTextMessage("{\"type\":\"session.started\"}");
                if(type=="session.close")accepted->sendTextMessage("{\"type\":\"session.closed\"}");
            });
            if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");
        });
        auto pages=object("dashboardPages");media->openAppRequested("news");
        const auto newsIndex=media->dashboardPages().indexOf("news");
        QTRY_COMPARE(pages->property("currentIndex").toInt(),newsIndex);QTRY_VERIFY(!pages->property("transitioning").toBool());
        const bool expanded=scenario=="expanded"||scenario=="back";
        if(expanded)media->openAppRequested("weather");
        if(scenario=="manual"||scenario=="already-assistant")media->openAppRequested("assistant");
        auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);
        QTRY_VERIFY(voice->wakeListening());QCOMPARE(connections,0);
        if(scenario=="manual")voice->start();else write("wake-trigger","Sheila");
        QTRY_VERIFY(peer&&voice->active()&&voice->inputLevel()>0);QCOMPARE(connections,1);
        QCOMPARE(window->property("selectedApp").toString(),QString("assistant"));
        QString expectedApp=expanded?"weather":scenario=="manual"||scenario=="already-assistant"?"assistant":"";
        int expectedPage=newsIndex;
        if(scenario=="navigation"){
            media->openAppRequested("chess");expectedPage=media->dashboardPages().indexOf("chess");
        }else if(scenario=="recipe"){
            QVERIFY(media->recipes()->request({{"action","recipes.show"},{"title","Soup"},{"left","## Ingredients\n- [ ] Lentils"},{"right","## Method\nSimmer."}}).value("ok").toBool());
            QTest::qWait(60);QVERIFY(voice->active());expectedApp="recipes";voice->stop("quiet_timeout");
        }else if(scenario=="back")click("voiceBackButton");
        else if(scenario=="error")peer->abort();
        else voice->stop("quiet_timeout");
        QTRY_VERIFY(!voice->active());QTRY_COMPARE(window->property("selectedApp").toString(),expectedApp);
        QTRY_COMPARE(pages->property("currentIndex").toInt(),expectedPage);QTRY_VERIFY(!pages->property("transitioning").toBool());
        // Once consumed or cancelled, a later manual conversation must not use
        // the previous wake's return target.
        media->openAppRequested("assistant");QTRY_VERIFY(voice->wakeListening());
        QTRY_VERIFY((voice->start(),voice->active()));voice->stop();QCOMPARE(window->property("selectedApp").toString(),QString("assistant"));
    }
    void sharedWakeSurvivesMediaAndConversations_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void sharedWakeSurvivesMediaAndConversations(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QList<QWebSocket *> peers;QList<QJsonObject> messages;int connections=0;
        auto cleanup=qScopeGuard([&](){for(auto p:peers){p->disconnect(this);delete p;}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){
            connections++;auto peer=server.nextPendingConnection();peers.append(peer);
            connect(peer,&QWebSocket::textMessageReceived,this,[&,peer](const QString &message){
                const auto event=QJsonDocument::fromJson(message.toUtf8()).object();messages.append(event);
                const auto type=event.value("type").toString();
                if(type=="session.update"||type=="session.start")peer->sendTextMessage(live?"{\"type\":\"session.started\"}":"{\"type\":\"session.updated\"}");
                if(type=="session.close")peer->sendTextMessage("{\"type\":\"session.closed\"}");
            });
            if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");
        });
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        media->useBluetooth();QTRY_VERIFY(media->wakeWordAllowed());QVERIFY(voice->wakeListening());
        media->stop();QVERIFY(voice->wakeListening());
        for(int i=1;i<=2;i++){
            write("wake-trigger","Sheila");QTRY_VERIFY(voice->active());QTRY_COMPARE(connections,i);QVERIFY(!voice->wakeListening());
            QTRY_VERIFY(voice->inputLevel()>0);QVERIFY(voice->wakeStatus().contains("paused during conversation"));
            if(!live){peers.last()->sendTextMessage("{\"type\":\"response.created\",\"response\":{\"id\":\"reply\"}}");QTRY_COMPARE(voice->mode(),QString("thinking"));}
            const auto priorInterrupt=voice->snapshot().value("lastInterrupt");
            // This dummy listener deliberately emits even while active, modelling
            // a queued event or an older worker. It must not interrupt either API.
            write("wake-trigger","Sheila");QTRY_VERIFY(!QFile::exists(directory.filePath("wake-trigger")));QTest::qWait(50);
            QVERIFY(voice->active());QCOMPARE(connections,i);QCOMPARE(voice->snapshot().value("lastInterrupt"),priorInterrupt);
            if(!live)QCOMPARE(voice->mode(),QString("thinking"));
            QVERIFY(!std::any_of(messages.cbegin(),messages.cend(),[](auto e){return e.value("type")=="response.cancel"||e.value("type")=="session.instructions.append";}));
            voice->stop();QVERIFY(voice->wakeListening());QTRY_VERIFY(!voice->active());
            QTest::qWait(60);
        }
        voice->setEnabled(false);QTRY_VERIFY(voice->released());QVERIFY(!voice->wakeListening());
    }
    void sharedVoiceStopToolsReachPlayer(){
        qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;
        auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
            auto event=QJsonDocument::fromJson(message.toUtf8()).object();requests.append(event);
            if(event.value("type")=="session.update")peer->sendTextMessage("{\"type\":\"session.updated\"}");
        });peer->sendTextMessage("{\"type\":\"session.created\"}");});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setEnabled(true);voice->start();QTRY_VERIFY(peer&&voice->active());QVERIFY(!voice->wakeListening());QTRY_VERIFY(voice->inputLevel()>0);
        auto session=requests.first().value("session").toObject();auto tools=session.value("tools").toArray();
        QVERIFY(std::any_of(tools.cbegin(),tools.cend(),[](auto t){return t.toObject().value("name")=="stop_media";}));
        for(const auto &name:{QString("device_action"),QString("stop_media")}){
            media->playRadio("radio4",QUrl("http://127.0.0.1:9/test"),"Test station","");QVERIFY(media->state()!="stopped");
            const QJsonObject args=name=="stop_media"?QJsonObject{}:QJsonObject{{"action","media.stop"}};
            peer->sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{"type","response.done"},{"response",QJsonObject{{"id",name},{"status","completed"},{"output",QJsonArray{QJsonObject{{"type","function_call"},{"call_id",name},{"name",name},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}}}}}}}).toJson(QJsonDocument::Compact)));
            QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[&](auto r){auto item=r.value("item").toObject();auto result=QJsonDocument::fromJson(item.value("output").toString().toUtf8()).object();return item.value("call_id")==name&&result.value("ok").toBool()&&result.value("media").toObject().value("state")=="stopped";}));
            QCOMPARE(media->state(),QString("stopped"));QVERIFY(voice->active());QVERIFY(!voice->wakeListening());
            auto diagnostic=voice->snapshot().value("lastTool").toObject();QCOMPARE(diagnostic.value("action").toString(),QString("media.stop"));QVERIFY(diagnostic.value("ok").toBool());QVERIFY(!diagnostic.contains("arguments"));
        }
        voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void sharedMediaReturnsAfterReplyBeforeSessionTimeout(){
        qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject event){peer->sendTextMessage(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){if(QJsonDocument::fromJson(message.toUtf8()).object().value("type")=="session.update")send({{"type","session.updated"}});});send({{"type","session.created"}});});
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setEnabled(true);voice->start();QTRY_VERIFY(peer&&voice->inputLevel()>0);
        send({{"type","response.created"},{"response",QJsonObject{{"id","reply"}}}});
        QTRY_VERIFY(voice->snapshot().value("mediaDucked").toBool());
        send({{"type","response.output_audio.delta"},{"response_id","reply"},{"item_id","reply-audio"},{"delta",QString::fromLatin1(QByteArray(960,'\0').toBase64())}});
        QTRY_VERIFY(voice->outputLevel()>0);
        send({{"type","response.done"},{"response",QJsonObject{{"id","reply"},{"status","completed"},{"output",QJsonArray{}}}}});
        QVERIFY(voice->snapshot().value("mediaDucked").toBool()); // Still playing the reply.
        QTRY_VERIFY_WITH_TIMEOUT(!voice->snapshot().value("mediaDucked").toBool(),2000);
        QVERIFY(voice->active());QVERIFY(!voice->wakeListening()); // Follow-up window stays open.
        send({{"type","input_audio_buffer.speech_started"}});QTRY_VERIFY(voice->snapshot().value("mediaDucked").toBool());
        QTest::qWait(500);QVERIFY(voice->snapshot().value("mediaDucked").toBool()); // User speech cancels restoration.
        voice->stop();QVERIFY(!voice->snapshot().value("mediaDucked").toBool());QVERIFY(voice->wakeListening());
        voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void wakeWordYieldsToMediaAndAudioTest(){
        prepareWakeAssets();screen->wake();auto voice=media->assistant();voice->setEnabled(true);QTRY_VERIFY(voice->wakeListening());
        media->useBluetooth();QTRY_VERIFY(!voice->wakeListening());QVERIFY(!media->wakeWordAllowed());
        QCOMPARE(voice->wakeIndicator(),QString("Sheila · paused for media"));QVERIFY(voice->status().contains("paused during media"));
        media->stop();QTRY_VERIFY(voice->wakeListening());
        media->audioLab()->start(false);QTRY_VERIFY(media->audioLab()->levels().contains("rawDbfs"));QVERIFY(!voice->wakeListening());
        media->audioLab()->stop();QTRY_VERIFY(voice->wakeListening());
        voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void assistantPromptsReloadAndValidateEdits(){
        auto voice=media->assistant();QVERIFY(voice->promptsReady());QCOMPARE(voice->personality(),QString("warm"));
        write("assistant/personalities/custom.md","# My custom personality\nBe a curious guide.\n");
        voice->reloadConfiguration();QCOMPARE(voice->personalities().size(),3);
        voice->setPersonality("custom");QVERIFY(voice->promptsReady());
        write("assistant/household.md","# Household\nNew shared preference from SSH.\n");
        write("assistant/personalities/custom.md","# Renamed guide\nGive thoughtful explanations.\n");
        voice->reloadConfiguration();QCOMPARE(voice->personality(),QString("custom"));
        AssistantPrompts compiled;compiled.reload("custom");QVERIFY(compiled.ready());
        QVERIFY(compiled.instructions().contains("New shared preference from SSH."));QVERIFY(compiled.instructions().contains("Give thoughtful explanations."));
        QVERIFY(!compiled.instructions().contains("Be warm and considerate."));
        QVERIFY(!QJsonDocument(voice->snapshot()).toJson().contains("New shared preference"));
        const auto choices=compiled.personalities();QVERIFY(std::any_of(choices.cbegin(),choices.cend(),[](const QVariant &v){return v.toMap().value("id")=="custom"&&v.toMap().value("name")=="custom.md";}));
        QFile::remove(directory.filePath("assistant/personalities/custom.md"));voice->reloadConfiguration();
        QVERIFY(!voice->promptsReady());QVERIFY(!voice->promptProblem().isEmpty());
        voice->setPersonality("brief");QVERIFY(voice->promptsReady());
        write("assistant/personalities/brief.md",QByteArray(32769,'x'));voice->reloadConfiguration();QVERIFY(!voice->promptsReady());
        write("assistant/personalities/brief.md","# Brief\nBe concise.\n");write("assistant/household.md",QByteArray(1,char(0xff)));voice->reloadConfiguration();QVERIFY(!voice->promptsReady());
        write("assistant/household.md","# Household\n");voice->reloadConfiguration();QVERIFY(voice->promptsReady());
        voice->setPersonality("../system");QCOMPARE(voice->personality(),QString("brief"));
    }
    void livePoliciesReloadValidateAndStaySeparate(){
        auto voice=media->assistant();voice->setModel("gpt-live-1.2");QVERIFY(voice->promptsReady());
        write("assistant/live.md","Custom Live policy edited over SSH.\n");
        write("assistant/backend.md","Custom backend procedure edited over SSH.\n");
        voice->reloadConfiguration();QVERIFY(voice->promptsReady());
        AssistantPrompts compiled;compiled.reload("warm",true);QVERIFY(compiled.ready());
        QVERIFY(compiled.liveInstructions().contains("Custom Live policy"));
        QVERIFY(compiled.liveInstructions().contains("Be warm and considerate."));
        QVERIFY(compiled.liveInstructions().contains("Test person prefers jazz."));
        QVERIFY(!compiled.liveInstructions().contains("Custom backend procedure"));
        QVERIFY(compiled.backendInstructions().contains("Custom backend procedure"));
        QVERIFY(compiled.backendInstructions().contains("Test person prefers jazz."));
        QVERIFY(!compiled.backendInstructions().contains("Be warm and considerate."));
        QVERIFY(!compiled.backendInstructions().contains("Use local tools for device data."));
        const auto backend=compiled.backendInstructions();voice->setPersonality("brief");QVERIFY(voice->promptsReady());
        compiled.reload("brief",true);QCOMPARE(compiled.backendInstructions(),backend);
        QVERIFY(compiled.liveInstructions().contains("Be very brief."));
        QVERIFY(!QJsonDocument(voice->snapshot()).toJson().contains("Custom backend procedure"));

        write("assistant/live.md",QByteArray(1,char(0xff)));voice->reloadConfiguration();
        QVERIFY(!voice->promptsReady());QVERIFY(voice->promptProblem().contains("live.md"));
        // A broken Live-only file does not block Realtime or leak Live instructions to it.
        voice->setModel("gpt-realtime-2.1-mini");QVERIFY(voice->promptsReady());
        compiled.reload("brief");QVERIFY(compiled.ready());QVERIFY(compiled.instructions().contains("Use local tools for device data."));
        QVERIFY(!compiled.instructions().contains("Custom backend procedure"));
        voice->setModel("gpt-live-1.2");QVERIFY(!voice->promptsReady());
        write("assistant/live.md","Live policy\n");write("assistant/backend.md",QByteArray("bad\0policy",10));voice->reloadConfiguration();
        QVERIFY(!voice->promptsReady());QVERIFY(voice->promptProblem().contains("backend.md"));
        write("assistant/backend.md",QByteArray(32769,'x'));voice->reloadConfiguration();QVERIFY(!voice->promptsReady());
        write("assistant/backend.md","\n ");voice->reloadConfiguration();QVERIFY(!voice->promptsReady());
        QFile::remove(directory.filePath("assistant/backend.md"));voice->reloadConfiguration();
        QVERIFY(!voice->promptsReady());QVERIFY(voice->promptProblem().contains("backend.md"));
        write("assistant/backend.md","Backend procedure\n");
        write("assistant/live.md",QByteArray(32768,'x'));write("assistant/personalities/brief.md",QByteArray(32768,'y'));
        voice->reloadConfiguration();QVERIFY(!voice->promptsReady());QVERIFY(voice->promptProblem().contains("64 KiB"));
        write("assistant/live.md","Live policy\n");write("assistant/personalities/brief.md","Brief delivery\n");
        QFile::remove(directory.filePath("assistant/system.md"));voice->reloadConfiguration();QVERIFY(voice->promptsReady());
        voice->setModel("gpt-realtime-2.1-mini");QVERIFY(!voice->promptsReady());QVERIFY(voice->promptProblem().contains("system.md"));
    }
    void voiceSessionStreamsInterruptsAndDisables(){
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;
        auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject o){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){
            peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
                auto o=QJsonDocument::fromJson(message.toUtf8()).object();requests.append(o);
                if(o.value("type")=="session.update")send({{"type","session.updated"}});
            });send({{"type","session.created"}});
        });
        screen->wake();auto voice=media->assistant();voice->start();QVERIFY(!voice->active()); // master disable is enforced in C++
        voice->setEnabled(true);QVERIFY(voice->configured());voice->setModel("gpt-realtime-2.1");
        voice->previewVoice();QTRY_VERIFY(voice->previewPlaying());voice->start();QTRY_VERIFY(peer&&!voice->released()&&!voice->previewPlaying());
        QCOMPARE(QUrlQuery(peer->requestUrl()).queryItemValue("model"),QString("gpt-realtime-2.1"));
        voice->setModel("gpt-realtime-2.1-mini");QCOMPARE(voice->model(),QString("gpt-realtime-2.1")); // active sessions keep their model
        QVERIFY(!object("assistantModelChoice")->property("enabled").toBool());
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="input_audio_buffer.append";}));
        auto session=requests.first().value("session").toObject();
        const QString prompt=session.value("instructions").toString();QVERIFY(prompt.contains("Use local tools for device data."));QVERIFY(prompt.contains("Be warm and considerate."));QVERIFY(prompt.contains("Test person prefers jazz."));
        voice->setPersonality("brief");QCOMPARE(voice->personality(),QString("warm")); // active sessions keep their prompt
        QCOMPARE(session.value("audio").toObject().value("output").toObject().value("voice").toString(),QString("marin"));
        QCOMPARE(session.value("audio").toObject().value("input").toObject().value("turn_detection").toObject().value("type").toString(),QString("semantic_vad"));
        send({{"type","response.created"},{"response",QJsonObject{{"id","response-1"}}}});
        send({{"type","response.output_audio.delta"},{"response_id","response-1"},{"item_id","item-1"},{"content_index",0},{"delta",QString::fromLatin1(QByteArray(24000,'\0').toBase64())}});
        send({{"type","response.output_audio_transcript.delta"},{"response_id","response-1"},{"item_id","item-1"},{"delta","Hello there."}});
        QTRY_VERIFY(!voice->transcript().isEmpty());QTRY_VERIFY(voice->outputLevel()>0);
        const auto destination=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        if(!destination.isEmpty()){
            QDir().mkpath(destination);window->resize(1280,800);window->setProperty("selectedApp","assistant");QTest::qWait(80);
            QVERIFY(window->grabWindow().save(destination+"/assistant-speaking.png"));
        }
        send({{"type","input_audio_buffer.speech_started"}});
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="conversation.item.truncate"&&r.value("audio_end_ms")==137&&r.value("item_id")=="item-1";}));
        // Late chunks from the interrupted response must not enter the caption or playback path.
        send({{"type","response.output_audio_transcript.delta"},{"response_id","response-1"},{"item_id","item-1"},{"delta","SHOULD NOT APPEAR"}});
        QTest::qWait(40);QCOMPARE(voice->transcript().last().toMap().value("text").toString(),QString("Hello there."));
        voice->setEnabled(false);QVERIFY(!voice->active());QTRY_VERIFY(voice->released());QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);
        int count=requests.size();QTest::qWait(60);QCOMPARE(requests.size(),count);
    }
    void voiceManualTurnsToolsAndSleepCleanup(){
        QWebSocketServer server("mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;
        auto cleanupPeer=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject o){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
            auto o=QJsonDocument::fromJson(message.toUtf8()).object();requests.append(o);if(o.value("type")=="session.update")send({{"type","session.updated"}});
        });send({{"type","session.created"}});});
        screen->wake();auto voice=media->assistant();voice->setEnabled(true);voice->setVad("manual");voice->start();QTRY_VERIFY(!voice->released());
        QTRY_VERIFY(peer);QCOMPARE(QUrlQuery(peer->requestUrl()).queryItemValue("model"),QString("gpt-realtime-2.1-mini"));
        QTest::qWait(60);QVERIFY(!std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="input_audio_buffer.append";}));
        voice->beginTurn();QTest::qWait(160);voice->endTurn();
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="input_audio_buffer.commit";}));
        auto call=[&](const QString &id,const QString &name,const QJsonObject &args){
            send({{"type","response.done"},{"response",QJsonObject{{"id",id},{"status","completed"},{"output",QJsonArray{QJsonObject{{"type","function_call"},{"call_id",id},{"name",name},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}}}}}}});
        };
        call("battery-call","device_action",{{"action","battery.get"}});
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){auto i=r.value("item").toObject();return i.value("call_id")=="battery-call"&&QJsonDocument::fromJson(i.value("output").toString().toUtf8()).object().value("battery").isObject();}));
        call("bad-call","device_action",{{"action","shutdown"}});
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){auto i=r.value("item").toObject();return i.value("call_id")=="bad-call"&&!QJsonDocument::fromJson(i.value("output").toString().toUtf8()).object().value("ok").toBool();}));
        auto count=std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("item").toObject().value("call_id")=="battery-call";});
        call("battery-call","device_action",{{"action","battery.get"}});QTest::qWait(40);
        QCOMPARE(std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("item").toObject().value("call_id")=="battery-call";}),count);
        screen->sleep();QVERIFY(!voice->active());QTRY_VERIFY(voice->released());QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);
    }
    void liveSelectionConfigurationAndVoice_data(){
        QTest::addColumn<QString>("oldModel");
        QTest::newRow("1")<<QString("gpt-live-1");
        QTest::newRow("1.1")<<QString("gpt-live-1.1");
    }
    void liveSelectionConfigurationAndVoice(){
        QFETCH(QString,oldModel);
        auto voice=media->assistant();QSettings settings;
        const auto choices=voice->models();
        QVERIFY(std::any_of(choices.cbegin(),choices.cend(),[](auto v){
            const auto choice=v.toMap();
            return choice.value("id")=="gpt-live-1.2"&&choice.value("name")=="GPT Live 1.2";
        }));
        QVERIFY(std::none_of(choices.cbegin(),choices.cend(),[&](auto v){return v.toMap().value("id")==oldModel;}));
        settings.setValue("assistant/model",oldModel);
        settings.setValue("assistant/voices/gpt-live-1","stone");
        settings.setValue("assistant/voices/"+oldModel,"willow");
        settings.sync();voice->reloadConfiguration();
        QVERIFY(voice->isLive());QVERIFY(voice->promptsReady());
        QCOMPARE(voice->model(),QString("gpt-live-1.2"));QCOMPARE(voice->voice(),QString("willow"));
        QCOMPARE(settings.value("assistant/model").toString(),QString("gpt-live-1.2"));
        QCOMPARE(settings.value("assistant/voices/gpt-live-1.2").toString(),QString("willow"));
        voice->setVoice("quartz");voice->setModel("gpt-realtime-2.1");voice->setVoice("cedar");
        voice->setModel("gpt-live-1.2");QCOMPARE(voice->voice(),QString("quartz"));
        voice->reloadConfiguration();QCOMPARE(voice->voice(),QString("quartz"));
        voice->setModel(oldModel);QCOMPARE(voice->model(),QString("gpt-live-1.2"));

        // Upgrade the private default in memory, preserving the credential file.
        QFile file(directory.filePath("voice.json"));QVERIFY(file.open(QIODevice::ReadOnly));
        auto config=QJsonDocument::fromJson(file.readAll()).object();file.close();
        config.insert("model",oldModel);config.insert("voice","quartz");
        const auto bytes=QJsonDocument(config).toJson();write("voice.json",bytes);
        QVERIFY(QFile::setPermissions(file.fileName(),QFile::ReadOwner|QFile::WriteOwner));
        settings.remove("assistant/voices");settings.remove("assistant/model");settings.sync();
        voice->reloadConfiguration();QVERIFY(voice->configured());QVERIFY(voice->isLive());
        QCOMPARE(voice->model(),QString("gpt-live-1.2"));QCOMPARE(voice->voice(),QString("quartz"));
        QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),bytes);
    }
    void liveManagedToolsAndFullDuplex(){
        const QString liveModel="gpt-live-1.2";
        qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        prepareWakeAssets();screen->wake();
        QWebSocketServer server("live-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;
        auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject o){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
            const auto o=QJsonDocument::fromJson(message.toUtf8()).object();requests.append(o);
            if(o.value("type")=="session.start"){
                send({{"type","session.started"},{"session",QJsonObject{{"id","live-test"}}}});
                send({{"type","session.output_audio.delta"},{"delta",QString::fromLatin1(QByteArray(4800,'\0').toBase64())}});
            }
            if(o.value("type")=="session.close"){
                // Retiring sockets must not execute late backend calls.
                send({{"type","response.event"},{"delegation_id","d1"},{"event",QJsonObject{{"type","response.output_item.done"},{"item",QJsonObject{{"type","function_call"},{"name","device_action"},{"call_id","late"},{"arguments","{\"action\":\"media.volume\",\"percent\":1}"}}}}}});
                send({{"type","session.closed"},{"usage",QJsonObject{{"seconds",7.5}}}});
            }
        });});
        auto voice=media->assistant();voice->setModel(liveModel);QVERIFY(voice->isLive());QVERIFY(voice->voices().contains("willow"));
        QCOMPARE(voice->backendModel(),QString("gpt-6-luna"));voice->setBackendModel("gpt-6-sol");voice->setBackendModel("gpt-6-luna");
        QCOMPARE(QSettings().value("assistant/liveBackendModel").toString(),QString("gpt-6-luna"));
        voice->setVoice("willow");voice->setVad("manual");voice->setEnabled(true);voice->start();QTRY_VERIFY(peer&&voice->active()&&voice->inputLevel()>0);
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="session.input_audio.append";}));
        const auto session=requests.first().value("session").toObject();QCOMPARE(session.value("model").toString(),liveModel);
        QVERIFY(peer->requestUrl().query().isEmpty());QVERIFY(!session.value("store").toBool());
        const auto backend=session.value("delegation").toObject().value("responses").toObject();
        QCOMPARE(backend.value("model").toString(),QString("gpt-6-luna"));QCOMPARE(backend.value("reasoning").toObject().value("effort").toString(),QString("low"));
        QVERIFY(backend.value("instructions").toString().contains("Test person prefers jazz."));
        const auto frontendPrompt=session.value("instructions").toString(),backendPrompt=backend.value("instructions").toString();
        for(const auto &label:{"Backchannel policy:","Interruption policy:","Delegation policy:","Backend tools:","Generate <|SpawnThinking|> when:","Do not generate <|SpawnThinking|> when:"})QVERIFY(frontendPrompt.contains(label));
        QVERIFY(frontendPrompt.contains("Be warm and considerate."));QVERIFY(frontendPrompt.contains("Test person prefers jazz."));
        QVERIFY(!frontendPrompt.contains("Use local tools for device data."));QVERIFY(!frontendPrompt.contains("radio.search"));
        QVERIFY(backendPrompt.contains("radio.search"));QVERIFY(backendPrompt.contains("radio4"));QVERIFY(backendPrompt.contains("Do not ask for a station or genre."));
        QVERIFY(!backendPrompt.contains("Be warm and considerate."));QVERIFY(!backendPrompt.contains("Use local tools for device data."));
        QCOMPARE(session.value("audio").toObject().value("output").toObject().value("voice").toString(),QString("willow"));
        voice->setBackendModel("gpt-6-sol");QCOMPARE(voice->backendModel(),QString("gpt-6-luna"));
        const auto destination=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        if(!destination.isEmpty()){QDir().mkpath(destination);QFile f(destination+"/live-session-probe.json");QVERIFY(f.open(QIODevice::WriteOnly));f.write(QJsonDocument(requests.first()).toJson());}
        voice->beginTurn();voice->endTurn();
        QVERIFY(!std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="input_audio_buffer.commit"||r.value("type")=="session.update";}));
        auto transcript=[&](const QString &type,const QString &id,const QString &text,int start,int end){send({{"type",type},{"event_id",id},{"delta",text},{"start_ms",start},{"end_ms",end}});};
        transcript("session.input_transcript.delta","u1","Play ",0,300);transcript("session.output_transcript.delta","a1","I’ll check.",100,800);
        transcript("session.input_transcript.delta","u2","BBC Radio 4.",300,900);transcript("session.input_transcript.delta","u1","Play ",0,300);
        QTRY_COMPARE(voice->transcript().size(),2);QTRY_COMPARE(voice->transcript()[0].toMap().value("text").toString(),QString("Play BBC Radio 4."));
        send({{"type","session.output_audio.delta"},{"delta",QString::fromLatin1(QByteArray(24000,'\0').toBase64())}});QTRY_VERIFY(voice->outputLevel()>0);
        auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","d1"},{"event",e}});};
        send({{"type","session.delegation.created"},{"delegation",QJsonObject{{"id","d1"},{"target","responses"},{"response_id","r1"}}}});
        nested({{"type","response.created"},{"response",QJsonObject{{"id","r1"}}}});
        auto call=[&](const QString &id,const QString &action){nested({{"type","response.output_item.done"},{"item",QJsonObject{{"type","function_call"},{"call_id",id},{"name","device_action"},{"arguments",QString::fromUtf8(QJsonDocument(QJsonObject{{"action",action}}).toJson(QJsonDocument::Compact))}}}});};
        call("battery","battery.get");call("blocked","shutdown");call("battery","battery.get");
        nested({{"type","response.completed"},{"response",QJsonObject{{"id","r1"},{"output",QJsonArray{}}}}});
        QTRY_COMPARE(std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.item.create";}),2);
        QTRY_COMPARE(std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.create";}),1);
        for(const auto &r:requests){if(r.value("type")!="response.item.create")continue;const auto item=r.value("item").toObject();const auto result=QJsonDocument::fromJson(item.value("output").toString().toUtf8()).object();QCOMPARE(result.value("ok").toBool(),item.value("call_id")=="battery");}
        nested({{"type","response.completed"},{"response",QJsonObject{{"id","r1"}}}});QTest::qWait(40);
        QCOMPARE(std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.create";}),1);
        nested({{"type","response.created"},{"response",QJsonObject{{"id","r2"}}}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","r2"}}}});
        voice->interrupt();QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="session.instructions.append";}));
        QVERIFY(!std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.cancel"||r.value("type")=="conversation.item.truncate";}));
        const auto volume=media->volume();voice->setEnabled(false);QTRY_VERIFY(voice->released());QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);
        QCOMPARE(media->volume(),volume);QCOMPARE(voice->snapshot().value("liveUsageSeconds").toDouble(),7.5);QVERIFY(voice->snapshot().value("liveUsageFinalized").toBool());
    }
    void liveSilenceDoesNotHoldMediaOrIdleSession_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void liveSilenceDoesNotHoldMediaOrIdleSession(){
        QFETCH(bool,live);
        qputenv("THINKSMART_SHARED_AUDIO","1");qputenv("THINKSMART_VOICE_TEST_SILENT","1");
        auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");qunsetenv("THINKSMART_VOICE_TEST_SILENT");});
        prepareWakeAssets();screen->wake();
        QWebSocketServer server("live-silence",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &m){
            auto type=QJsonDocument::fromJson(m.toUtf8()).object().value("type").toString();
            if(type=="session.start")peer->sendTextMessage("{\"type\":\"session.started\"}");
            if(type=="session.update")peer->sendTextMessage("{\"type\":\"session.updated\"}");
            if(type=="session.close")peer->sendTextMessage("{\"type\":\"session.closed\",\"usage\":{\"seconds\":20}}");
        });if(!live)peer->sendTextMessage("{\"type\":\"session.created\"}");});
        auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(peer&&voice->active());
        QTimer silence;silence.setInterval(50);connect(&silence,&QTimer::timeout,this,[&](){if(live&&peer&&peer->state()==QAbstractSocket::ConnectedState)peer->sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{"type","session.output_audio.delta"},{"delta",QString::fromLatin1(QByteArray(2400,'\0').toBase64())}}).toJson(QJsonDocument::Compact)));});silence.start();
        QTRY_VERIFY_WITH_TIMEOUT(!voice->snapshot().value("mediaDucked").toBool(),2000);
        QTRY_VERIFY_WITH_TIMEOUT(!voice->active(),10000);silence.stop();
        const auto stopped=voice->snapshot().value("lastStop").toObject();QCOMPARE(stopped.value("reason").toString(),QString("quiet_timeout"));QVERIFY(stopped.value("elapsedMs").toInt()>=8000);QVERIFY(stopped.value("elapsedMs").toInt()<11000);
        QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);QVERIFY(voice->wakeListening());QVERIFY(!voice->snapshot().value("mediaDucked").toBool());
    }
    void radioDirectoryToolsWaitForResults_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void radioDirectoryToolsWaitForResults(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");qunsetenv("THINKSMART_RADIO_BROWSER_TEST_SERVERS");});
        prepareWakeAssets();screen->wake();RadioServer directory;directory.delay=180;directory.rows={RadioServer::row()};
        qputenv("THINKSMART_RADIO_BROWSER_TEST_SERVERS",directory.url().toUtf8());
        QWebSocketServer server("radio-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject o){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &m){
            const auto o=QJsonDocument::fromJson(m.toUtf8()).object();requests.append(o);
            if(o.value("type")=="session.update")send({{"type","session.updated"}});
            if(o.value("type")=="session.start")send({{"type","session.started"}});
            if(o.value("type")=="session.close")send({{"type","session.closed"},{"usage",QJsonObject{{"seconds",1}}}});
        });if(!live)send({{"type","session.created"}});});
        auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();QTRY_VERIFY(peer&&voice->inputLevel()>0);
        auto call=[](const QString &id,const QJsonObject &args){return QJsonObject{{"type","function_call"},{"call_id",id},{"name","device_action"},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}};};
        auto dispatch=[&](const QString &response,const QJsonArray &calls){
            if(live){
                auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","directory"},{"event",e}});};
                nested({{"type","response.created"},{"response",QJsonObject{{"id",response}}}});
                for(const auto &item:calls)nested({{"type","response.output_item.done"},{"item",item}});
                nested({{"type","response.completed"},{"response",QJsonObject{{"id",response},{"output",QJsonArray{}}}}});
            }else{send({{"type","response.created"},{"response",QJsonObject{{"id",response}}}});send({{"type","response.done"},{"response",QJsonObject{{"id",response},{"status","completed"},{"output",calls}}}});}
        };
        dispatch("search",{call("search-call",{{"action","radio.search"},{"country","CO"},{"language","es"},{"tag","cumbia"}}),call("battery-call",{{"action","battery.get"}})});
        QTRY_COMPARE(directory.searches(),1);QTest::qWait(40);
        QCOMPARE(std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.create";}),0);
        QTRY_COMPARE(std::count_if(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.create";}),1);
        QJsonObject result;for(const auto &request:requests){const auto item=request.value("item").toObject();if(item.value("call_id")=="search-call")result=QJsonDocument::fromJson(item.value("output").toString().toUtf8()).object();}
        QVERIFY(result.value("ok").toBool());QCOMPARE(result.value("stations").toArray().size(),1);QCOMPARE(result.value("stations").toArray().first().toObject().value("url").toString(),QString("https://stream.example.test/radio"));
        dispatch("late-search",{call("late-call",{{"action","radio.search"},{"tag","ambient"}})});QTRY_COMPARE(directory.searches(),2);
        voice->setEnabled(false);QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);const auto count=requests.size();QTest::qWait(230);QCOMPARE(requests.size(),count);
        QVERIFY(!std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("item").toObject().value("call_id")=="late-call";}));
        if(live){
            // Local callers must also receive slow searches after the old 3s
            // request-input deadline, without blocking other UI commands.
            directory.delay=3150;QLocalSocket client;client.connectToServer(Controller::socketPath());QVERIFY(client.waitForConnected(1000));
            client.write("{\"action\":\"radio.search\",\"tag\":\"slow-query\"}\n");
            QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable()>0,5000);QVERIFY(QJsonDocument::fromJson(client.readAll()).object().value("ok").toBool());
        }
    }
    void voiceDismissal_data(){
        QTest::addColumn<bool>("live");QTest::addColumn<QString>("method");
        for(bool live:{false,true})for(const auto &method:{"transcript","early-tool","batched-tool","false-activation","not-addressed","conversation-complete","invalid-arguments"})
            QTest::newRow(qPrintable(QString(live?"live-":"realtime-")+method))<<live<<QString(method);
    }
    void voiceDismissal(){
        QFETCH(bool,live);QFETCH(QString,method);
        qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        prepareWakeAssets();screen->wake();
        QWebSocketServer server("dismissal-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;
        auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject event){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
            const auto event=QJsonDocument::fromJson(message.toUtf8()).object();requests.append(event);
            if(event.value("type")=="session.update")send({{"type","session.updated"}});
            if(event.value("type")=="session.start")send({{"type","session.started"}});
            if(event.value("type")=="session.close"){
                // Calls/audio on a retiring connection must never revive it.
                send({{"type","response.event"},{"delegation_id","dismiss"},{"event",QJsonObject{{"type","response.output_item.done"},{"item",QJsonObject{{"type","function_call"},{"name","device_action"},{"call_id","late-volume"},{"arguments","{\"action\":\"media.volume\",\"percent\":1}"}}}}}});
                send({{"type","session.closed"},{"usage",QJsonObject{{"seconds",2.5}}}});
            }
        });if(!live)send({{"type","session.created"}});});
        auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);voice->start();
        QTRY_VERIFY(peer&&voice->active()&&voice->inputLevel()>0);
        const auto session=requests.first().value("session").toObject();
        const auto toolOwner=live?session.value("delegation").toObject().value("responses").toObject():session;
        const auto tools=toolOwner.value("tools").toArray();
        QVERIFY(std::any_of(tools.cbegin(),tools.cend(),[](auto v){return v.toObject().value("name")=="end_conversation";}));
        QVERIFY(session.value("instructions").toString().contains("go to sleep"));QVERIFY(toolOwner.value("instructions").toString().contains("TV, radio or background conversation"));QVERIFY(toolOwner.value("instructions").toString().contains("Even after a genuine exchange"));
        const auto volume=media->volume();const auto source=media->source(),station=media->radioId();
        QSignalSpy stopMedia(media.get(),&Controller::cancelDiscoveryRequested);
        const auto audio=QString::fromLatin1(QByteArray(24000,'\0').toBase64());
        if(live)send({{"type","session.output_audio.delta"},{"delta",audio}});
        else{send({{"type","response.created"},{"response",QJsonObject{{"id","speech"}}}});send({{"type","response.output_audio.delta"},{"response_id","speech"},{"item_id","speech-item"},{"delta",audio}});}
        QTRY_VERIFY(voice->outputLevel()>0);QVERIFY(voice->snapshot().value("mediaDucked").toBool());
        auto nested=[&](QJsonObject event){send({{"type","response.event"},{"delegation_id","dismiss"},{"event",event}});};
        auto call=[](const QString &id,const QString &name,const QString &args){return QJsonObject{{"type","function_call"},{"call_id",id},{"name",name},{"arguments",args}};};
        auto transcript=[&](const QString &id,const QString &text,int start){
            if(live)send({{"type","session.input_transcript.delta"},{"event_id",id},{"delta",text},{"start_ms",start},{"end_ms",start+300}});
            else send({{"type","conversation.item.input_audio_transcription.completed"},{"item_id",id},{"transcript",text}});
        };
        if(method=="transcript"){
            transcript("quoted","The phrase is 'go to sleep'.",0);QTest::qWait(300);QVERIFY(voice->active());
            if(live){
                transcript("longer-a","Go to sleep",3000);QTest::qWait(40);transcript("longer-b"," is just an example.",3300);
                QTest::qWait(300);QVERIFY(voice->active());
                transcript("command-a","Sheila, please go to ",6000);QTest::qWait(30);QVERIFY(voice->active());
                transcript("command-b","sleep.",6300);
            }else{
                send({{"type","response.output_audio_transcript.delta"},{"response_id","speech"},{"item_id","speech-item"},{"delta","Go to sleep."}});
                QTest::qWait(60);QVERIFY(voice->active());transcript("command","Sheila, please go to sleep.",6000);
            }
        }else{
            const QString reason=method=="false-activation"?"false_activation":method=="not-addressed"?"not_addressed":method=="conversation-complete"?"conversation_complete":"user_request";
            const QString args=QString::fromUtf8(QJsonDocument(QJsonObject{{"reason",reason}}).toJson(QJsonDocument::Compact));
            if(method=="invalid-arguments"){
                auto invalid=call("invalid","end_conversation","{\"reason\":\"shutdown\"}");
                if(live){nested({{"type","response.created"},{"response",QJsonObject{{"id","invalid"}}}});nested({{"type","response.output_item.done"},{"item",invalid}});nested({{"type","response.completed"},{"response",QJsonObject{{"id","invalid"}}}});}
                else send({{"type","response.done"},{"response",QJsonObject{{"id","invalid"},{"status","completed"},{"output",QJsonArray{invalid}}}}});
                QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("item").toObject().value("call_id")=="invalid";}));
                QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.create";}));
                QVERIFY(voice->active());requests.clear();
            }
            const auto ending=call("end","end_conversation",args);
            const auto other=call("volume","device_action","{\"action\":\"media.volume\",\"percent\":1}");
            if(live){
                nested({{"type","response.created"},{"response",QJsonObject{{"id","dismiss"}}}});
                if(method=="batched-tool")nested({{"type","response.output_item.done"},{"item",other}});
                nested({{"type","response.output_item.done"},{"item",ending}});
                // No response.completed: terminal tools must work immediately.
            }else if(method=="batched-tool")send({{"type","response.done"},{"response",QJsonObject{{"id","dismiss"},{"status","completed"},{"output",QJsonArray{other,ending}}}}});
            else send({{"type","response.output_item.done"},{"response_id","dismiss"},{"item",ending}});
        }
        QTRY_VERIFY_WITH_TIMEOUT(!voice->active(),1500);QVERIFY(voice->enabled());QVERIFY(voice->wakeListening());
        QVERIFY(!screen->sleeping());QCOMPARE(media->volume(),volume);QCOMPARE(media->source(),source);QCOMPARE(media->radioId(),station);QCOMPARE(stopMedia.count(),0);
        QCOMPARE(voice->outputLevel(),0.);QVERIFY(!voice->snapshot().value("mediaDucked").toBool());
        const auto diagnostic=voice->snapshot().value("lastTool").toObject();QCOMPARE(diagnostic.value("action").toString(),QString("conversation.end"));
        QCOMPARE(diagnostic.value("reason").toString(),method=="false-activation"?QString("false_activation"):method=="not-addressed"?QString("not_addressed"):method=="conversation-complete"?QString("conversation_complete"):QString("user_request"));
        QTRY_VERIFY(peer->state()==QAbstractSocket::UnconnectedState);
        QVERIFY(!std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("type")=="response.create";}));
        const auto count=requests.size();QTest::qWait(80);QCOMPARE(requests.size(),count);
        voice->setEnabled(false);QTRY_VERIFY(voice->released());
    }
    void personalNotesThemesRoutinesAndTouchControls(){
        screen->wake();click("notesPageButton");QTest::qWait(300);
        QVERIFY(object("notesPage"));QVERIFY(!object("dictateNoteButton")->property("enabled").toBool());
        auto added=media->toolRequest({{"action","notes.add"},{"data",QJsonObject{{"text","Remember <b>milk</b> and coffee"}}}});QVERIFY(added.value("ok").toBool());
        QTRY_COMPARE(object("personalList")->property("count").toInt(),1);
        window->resize(1280,800);QTest::qWait(50);click("deletePersonal0");QTRY_COMPARE(media->personal()->notes().size(),0);
        auto theme=media->personalAction("theme.save",{{"id","plum"},{"base","dusk"},{"colors",QVariantMap{{"accent","#e8b568"}}}});QVERIFY(theme.value("ok").toBool());
        QCOMPARE(media->themeName(),QString("plum"));QCOMPARE(media->themePalette().value("accent").toString(),QString("#e8b568"));
        QJsonArray steps{QJsonObject{{"action","theme.apply"},{"id","autumn"}},QJsonObject{{"action","media.volume"},{"percent",27}}};
        QVERIFY(media->toolRequest({{"action","routine.save"},{"data",QJsonObject{{"id","evening"},{"title","Evening"},{"steps",steps}}}}).value("ok").toBool());
        click("personalSection1");QTest::qWait(50);click("runRoutine0");QCOMPARE(media->volume(),27);QCOMPARE(media->themeName(),QString("autumn"));
        QVERIFY(media->toolRequest({{"action","schedule.save"},{"data",QJsonObject{{"title","Later"},{"routineId","evening"},{"afterSeconds",600}}}}).value("ok").toBool());
        click("personalSection2");QTest::qWait(50);click("toggleSchedule0");QVERIFY(!media->personal()->schedules().first().toMap().value("enabled").toBool());
        click("deletePersonal0");QVERIFY(media->personal()->schedules().isEmpty());
        click("personalSection1");QTest::qWait(50);click("deletePersonal0");QVERIFY(media->personal()->routines().isEmpty());
        window->resize(800,1280);QTest::qWait(50);click("personalSection0");
        QVERIFY(warnings.isEmpty());
    }
    void schedulerRunsWithoutAssistantAndAlarmWakesScreen(){
        QProcess scheduler;scheduler.start(QCoreApplication::applicationDirPath()+"/thinksmart-actions");QVERIFY(scheduler.waitForStarted());
        auto cleanup=qScopeGuard([&](){scheduler.terminate();scheduler.waitForFinished(2000);});
        QVERIFY(!media->assistant()->enabled());
        QJsonArray steps{QJsonObject{{"action","theme.apply"},{"id","autumn"}},QJsonObject{{"action","screen.wake"}}};
        QVERIFY(media->toolRequest({{"action","schedule.save"},{"data",QJsonObject{{"title","Wake later"},{"steps",steps},{"afterSeconds",1}}}}).value("ok").toBool());
        screen->sleep();QVERIFY(screen->sleeping());
        QTRY_VERIFY_WITH_TIMEOUT(!screen->sleeping(),5000);QCOMPARE(media->themeName(),QString("autumn"));
        QTRY_COMPARE(media->personal()->schedules().first().toMap().value("status").toString(),QString("completed"));
        QVERIFY(!media->assistant()->active());
        QTest::qWait(1100);QCOMPARE(media->personal()->schedules().size(),1);
        const QJsonArray alarm{QJsonObject{{"action","alarm.ring"},{"text","Check the oven"}}};
        screen->sleep();QVERIFY(media->toolRequest({{"action","automation.execute"},{"steps",alarm}}).value("ok").toBool());
        QVERIFY(!screen->sleeping());QCOMPARE(media->alarmText(),QString("Check the oven"));QTRY_VERIFY(object("alarmPopup")->property("visible").toBool());
        click("dismissAlarmButton");QVERIFY(media->alarmText().isEmpty());
    }
    void dictationOnlySavesNotes_data(){QTest::addColumn<bool>("live");QTest::newRow("realtime")<<false;QTest::newRow("live")<<true;}
    void dictationOnlySavesNotes(){
        QFETCH(bool,live);qputenv("THINKSMART_SHARED_AUDIO","1");auto reset=qScopeGuard([](){qunsetenv("THINKSMART_SHARED_AUDIO");});
        prepareWakeAssets();screen->wake();click("notesPageButton");QTest::qWait(300);
        QWebSocketServer server("dictation-mock",QWebSocketServer::NonSecureMode);QVERIFY(server.listen(QHostAddress::LocalHost));
        qputenv("THINKSMART_VOICE_TEST_URL",QString("ws://127.0.0.1:%1").arg(server.serverPort()).toUtf8());
        QPointer<QWebSocket> peer;QList<QJsonObject> requests;
        auto cleanup=qScopeGuard([&](){if(peer){peer->disconnect(this);delete peer.data();}});
        auto send=[&](QJsonObject o){QVERIFY(peer);peer->sendTextMessage(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));};
        connect(&server,&QWebSocketServer::newConnection,this,[&](){peer=server.nextPendingConnection();connect(peer,&QWebSocket::textMessageReceived,this,[&](const QString &message){
            const auto event=QJsonDocument::fromJson(message.toUtf8()).object();requests.append(event);
            if(event.value("type")=="session.update")send({{"type","session.updated"}});
            if(event.value("type")=="session.start")send({{"type","session.started"}});
            if(event.value("type")=="session.close")send({{"type","session.closed"},{"usage",QJsonObject{{"seconds",1}}}});
        });if(!live)send({{"type","session.created"}});});
        auto voice=media->assistant();voice->setModel(live?"gpt-live-1.2":"gpt-realtime-2.1-mini");voice->setEnabled(true);
        QTRY_VERIFY(voice->wakeListening());click("dictateNoteButton");QTRY_VERIFY(peer&&voice->noteDictation()&&voice->inputLevel()>0);
        const auto session=requests.first().value("session").toObject();const auto toolOwner=live?session.value("delegation").toObject().value("responses").toObject():session;
        const auto tools=toolOwner.value("tools").toArray();QCOMPARE(tools.size(),1);QCOMPARE(tools.first().toObject().value("name").toString(),QString("personal_action"));
        QVERIFY(session.value("instructions").toString().contains("DICTATION MODE"));QVERIFY(toolOwner.value("instructions").toString().contains("DICTATION MODE"));
        if(live)send({{"type","session.input_transcript.delta"},{"event_id","dictated-command"},{"delta","Go to sleep."},{"start_ms",0},{"end_ms",500}});
        else send({{"type","conversation.item.input_audio_transcription.completed"},{"item_id","dictated-command"},{"transcript","Go to sleep."}});
        QTest::qWait(300);QVERIFY(voice->active());QVERIFY(voice->noteDictation());
        auto dispatch=[&](const QString &id,const QString &name,const QJsonObject &args){
            const QJsonObject call{{"type","function_call"},{"call_id",id},{"name",name},{"arguments",QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact))}};
            if(live){
                auto nested=[&](QJsonObject e){send({{"type","response.event"},{"delegation_id","notes"},{"event",e}});};
                nested({{"type","response.created"},{"response",QJsonObject{{"id",id}}}});
                nested({{"type","response.output_item.done"},{"item",call}});
                nested({{"type","response.completed"},{"response",QJsonObject{{"id",id}}}});
            }else send({{"type","response.done"},{"response",QJsonObject{{"id",id},{"status","completed"},{"output",QJsonArray{call}}}}});
        };
        const auto volume=media->volume();dispatch("blocked","device_action",{{"action","media.volume"},{"percent",1}});
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("item").toObject().value("call_id")=="blocked";}));QCOMPARE(media->volume(),volume);
        dispatch("save","personal_action",{{"action","notes.add"},{"data",QJsonObject{{"text","Stop the radio and remember coffee"}}}});
        QTRY_COMPARE(media->personal()->notes().size(),1);QCOMPARE(media->personal()->notes().first().toMap().value("text").toString(),QString("Stop the radio and remember coffee"));
        QTRY_COMPARE(object("personalList")->property("count").toInt(),1);
        dispatch("duplicate","personal_action",{{"action","notes.add"},{"data",QJsonObject{{"text","Duplicate"}}}});
        QTRY_VERIFY(std::any_of(requests.cbegin(),requests.cend(),[](auto r){return r.value("item").toObject().value("call_id")=="duplicate";}));QCOMPARE(media->personal()->notes().size(),1);
        voice->setEnabled(false);QVERIFY(!voice->noteDictation());QTRY_VERIFY(voice->released());
    }
    void capturePublicScreenshots(){
        const QString destination=qEnvironmentVariable("THINKSMART_PUBLIC_SCREENSHOTS");
        if(destination.isEmpty())QSKIP("Set THINKSMART_PUBLIC_SCREENSHOTS to render public demonstration screenshots");
        QVERIFY(QDir().mkpath(destination));
        auto demo=[&](QObject *source,const QVariantMap &overrides){
            auto values=new QQmlPropertyMap(this);const auto meta=source->metaObject();
            for(int i=meta->propertyOffset();i<meta->propertyCount();++i){const auto property=meta->property(i);values->insert(property.name(),property.read(source));}
            for(auto i=overrides.begin();i!=overrides.end();++i)values->insert(i.key(),i.value());
            return values;
        };
        QVariantList hours;for(int i=0;i<6;i++)hours.append(QVariantMap{{"label",QString("%1:00").arg(14+i)},{"temperature_2m",17-i/2},{"condition","Partly cloudy"}});
        engine->rootContext()->setContextProperty("weather",demo(weather.get(),{{"location","London"},{"current",QVariantMap{{"temperature_2m",17},{"condition","Partly cloudy"},{"apparent_temperature",16},{"relative_humidity_2m",64},{"wind_speed_10m",7}}},{"hourly",hours},{"stale",false},{"status","Updated · demonstration data"}}));
        QVariantMap metrics;for(const auto &reading:QList<QPair<QString,QString>>{{"soc","72.4%"},{"solar","420 W"},{"batteryPower","180 W"},{"dcLoad","95 W"},{"acLoad","145 W"},{"voltage","13.2 V"},{"current","13.6 A"},{"yieldToday","1.8 kWh"},{"yieldYesterday","2.4 kWh"}})
            metrics.insert(reading.first,QVariantMap{{"available",true},{"value",reading.first=="soc"?72.4:reading.first=="batteryPower"?180.:0.},{"text",reading.second},{"age","Just now"},{"when","Demonstration data"},{"stale",false}});
        engine->rootContext()->setContextProperty("energy",demo(energy.get(),{{"metrics",metrics},{"hasData",true},{"stale",false},{"problem",""},{"status","Demonstration data"},{"lastReport","Measurement age · Just now"},{"lastCheck","VRM check · Just now"}}));
        prepareWakeAssets();media->assistant()->setEnabled(true);QTRY_VERIFY(media->assistant()->wakeListening());
        screen->wake();media->setTheme("spring");
        const auto selected=qEnvironmentVariable("THINKSMART_PUBLIC_SCREENSHOT_SET").split(',',Qt::SkipEmptyParts);
        auto capture=[&](const QString &name,int width=1280,int height=800){if(!selected.isEmpty()&&!selected.contains(name))return;window->resize(width,height);QTest::qWait(350);QVERIFY(window->grabWindow().save(destination+"/"+name+".png"));};
        capture("home-landscape");capture("home-portrait",800,1280);
        window->resize(1280,800);media->setTheme("tide");media->openAppRequested("news");capture("news");
        media->setTheme("dusk");media->openAppRequested("chess");capture("chess");
        media->setTheme("spring");media->openAppRequested("assistant");capture("assistant");
        const auto recipe=media->recipes()->request({{"action","recipes.show"},{"title","Harissa cauliflower & lemon couscous"},
            {"left",QStringLiteral("**Serves 2 · 35 minutes**\n\n## Ingredients\n\n- [x] 1 small cauliflower, cut into florets\n- [ ] 400 g tin chickpeas, drained\n- [ ] 2 tbsp olive oil\n- [ ] 1 tbsp rose harissa\n- [ ] 150 g couscous\n- [ ] 200 ml hot vegetable stock\n- [ ] 1 lemon, zest and juice\n- [ ] 3 tbsp thick yoghurt\n- [ ] Parsley & toasted almonds")},
            {"right",QStringLiteral("## Method\n\n### 1. Roast\nHeat the oven to **220°C / 200°C fan**. Toss cauliflower and chickpeas with oil, harissa and salt. Roast **25 minutes**, turning halfway.\n\n### 2. Fluff\nCover couscous with hot stock for **5 minutes**. Fluff, then fold in lemon zest and parsley.\n\n### 3. Finish\nMix yoghurt with lemon juice. Spoon over the warm bowls and top with toasted almonds.")}});
        QVERIFY(recipe.value("ok").toBool());media->openAppRequested("recipes");capture("recipes");
        media->setTheme("autumn");QVERIFY(media->markets()->select("NVDA"));media->openAppRequested("markets");capture("markets");
        const auto requested=[&](const QString &name){return selected.isEmpty()||selected.contains(name);};
        media->setTheme("spring");
        if(requested("energy")){
            media->openAppRequested("solar");
            capture("energy");
        }
        if(requested("jellyfin")){
            media->openAppRequested("video");
            QTRY_VERIFY(!video->busy()&&video->items().size()==8);
            capture("jellyfin");
        }
        if(requested("bluetooth")){
            auto phone=media->phone();
            phone->m_adapter="/demo/adapter";
            phone->m_devices={QVariantMap{{"name","Demo phone"},{"path","/demo/phone"},{"connected",false}}};
            emit phone->changed();
            media->openAppRequested("music");
            QTRY_VERIFY(object("musicPhoneTab")&&object("musicPhoneTab")->property("visible").toBool());
            click("musicPhoneTab");
            capture("bluetooth");
        }
        if(requested("calls")){
            auto calls=media->calls();
            calls->m_peers={QVariantMap{{"id","demo"},{"name","Studio"},{"address","192.0.2.20"}}};
            calls->m_ready=true;
            emit calls->changed();
            media->openAppRequested("calls");
            capture("calls");
        }
        if(requested("cast")){
            QLocalServer receiver;
            QVERIFY(receiver.listen(directory.filePath("cast.sock")));
            media->openAppRequested("cast");
            QTRY_VERIFY(object("castStartButton")&&object("castStartButton")->property("enabled").toBool());
            capture("cast");
            media->openAppRequested("home");
        }
        if(requested("tvarchive")){
            media->openAppRequested("tvarchive");
            QTRY_COMPARE(object("tvArchiveList")->property("count").toInt(),1);
            auto archive=media->tvArchive();
            const auto series=archive->request({{"action","tvarchive.list"}}).value("items").toArray();
            QVERIFY(!series.isEmpty());
            archive->selectSeries(series.first().toObject().value("id").toString());
            QTRY_COMPARE(object("tvArchiveList")->property("count").toInt(),3);
            capture("tvarchive");
        }
        if(requested("iptv")){
            media->openAppRequested("iptv");
            QTRY_COMPARE(object("iptvChannels")->property("count").toInt(),1);
            capture("iptv");
        }
    }
    void captureMockup() {
        const QString destination=qEnvironmentVariable("THINKSMART_CAPTURE_DIR");
        if(destination.isEmpty())QSKIP("Set THINKSMART_CAPTURE_DIR to export design previews");
        QVERIFY(QDir().mkpath(destination));
        screen->wake();
        auto capture=[&](const QString &name,int width,int height) {
            window->resize(width,height);
            QTest::qWait(350);
            QVERIFY(window->grabWindow().save(destination+"/"+name+".png"));
        };
        const QString selected=qEnvironmentVariable("THINKSMART_CAPTURE_APP");
        if(selected=="personal"){
            media->toolRequest({{"action","notes.add"},{"data",QJsonObject{{"title","A thought for the weekend"},{"text","Take a walk if the weather clears.\nBring the camera and a flask of coffee."}}}});
            media->toolRequest({{"action","notes.add"},{"data",QJsonObject{{"title","To pick up"},{"text","Coffee beans, oat milk and something for dinner."}}}});
            media->toolRequest({{"action","routine.save"},{"data",QJsonObject{{"id","evening"},{"title","Evening radio"},{"steps",QJsonArray{QJsonObject{{"action","theme.apply"},{"id","autumn"}},QJsonObject{{"action","media.volume"},{"percent",30}},QJsonObject{{"action","radio.play"},{"id","radio4"}}}}}}});
            media->toolRequest({{"action","schedule.save"},{"data",QJsonObject{{"title","Weekday radio"},{"time","09:00"},{"weekdays",QJsonArray{1,2,3,4,5}},{"routineId","evening"}}}});
            media->openAppRequested("notes");
            capture("notes-landscape",1280,800);capture("notes-portrait",800,1280);
            click("personalSection1");capture("routines-landscape",1280,800);
            click("personalSection2");capture("schedules-portrait",800,1280);return;
        }
        if(selected=="chess"){
            media->openAppRequested("chess");
            capture("chess-landscape",1280,800);capture("chess-portrait",800,1280);
            media->setTheme("autumn");capture("chess-autumn",1280,800);media->setTheme("tide");capture("chess-tide",1280,800);
            chessGame->setRating(1600);chessGame->switchSides();QTRY_COMPARE(chessGame->moveCount(),1);
            capture("chess-black-landscape",1280,800);capture("chess-black-portrait",800,1280);return;
        }
        if(selected=="news"){
            object("dashboardPages")->setProperty("currentIndex",media->dashboardPages().indexOf("news"));
            capture("news-landscape",1280,800);capture("news-portrait",800,1280);
            hackerNews->openStory(0);hackerNews->toggleReplies("201");
            capture("hn-discussion-landscape",1280,800);capture("hn-discussion-portrait",800,1280);return;
        }
        if(!selected.isEmpty()){
            if(selected=="assistant"){
                media->assistant()->setEnabled(true);
                const auto model=qEnvironmentVariable("THINKSMART_CAPTURE_MODEL");if(!model.isEmpty())media->assistant()->setModel(model);
            }
            window->setProperty("selectedApp",selected);
            if(selected=="video"&&video->configured()){video->refresh();QTRY_VERIFY_WITH_TIMEOUT(!video->busy(),15000);QTest::qWait(1000);}
            capture(selected+"-landscape",1280,800);capture(selected+"-portrait",800,1280);
            if(selected=="video"){video->inspect(0);capture("video-details-landscape",1280,800);capture("video-details-portrait",800,1280);}
            if(selected=="assistant"){
                auto core=object("assistantCore");core->setProperty("active",true);core->setProperty("animate",false);core->setProperty("mode","speaking");core->setProperty("level",0.8);core->setProperty("phase",4.2);
                capture("assistant-field-detail",1280,800);
                media->setTheme("tide");capture("assistant-tide",1280,800);media->setTheme("autumn");capture("assistant-autumn",1280,800);media->setTheme("ember");
                object("assistantPage")->setProperty("tab","settings");capture("assistant-settings-landscape",1280,800);capture("assistant-settings-portrait",800,1280);}
            return;
        }
        capture("dashboard-ember-landscape",1280,800);
        capture("dashboard-ember-portrait",800,1280);
        object("dashboardPages")->setProperty("currentIndex",media->dashboardPages().indexOf("news"));
        capture("more-apps-landscape",1280,800);
        capture("more-apps-portrait",800,1280);
        object("dashboardPages")->setProperty("currentIndex",media->dashboardPages().indexOf("home"));
        media->setTheme("tide");
        capture("dashboard-tide-landscape",1280,800);
        media->setTheme("autumn");
        capture("dashboard-autumn-landscape",1280,800);
        for(const auto &theme:{"autumn","spring","dusk"}){
            media->setTheme(theme);
            capture(QString("dashboard-%1-landscape").arg(theme),1280,800);
        }
        capture("dashboard-dusk-portrait",800,1280);
        media->setTheme("ember");
        window->setProperty("selectedApp","assistant");
        capture("assistant-motion-preview",1280,800);
    }
    void cleanup() {
        const auto savedWarnings=warnings;
        engine.reset();chessGame.reset();headlines.reset();hackerNews.reset();weather.reset();radio.reset();music.reset();video.reset();musicFixture.reset();videoFixture.reset();energy.reset();media.reset();screen.reset();window=nullptr;
        QVERIFY2(savedWarnings.isEmpty(),qPrintable(savedWarnings.join('\n')));
    }
    void cleanupTestCase() {helper.terminate();QVERIFY(helper.waitForFinished(3000));}
};
int main(int argc,char **argv){
    QTemporaryDir keyboardConfig;qputenv("XDG_CONFIG_HOME",keyboardConfig.path().toUtf8());
    bool keyboard=false;for(int i=1;i<argc;i++)if(QByteArray(argv[i])=="wifiDialogKeyboardAndSavedPreferences"||QByteArray(argv[i])=="marketsKeyboard"||QByteArray(argv[i])=="gamesControllerBrowsesLaunchesAndRespectsDialogs")keyboard=true;
    qputenv("QT_IM_MODULE",keyboard?"qtvirtualkeyboard":"none");qputenv("QT_VIRTUALKEYBOARD_DESKTOP_DISABLE","1");
    QGuiApplication app(argc,argv);HomeUiTests tests;return QTest::qExec(&tests,argc,argv);
}
#include "home-ui-tests.moc"
