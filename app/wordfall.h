#pragma once
#include <QObject>
#include <QJsonObject>
#include <QVariantList>
#include <QPointF>
#include <QElapsedTimer>
#include <array>

class QTimer;
class WordFall : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool endless READ endless WRITE setEndless NOTIFY changed)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(bool titan READ titan NOTIFY changed)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY changed)
    Q_PROPERTY(bool finished READ finished NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canShuffle READ canShuffle NOTIFY changed)
    Q_PROPERTY(int shufflesLeft READ shufflesLeft NOTIFY changed)
    Q_PROPERTY(int dropInterval READ dropInterval NOTIFY changed)
    Q_PROPERTY(int score READ score NOTIFY changed)
    Q_PROPERTY(int best READ best NOTIFY changed)
    Q_PROPERTY(int tilesLeft READ tilesLeft NOTIFY changed)
    Q_PROPERTY(QString word READ word NOTIFY changed)
    Q_PROPERTY(int selectionScore READ selectionScore NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString instructions READ instructions NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(QVariantList selection READ selection NOTIFY changed)
public:
    explicit WordFall(QObject *parent=nullptr);
    void setActive(bool active);
    bool ready()const{return current().ready&&!m_invalid;}
    bool endless()const;
    bool titan()const;
    QString mode()const;
    void setMode(const QString &value);
    void setEndless(bool value);
    bool paused()const{return m_paused;}
    void setPaused(bool value);
    bool finished()const;
    bool canUndo()const{return ready()&&!current().undo.isEmpty();}
    bool canShuffle()const{return ready()&&shufflesLeft()>0&&tilesLeft()>=3&&(!endless()||!finished());}
    int shufflesLeft()const{return 6-current().shufflesUsed;}
    int dropInterval()const;
    int score()const{return current().state.score;}
    int best()const{return current().best;}
    int tilesLeft()const{return current().state.board.size()-current().state.board.count('.');}
    QString word()const;
    int selectionScore()const{return titan()?(m_path.size()>=3?int(m_path.size()):0):wordScore(selectionPattern());}
    QString status()const;
    QString message()const;
    QString instructions()const;
    QString error()const{return m_error;}
    QVariantList cells()const;
    QVariantList selection()const;
    Q_INVOKABLE void begin(int index);
    Q_INVOKABLE void append(int index);
    Q_INVOKABLE void tap(int index);
    Q_INVOKABLE void pointerPress(qreal x,qreal y);
    Q_INVOKABLE void pointerMove(qreal x,qreal y);
    Q_INVOKABLE void pointerRelease(qreal x,qreal y);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void submit();
    Q_INVOKABLE void newGame();
    Q_INVOKABLE void retry();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void hint();
    Q_INVOKABLE void shuffle();
    static int letterValue(QChar letter);
    static int wordScore(const QString &word);
signals:
    void changed();
private slots:
    void dropLetter();
private:
    friend class WordFallTests;
    struct State {QString board,lastWord,lastPattern;int score=0,lastPoints=0,words=0,shufflePenalty=0,lastBonus=0;bool over=false;};
    // Shuffle uses belong to the round, so Undo cannot refund the allowance.
    struct Session {State state;QString initial;QList<State> undo;int best=0,shufflesUsed=0;qint64 activeMs=0;bool ready=false;};
    enum class Mode {Normal,Endless,Titan};
    std::array<Session,3> m_sessions;
    Mode m_mode=Mode::Normal;
    QList<int> m_path,m_available;
    QTimer *m_timer;
    QElapsedTimer m_playClock;
    QPointF m_pressPoint,m_lastPoint,m_touchOffset;
    QPoint m_pendingStep;
    int m_pressedIndex=-1,m_dragSteps=0;
    bool m_pointerDown=false,m_dragging=false;
    bool m_active=false,m_loaded=false,m_invalid=false,m_paused=true;
    QString m_error,m_notice;
    mutable QString m_matchPattern,m_matchWord;
    Session &current(){return m_sessions[int(m_mode)];}
    const Session &current()const{return m_sessions[int(m_mode)];}
    bool allowed()const;
    bool playing()const;
    int clearBonus()const;
    void refresh();
    void updateTimer();
    qint64 activeMs()const;
    void stopClock();
    void resetPointer();
    void tracePoint(const QPointF &point);
    void checkpoint();
    void load();
    void save();
    QString selectionPattern()const;
    static QChar randomLetter();
    static QChar randomTile();
    static bool wildcardForRoll(int roll);
    static QChar letterForRoll(int roll);
    static QString freshBoard(bool endless);
    static void compact(QString &board);
    static QList<int> findWord(const QString &board);
    static bool validBoard(const QString &board);
    static QJsonObject encode(const State &state);
    static bool decode(const QJsonObject &json,State &state,bool titan=false);
};
