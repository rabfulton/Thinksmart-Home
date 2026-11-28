#pragma once
#include <QObject>
#include <QVariantList>
#include <QList>
#include <QJsonObject>
#include <array>

class Game2048 : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(qint64 score READ score NOTIFY changed)
    Q_PROPERTY(qint64 best READ best NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool won READ won NOTIFY changed)
    Q_PROPERTY(bool gameOver READ gameOver NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    enum Direction { Left,Right,Up,Down }; Q_ENUM(Direction)
    explicit Game2048(QObject *parent=nullptr):QObject(parent){}
    void setActive(bool active);
    QVariantList cells()const;
    qint64 score()const{return m_state.score;}
    qint64 best()const{return m_best;}
    bool ready()const{return m_ready;}
    bool won()const;
    bool gameOver()const;
    bool canUndo()const{return !m_undo.isEmpty();}
    bool canRedo()const{return !m_redo.isEmpty();}
    QString error()const{return m_error;}
    Q_INVOKABLE bool move(int direction);
    Q_INVOKABLE void newGame();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    QJsonObject snapshot()const;
    static QString path();
signals:
    void changed();
private:
    struct State {std::array<int,16> cells{};qint64 score=0;};
    State m_state;
    QList<State> m_undo,m_redo;
    qint64 m_best=0;
    bool m_active=false,m_loaded=false,m_ready=false,m_invalid=false;
    QString m_error;
    bool allowed()const;
    void spawn();
    void save();
    void load();
    static QJsonObject encode(const State &state);
    static bool decode(const QJsonObject &json,State &state);
};
