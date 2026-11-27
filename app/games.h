#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QJsonObject>
#include <QVariantList>
#include <QFileSystemWatcher>
#include <QSet>

// Trusted installed catalogue; idle hotplug notifications do not run an input engine.
class GamesClient:public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString currentId READ currentId NOTIFY changed)
    Q_PROPERTY(QVariantList games READ games NOTIFY changed)
    Q_PROPERTY(QVariantMap input READ input NOTIFY inputChanged)
    Q_PROPERTY(bool controllerConnected READ controllerConnected NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
public:
    explicit GamesClient(QObject *parent=nullptr);
    ~GamesClient();
    bool enabled()const{return m_enabled;}
    bool busy()const{return !m_current.isEmpty();}
    QString status()const{return m_status;}
    QString currentId()const{return m_current;}
    QVariantList games()const{return m_games;}
    QVariantMap input()const{return m_input;}
    bool controllerConnected()const{return m_controllerConnected;}
    QString problem()const{return m_problem;}
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void play(const QString &id);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void setTesting(bool active);
    Q_INVOKABLE void setActive(bool active);
    void audioReady(bool ready);
    QJsonObject snapshot()const;
signals:
    void changed();
    void inputChanged();
    void audioRequested();
    void gameEnded();
    void navigationAction(const QString &action);
    void controllerArrived();
private:
#ifdef THINKSMART_VOICE_TESTING
    friend class HomeUiTests;
#endif
    QString root()const;
    void updateMonitor();
    void updateControllerWatch();
    bool checkController();
    QString inputPath()const;
    QString nodePath()const;
    static bool capability(const QByteArray &value,int bit);
    void finish(const QString &message);
    QString historyPath()const;
    void sortRecentlyPlayed();
    void recordPlayed();
    void handleInput(const QVariantMap &input);
    void resetNavigation();
    bool m_enabled=false,m_testing=false,m_stopping=false,m_active=false,m_controllerConnected=false;
    QString m_current,m_status="Games disabled",m_problem;
    QVariantList m_games;
    QVariantMap m_input;
    QProcess m_game,m_monitor;
    QTimer m_kill;
    QTimer m_navigationRepeat;
    QStringList m_recent;
    int m_navigationDirection=0;
    bool m_navigationArmed=false,m_navigationAccept=false,m_navigationBack=false,m_monitorStopping=false;
    QFileSystemWatcher m_controllerWatch;
    QSet<QString> m_controllerNodes;
    bool m_controllerNodesKnown=false;
    QByteArray m_buffer;
#ifdef THINKSMART_GAMES_TESTING
    friend class GamesTests;
#endif
};
