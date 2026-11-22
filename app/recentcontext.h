#pragma once
#include <QJsonArray>
#include <QList>
#include <QString>

// Ephemeral text only. All times are monotonic milliseconds from the owner.
// No filesystem, audio, provider IDs or executable tool calls enter the history.
class RecentContext {
public:
    static constexpr qint64 LifetimeMs=15*60*1000;
    static constexpr int MaxExchanges=2,MaxTextBytes=768,MaxContextBytes=4096;
    void beginSession();
    void clear();
    void input(const QString &id);
    QString latestInput()const;
    void inputText(const QString &id,const QString &text,bool delta=false);
    void beginReply(const QString &id);
    void replyText(const QString &id,const QString &text,bool delta=true);
    void completeReply(const QString &id,qint64 now);
    void cancelReply(const QString &id);
    bool completed(const QString &id)const;
    void finishSession(bool keep,qint64 now);
    void expire(qint64 now);
    qint64 nextExpiryMs(qint64 now)const;
    QJsonArray history(qint64 now)const;
    QString instructions(qint64 now)const;
private:
    static QString clipped(const QString &text);
    struct Input {QString id,text;};
    struct Reply {QString id,input,text;qint64 completedAt=-1;bool cancelled=false;};
    struct Exchange {QString user,assistant;qint64 at;};
    QList<Input> inputs;
    QList<Reply> replies;
    QList<Exchange> saved;
};
