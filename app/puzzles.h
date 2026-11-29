#pragma once
#include <QObject>
#include "game2048.h"
#include "wordguess.h"
#include "crosswordgame.h"
#include "synonymquiz.h"
#include "wordfall.h"
#include "twentyquestions.h"
#include <QImage>
#include <QJsonObject>
#include <QQuickPaintedItem>
#include <QVariantList>
#include <memory>

class PuzzlesClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool choosing READ choosing NOTIFY changed)
    Q_PROPERTY(bool keepAwake READ keepAwake WRITE setKeepAwake NOTIFY changed)
    Q_PROPERTY(Game2048 *tiles READ tiles CONSTANT)
    Q_PROPERTY(WordGuess *words READ words CONSTANT)
    Q_PROPERTY(CrosswordGame *links READ links CONSTANT)
    Q_PROPERTY(CrosswordGame *codeword READ codeword CONSTANT)
    Q_PROPERTY(SynonymQuiz *synonyms READ synonyms CONSTANT)
    Q_PROPERTY(WordFall *fall READ fall CONSTANT)
    Q_PROPERTY(TwentyQuestions *quiz READ quiz CONSTANT)
    Q_PROPERTY(QVariantList games READ games NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(QString gameId READ gameId NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(int order READ order NOTIFY changed)
    Q_PROPERTY(int number READ number WRITE setNumber NOTIFY changed)
    Q_PROPERTY(bool pencil READ pencil WRITE setPencil NOTIFY changed)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY changed)
    Q_PROPERTY(int presetIndex READ presetIndex NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(bool completed READ completed NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString licence READ licence CONSTANT)
public:
    explicit PuzzlesClient(QObject *parent=nullptr);
    ~PuzzlesClient() override;
    bool active() const; void setActive(bool value);
    bool busy() const; bool ready() const;
    bool choosing() const;
    bool keepAwake() const; void setKeepAwake(bool value);
    Game2048 *tiles();
    WordGuess *words();
    CrosswordGame *links();
    CrosswordGame *codeword();
    SynonymQuiz *synonyms();
    WordFall *fall();
    TwentyQuestions *quiz();
    QVariantList games() const;
    Q_INVOKABLE void showSelection();
    QString gameId() const; QString title() const; int order() const;
    int number() const; void setNumber(int value);
    bool pencil() const; void setPencil(bool value);
    QVariantList presets() const; int presetIndex() const;
    bool canUndo() const; bool canRedo() const; bool completed() const;
    QString error() const;
    QString licence() const;
    QImage image() const;
    QJsonObject snapshot() const;
    Q_INVOKABLE void selectGame(const QString &id);
    Q_INVOKABLE void newGame(int preset=-1);
    Q_INVOKABLE void tap(qreal x,qreal y,int action=-1);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    void setPalette(const QVariantMap &palette);
signals:
    void changed();
    void boardChanged();
private:
    struct Impl;
    std::unique_ptr<Impl> d;
    void load();
    void save();
    void redraw();
    void history(bool redo);
};

class PuzzleBoard : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(PuzzlesClient *client READ client WRITE setClient NOTIFY clientChanged)
    Q_PROPERTY(QVariantMap palette READ palette WRITE setPalette NOTIFY paletteChanged)
public:
    explicit PuzzleBoard(QQuickItem *parent=nullptr);
    PuzzlesClient *client() const { return m_client; }
    void setClient(PuzzlesClient *client);
    QVariantMap palette() const { return m_palette; }
    void setPalette(const QVariantMap &palette);
    void paint(QPainter *painter) override;
signals:
    void clientChanged();
    void paletteChanged();
private:
    PuzzlesClient *m_client=nullptr;
    QVariantMap m_palette;
    QImage m_image;
};
