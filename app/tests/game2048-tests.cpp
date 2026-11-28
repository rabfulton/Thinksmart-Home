#include "../game2048.h"
#include "../deviceconfig.h"
#include <QtTest>
#include <QTemporaryDir>
#include <algorithm>

class Game2048Tests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &path,const QByteArray &data){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(data),data.size());}
    QByteArray saved(){QFile f(Game2048::path());if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();}
    void fixture(const QList<int> &cells,qint64 score=0){QJsonArray array;for(int n:cells)array.append(n);write(Game2048::path(),QJsonDocument(QJsonObject{{"version",1},{"cells",array},{"score",double(score)},{"best",double(score)},{"undo",QJsonArray{}},{"redo",QJsonArray{}}}).toJson());}
private slots:
    void init(){
        QVERIFY(dir.isValid());qputenv("THINKSMART_PUZZLES_DIR",dir.path().toUtf8());QFile::remove(Game2048::path());
        qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("dashboard.json").toUtf8());write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();
    }
    void mergesEachTileOnce_data(){QTest::addColumn<int>("direction");for(int n=0;n<4;++n)QTest::newRow(qPrintable(QString::number(n)))<<n;}
    void mergesEachTileOnce(){
        QFETCH(int,direction);
        auto index=[&](int i){return direction==0?i:direction==1?3-i:direction==2?i*4:(3-i)*4;};
        QList<int> cells(16,0);const QList<int> numbers{2,2,4,4};for(int i=0;i<4;++i)cells[index(i)]=numbers[i];fixture(cells,20);
        Game2048 game;game.setActive(true);QVERIFY(game.move(direction));QCOMPARE(game.score(),32);QCOMPARE(game.cells()[index(0)].toInt(),4);QCOMPARE(game.cells()[index(1)].toInt(),8);
        const auto moved=game.cells();QCOMPARE(std::count_if(moved.begin(),moved.end(),[](const QVariant &n){return n.toInt()!=0;}),3); // Two merged tiles and exactly one spawn.
        game.undo();for(int i=0;i<16;++i)QCOMPARE(game.cells()[i].toInt(),cells[i]);QCOMPARE(game.score(),20);QCOMPARE(game.best(),32);
        game.redo();QCOMPARE(game.cells(),moved);game.setActive(false);
        Game2048 restored;restored.setActive(true);QCOMPARE(restored.cells(),moved);QCOMPARE(restored.score(),32);QCOMPARE(restored.best(),32);QVERIFY(restored.canUndo());
    }
    void blockedMovesWinAndGameOver(){
        fixture({2,4,8,16,2,4,8,16,2,4,8,16,2,4,8,16});Game2048 blocked;blocked.setActive(true);auto bytes=saved();QVERIFY(!blocked.move(Game2048::Left));QCOMPARE(saved(),bytes);QVERIFY(!blocked.canUndo());QVERIFY(!blocked.gameOver());
        fixture({2,4,2,4,4,2,4,2,2,4,2,4,4,2,4,2048});Game2048 ended;ended.setActive(true);QVERIFY(ended.won());QVERIFY(ended.gameOver());for(int n=0;n<4;++n)QVERIFY(!ended.move(n));
    }
    void startsWithTwoTilesAndDisabledDoesNothing(){
        Game2048 game;game.setActive(true);const auto cells=game.cells();QCOMPARE(std::count_if(cells.begin(),cells.end(),[](const QVariant &v){return v.toInt()!=0;}),2);
        const auto bytes=saved();game.setActive(false);game.newGame();game.move(0);QCOMPARE(saved(),bytes);
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();Game2048 disabled;disabled.setActive(true);disabled.newGame();QVERIFY(!disabled.ready());QCOMPARE(saved(),bytes);
    }
    void damagedSaveRequiresExplicitReplacement(){
        write(Game2048::path(),"damaged");Game2048 game;game.setActive(true);QVERIFY(!game.ready());QVERIFY(!game.error().isEmpty());QCOMPARE(saved(),QByteArray("damaged"));game.newGame();QVERIFY(game.ready());QVERIFY(game.error().isEmpty());QFile backup(Game2048::path()+".invalid");QVERIFY(backup.open(QIODevice::ReadOnly));QCOMPARE(backup.readAll(),QByteArray("damaged"));
    }
};
QTEST_MAIN(Game2048Tests)
#include "game2048-tests.moc"
