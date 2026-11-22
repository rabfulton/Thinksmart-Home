#pragma once
#include "videoplayer.h"
#include <QObject>
#include <QLocalSocket>
#include <QTimer>
#include <QJsonObject>

// No receiver, socket connection, media engine or polling while idle/disabled.
class ScreenCast:public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool streaming READ streaming NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(VideoPlayer *player READ player CONSTANT)
public:
    explicit ScreenCast(QObject *parent=nullptr);
    ~ScreenCast();
    bool enabled()const{return m_enabled;}
    bool available()const;
    bool busy()const{return m_state=="preparing"||m_state=="advertising"||m_state=="pairing"||m_state=="connecting"||m_state=="streaming"||m_state=="restoring";}
    bool streaming()const{return m_state=="streaming";}
    QString state()const{return m_state;}
    QString status()const{return m_status;}
    QString name()const{return m_name;}
    VideoPlayer *player(){return &m_player;}
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void refresh(){emit changed();}
    void audioReady(bool ready);
    QJsonObject snapshot()const;
signals:
    void changed();
    void audioRequested();
private:
    static QString socketPath();
    void send(const QString &action);
    void read();
    void receive(const QJsonObject &value);
    void setState(const QString &state,const QString &status);
    void finish(const QString &message,bool error=false);
    void listen();
    bool m_enabled=false,m_rootStarted=false,m_closing=false;
    double m_lastPosition=-1;
    QString m_state="disabled",m_status="Screen Cast is disabled",m_name="ThinkSmart Screen",m_sdp;
    QByteArray m_input;
    QLocalSocket m_socket;
    QTimer m_heartbeat,m_deadline;
    VideoPlayer m_player;
#if defined(THINKSMART_CAST_TESTING) || defined(THINKSMART_VOICE_TESTING)
    friend class CastTests;
    friend class HomeUiTests;
#endif
};
