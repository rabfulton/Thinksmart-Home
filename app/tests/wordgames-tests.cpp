#include "../crosswordgame.h"
#include "../synonymquiz.h"
#include "../wordgamedata.h"
#include "../englishwords.h"
#include "../deviceconfig.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>

class WordGamesTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    void write(const QString &path,const QByteArray &data){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(data),data.size());}
    QJsonObject state(const QString &game){QFile f(WordGameData::savePath(game));if(!f.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(f.readAll()).object();}
    QJsonObject puzzle(const QString &game){QString error;for(auto v:WordGameData::pack(game,error))if(v.toObject().value("id")==state(game).value("pack"))return v.toObject();return {};}
    void type(CrosswordGame &g,const QString &word){for(QChar c:word)g.typeLetter(QString(c));}
private slots:
    void init(){
        QVERIFY(dir.isValid());QDir(dir.filePath("puzzles")).removeRecursively();
        qputenv("THINKSMART_PUZZLES_DIR",dir.filePath("puzzles").toUtf8());qputenv("THINKSMART_DEVICE_CONFIG",dir.filePath("device.json").toUtf8());qputenv("THINKSMART_DASHBOARD_CONFIG",dir.filePath("dashboard.json").toUtf8());
        write(DeviceConfig::path(),R"({"modules":{"puzzles":true}})");DeviceConfig::reload();
    }
    void disabledDoesNotStartOrWrite(){
        write(DeviceConfig::path(),"{}");DeviceConfig::reload();CrosswordGame links(false),code(true);SynonymQuiz quiz;
        for(auto g:{&links,&code}){g->setActive(true);g->newGame();g->hint();g->typeLetter("a");g->submit();QVERIFY(!g->ready());}
        quiz.setActive(true);quiz.next();quiz.answer(0);QVERIFY(!quiz.ready());QVERIFY(!QDir(dir.filePath("puzzles")).exists());
    }
    void layoutsHaveOnlyIntendedWordsAndAreConnected(){
        QString error;QVERIFY(EnglishWords::instance().load(error));
        for(const auto &game:{QString("letterlinks"),QString("codeword")}){
            const auto pack=WordGameData::pack(game,error);QCOMPARE(pack.size(),64);
            for(auto value:pack){const auto p=value.toObject();const int w=p.value("columns").toInt(),h=p.value("rows").toInt();const auto grid=p.value("grid").toString();
                QVERIFY(w>0&&w<=11&&h>0&&h<=11);QCOMPARE(grid.size(),w*h);QSet<QString> slotKeys;
                for(auto s:p.value("words").toArray()){auto word=s.toObject();const auto text=word.value("word").toString();QVERIFY(EnglishWords::instance().contains(text));int x=word.value("x").toInt(),y=word.value("y").toInt(),dx=word.value("dx").toInt(),dy=word.value("dy").toInt();
                    slotKeys.insert(QString("%1,%2,%3,%4").arg(x).arg(y).arg(dx).arg(dy));
                    QSet<QChar> used;for(int i=0;i<text.size();++i){QCOMPARE(grid[(y+i*dy)*w+x+i*dx],text[i]);if(game=="letterlinks"){QVERIFY(p.value("letters").toString().contains(text[i]));QVERIFY(!used.contains(text[i]));used.insert(text[i]);}}
                }
                int runs=0;for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(grid[y*w+x]!='.')for(auto d:{QPoint(1,0),QPoint(0,1)}){
                    if((x-d.x()>=0&&y-d.y()>=0)&&grid[(y-d.y())*w+x-d.x()]!='.')continue;
                    int n=0;for(int xx=x,yy=y;xx<w&&yy<h&&grid[yy*w+xx]!='.';xx+=d.x(),yy+=d.y())++n;
                    if(n>=2){QVERIFY(slotKeys.contains(QString("%1,%2,%3,%4").arg(x).arg(y).arg(d.x()).arg(d.y())));++runs;}
                }QCOMPARE(runs,slotKeys.size());
                QSet<int> seen;QList<int> todo;for(int i=0;i<grid.size();++i)if(grid[i]!='.'){todo<<i;break;}
                while(!todo.isEmpty()){int i=todo.takeLast();if(seen.contains(i))continue;seen.insert(i);for(auto d:{QPoint(1,0),QPoint(-1,0),QPoint(0,1),QPoint(0,-1)}){int x=i%w+d.x(),y=i/w+d.y();if(x>=0&&y>=0&&x<w&&y<h&&grid[y*w+x]!='.')todo<<y*w+x;}}
                QCOMPARE(seen.size(),grid.size()-grid.count('.'));
            }
        }
    }
    void letterLinksWordsBonusesAndResume(){
        CrosswordGame game(false);game.setActive(true);QVERIFY(game.ready());const auto p=puzzle("letterlinks");QVERIFY(!p.isEmpty());const auto word=p.value("words").toArray()[0].toObject().value("word").toString();
        type(game,word);game.typeLetter(word.left(1));QCOMPARE(game.draft(),word.toUpper());game.submit();QVERIFY(state("letterlinks").value("found").toArray().contains(word));
        QStringList targets;for(auto v:p.value("words").toArray())targets<<v.toObject().value("word").toString();
        QFile words(":/wordlists/english-gb.txt");QVERIFY(words.open(QIODevice::ReadOnly));QString bonus;
        for(const auto &candidate:QString::fromLatin1(words.readAll()).split('\n')){if(candidate.size()<3||candidate.size()>6||targets.contains(candidate))continue;QSet<QChar> used;bool valid=true;for(QChar c:candidate){if(!game.letters().contains(QString(c).toUpper())||used.contains(c)){valid=false;break;}used.insert(c);}if(valid){bonus=candidate;break;}}
        QVERIFY(!bonus.isEmpty());type(game,bonus);game.submit();QVERIFY(state("letterlinks").value("bonus").toArray().contains(bonus));
        type(game,word.left(3));const auto draft=game.draft();game.setActive(false);
        CrosswordGame restored(false);restored.setActive(true);QCOMPARE(restored.draft(),draft);QCOMPARE(restored.cells(),game.cells());
        restored.backspace();QVERIFY(restored.draft().isEmpty());QCOMPARE(state("letterlinks").value("draft").toString(),QString());
        CrosswordGame cleared(false);cleared.setActive(true);QVERIFY(cleared.draft().isEmpty());cleared.setActive(false);
        for(auto v:p.value("words").toArray()){auto w=v.toObject().value("word").toString();if(w==word)continue;type(restored,w);restored.submit();}QVERIFY(restored.finished());
        const auto before=state("letterlinks");restored.setActive(false);restored.newGame();QCOMPARE(state("letterlinks"),before);
    }
    void codewordAssignmentsUndoHintsAndResume(){
        CrosswordGame game(true);game.setActive(true);QVERIFY(game.ready());const auto p=puzzle("codeword");auto cells=game.cells();
        int cell=-1;for(int i=0;i<cells.size();++i)if(cells[i].toMap().value("open").toBool()&&!cells[i].toMap().value("given").toBool()){cell=i;break;}QVERIFY(cell>=0);
        game.selectCell(cell);const auto correct=p.value("grid").toString().mid(cell,1);const int code=game.selectedCode();game.typeLetter(correct);
        for(auto v:game.cells())if(v.toMap().value("code").toInt()==code)QCOMPARE(v.toMap().value("letter").toString(),correct.toUpper());
        const auto assigned=state("codeword").value("assigned");
        for(int i=0;i<cells.size();++i)if(cells[i].toMap().value("open").toBool()&&!cells[i].toMap().value("given").toBool()&&cells[i].toMap().value("code").toInt()!=code){game.selectCell(i);game.typeLetter(correct);QCOMPARE(state("codeword").value("assigned"),assigned);QVERIFY(game.message().contains("already assigned"));break;}
        game.selectCell(cell);game.backspace();game.undo();QCOMPARE(state("codeword").value("assigned"),assigned);
        game.setActive(false);CrosswordGame restored(true);restored.setActive(true);QCOMPARE(restored.cells(),game.cells());QVERIFY(restored.canUndo());
        cells=restored.cells();for(int i=0;i<cells.size();++i)if(cells[i].toMap().value("given").toBool()){restored.selectCell(i);auto before=state("codeword").value("assigned");restored.typeLetter("z");QCOMPARE(state("codeword").value("assigned"),before);break;}
        int hints=0;while(!restored.finished()&&hints<26){restored.hint();++hints;}QVERIFY(restored.finished());QVERIFY(hints<26);restored.undo();QVERIFY(!restored.finished());
    }
    void addedCodewordCluesPreserveProgressAndUndo(){
        QString error;const auto pack=WordGameData::pack("codeword",error);int checked=0;
        QDir().mkpath(dir.filePath("puzzles"));const QString alphabet="abcdefghijklmnopqrstuvwxyz";
        for(auto value:pack){
            const auto p=value.toObject();if(!p.contains("previousGivens"))continue;++checked;
            const auto old=p.value("previousGivens").toString(),givens=p.value("givens").toString(),grid=p.value("grid").toString();
            QString added,editable;for(QChar c:alphabet){if(givens.contains(c)&&!old.contains(c))added+=c;if(grid.contains(c)&&!givens.contains(c))editable+=c;}
            QVERIFY(!added.isEmpty());QVERIFY(editable.size()>=2);for(QChar c:old)QVERIFY(givens.contains(c));
            const QChar fixed=added[0],kept=editable[0],displaced=editable[1];
            QString assigned(26,'_');for(QChar c:old)assigned[alphabet.indexOf(c)]=c;assigned[alphabet.indexOf(kept)]=kept;
            auto wrong=assigned;wrong[alphabet.indexOf(displaced)]=fixed;
            for(QChar c:alphabet)if(!wrong.contains(c)){wrong[alphabet.indexOf(fixed)]=c;break;}
            QJsonObject legacy{{"version",1},{"pack",p.value("id")},{"recent",QJsonArray()},{"alphabet",alphabet},{"assigned",wrong},{"selected",alphabet.indexOf(kept)+1},{"undo",QJsonArray{assigned,wrong}}};
            write(WordGameData::savePath("codeword"),QJsonDocument(legacy).toJson());
            CrosswordGame game(true);game.setActive(true);QVERIFY2(game.ready(),qPrintable(game.error()));QCOMPARE(state("codeword"),legacy);
            auto check=[&](CrosswordGame &g){int i=0;for(auto value:g.cells()){
                const auto cell=value.toMap();const QChar c=grid[i++];if(c=='.')continue;
                if(givens.contains(c)){QVERIFY(cell.value("given").toBool());QCOMPARE(cell.value("letter").toString(),QString(c).toUpper());}
                if(c==kept)QCOMPARE(cell.value("letter").toString(),QString(kept).toUpper());
                if(c==displaced)QVERIFY(cell.value("letter").toString().isEmpty());
            }};
            check(game);game.undo();check(game);game.undo();check(game);game.setActive(false);
            CrosswordGame restored(true);restored.setActive(true);QVERIFY(restored.ready());check(restored);restored.setActive(false);
            auto damaged=state("codeword");QCOMPARE(damaged.value("givens").toString(),givens);
            auto damagedAssignment=damaged.value("assigned").toString();damagedAssignment[alphabet.indexOf(fixed)]='_';damaged.insert("assigned",damagedAssignment);
            write(WordGameData::savePath("codeword"),QJsonDocument(damaged).toJson());
            CrosswordGame damagedCurrent(true);damagedCurrent.setActive(true);QVERIFY(!damagedCurrent.ready());QCOMPARE(state("codeword"),damaged);
            // New clues must not hide corruption of the original fixed clues.
            wrong[alphabet.indexOf(old[0])]='_';legacy.insert("assigned",wrong);
            write(WordGameData::savePath("codeword"),QJsonDocument(legacy).toJson());
            CrosswordGame rejected(true);rejected.setActive(true);QVERIFY(!rejected.ready());QCOMPARE(state("codeword"),legacy);
        }
        QCOMPARE(checked,6);
    }
    void synonymsOneAnswerAndResume(){
        SynonymQuiz quiz;quiz.setActive(true);QVERIFY(quiz.ready());QCOMPARE(quiz.options().size(),4);QVERIFY(!quiz.answered());
        QString error;QJsonObject q;for(auto v:WordGameData::pack("synonyms",error))if(v.toObject().value("id")==state("synonyms").value("question"))q=v.toObject();QVERIFY(!q.isEmpty());
        const auto options=quiz.options();int correct=-1;QSet<QString> unique;for(int i=0;i<4;++i){auto text=options[i].toMap().value("text").toString();unique.insert(text);if(text==q.value("correct").toString())correct=i;}QCOMPARE(unique.size(),4);QVERIFY(correct>=0);
        quiz.answer(correct);QVERIFY(quiz.answered());QVERIFY(quiz.explanation().contains(q.value("definition").toString()));QCOMPARE(state("synonyms").value("correct").toInt(),1);
        quiz.answer((correct+1)%4);QCOMPARE(state("synonyms").value("total").toInt(),1);quiz.setActive(false);
        SynonymQuiz resumed;resumed.setActive(true);QVERIFY(resumed.answered());QCOMPARE(resumed.word(),quiz.word());QCOMPARE(resumed.options(),quiz.options());resumed.next();QVERIFY(!resumed.answered());QVERIFY(resumed.word()!=quiz.word());
    }
    void damagedProgressNeedsExplicitNew(){
        QDir().mkpath(dir.filePath("puzzles"));write(WordGameData::savePath("codeword"),"broken");CrosswordGame game(true);game.setActive(true);QVERIFY(!game.ready());QVERIFY(!game.error().isEmpty());game.hint();QVERIFY(state("codeword").isEmpty());game.newGame();QVERIFY(game.ready());QVERIFY(QFile::exists(WordGameData::savePath("codeword")+".invalid"));
        write(WordGameData::savePath("synonyms"),R"({"version":1,"correct":-9,"total":-1})");SynonymQuiz quiz;quiz.setActive(true);QVERIFY(!quiz.ready());quiz.next();QVERIFY(quiz.ready());QVERIFY(!quiz.answered());QCOMPARE(state("synonyms").value("total").toInt(),0);QVERIFY(QFile::exists(WordGameData::savePath("synonyms")+".invalid"));
    }
};
QTEST_MAIN(WordGamesTests)
#include "wordgames-tests.moc"
