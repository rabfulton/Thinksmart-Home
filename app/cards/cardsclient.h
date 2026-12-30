#pragma once
#include "blackjackcoach.h"
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class CardsClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QVariantMap preferences READ preferences NOTIFY changed)
public:
    CardsClient();
    ~CardsClient() override;
    bool active() const { return m_active; }
    void setActive(bool active);
    QString problem() const { return m_problem; }
    QVariantMap state() const;
    QVariantMap preferences() const { return m_prefs; }
    Q_INVOKABLE void preference(const QString &key, int value);
    Q_INVOKABLE void open(const QString &id);
    Q_INVOKABLE void menu();
    Q_INVOKABLE void start(int seed, int variant);
    Q_INVOKABLE bool act(const QVariantList &move);
    Q_INVOKABLE QVariantList targets(int from, int at) const;
    Q_INVOKABLE QVariantList hint() const;
    Q_INVOKABLE QVariantMap cribHint() const;
    Q_INVOKABLE void requestAdvice(int decision);
    Q_INVOKABLE void retryMistake();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void finish();
    QJsonObject snapshot() const;
signals:
    void changed();
    void adviceReady(const QVariantMap &row);
    void correctionReady(const QVariantMap &row);

private:
    bool usable() const;
    bool restore(const QByteArray &data, const QString &id);
    void save();
    void dirty();
    void scheduleSave();
    void evaluate(const Cards::Game &source, int decision, int action, bool retry = false);
    void cancelAdvice();
    QString path(const QString &id) const;
    bool m_active = false, m_dirty = false;
    QString m_problem;
    QVariantMap m_prefs;
    Cards::Game game;
    QList<Cards::Move> moves, undone;
    int legacyHeartsMoves = 0;
    int wins = 0, played = 0, streak = 0;
    quint64 adviceRequest = 0;
    Cards::BlackjackTraining training;
    bool grading = false;
    QTimer timer;
};
