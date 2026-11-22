#pragma once
#include <QObject>
#include <QProcess>
#include <QTcpSocket>
#include <QTimer>
#include <QVariantList>
#include <QJsonObject>
#include <QSet>

// Owns the optional, unprivileged SIP process. No polling, microphone or process
// exists when the module is disabled. Human calls never enter an AI transcript.
class CallsClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool incoming READ incoming NOTIFY changed)
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(bool cameraAvailable READ cameraAvailable NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString peerName READ peerName NOTIFY changed)
    Q_PROPERTY(QVariantList peers READ peers NOTIFY changed)
    Q_PROPERTY(QString framePath READ framePath CONSTANT)
    Q_PROPERTY(QString localAddress READ localAddress NOTIFY changed)
    Q_PROPERTY(QString ringtone READ ringtone NOTIFY changed)
    Q_PROPERTY(QString resolution READ resolution NOTIFY changed)
    Q_PROPERTY(bool previewActive READ previewActive WRITE setPreviewActive NOTIFY previewChanged)
    Q_PROPERTY(QString previewPath READ previewPath CONSTANT)
    Q_PROPERTY(QString previewProblem READ previewProblem NOTIFY previewChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY changed)
    Q_PROPERTY(QString settingsProblem READ settingsProblem NOTIFY changed)
public:
    explicit CallsClient(QObject *parent=nullptr);
    ~CallsClient();
    bool enabled()const{return m_enabled;}
    bool ready()const{return m_ready;}
    bool busy()const{return m_state=="preparing"||m_state=="calling"||m_state=="ringing"||m_state=="connected"||m_state=="ending";}
    bool incoming()const{return m_state=="ringing";}
    bool connected()const{return m_state=="connected";}
    bool muted()const{return m_muted;}
    bool cameraAvailable()const;
    QString state()const{return m_state;}
    QString status()const{return m_status;}
    QString peerName()const{return m_peerName;}
    QVariantList peers()const{return m_peers;}
    QString framePath()const{return m_runtime+"/remote.rgba";}
    QString localAddress()const{return m_localAddress;}
    QString ringtone()const{return m_ringtone;}
    QString resolution()const{return m_resolution;}
    bool previewActive()const{return m_previewActive;}
    QString previewPath()const{return m_runtime+"/local.rgba";}
    QString previewProblem()const{return m_previewProblem;}
    Q_INVOKABLE void setPreviewActive(bool active);
    bool saving()const{return m_configTimer.isActive();}
    QString settingsProblem()const{return m_settingsProblem;}
    Q_INVOKABLE bool saveContact(const QString &id,const QString &name,const QString &address,int port=5060);
    Q_INVOKABLE bool removeContact(const QString &id);
    Q_INVOKABLE bool configure(const QString &ringtone,const QString &resolution);
    Q_INVOKABLE void dial(const QString &id,bool video=false);
    Q_INVOKABLE void answer(bool video=false);
    Q_INVOKABLE void hangup();
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void refreshDevices(){emit changed();} // Metadata only; never opens a camera.
    // Controller acknowledges that the Assistant, player and mic have yielded.
    void audioReady(bool ok);
    QJsonObject snapshot()const;
signals:
    void changed();
    void previewChanged();
    void attentionRequested();
    void audioRequested();
private:
    void start();
    QString send(const QString &command,const QString &params={});
    void read();
    void receive(const QJsonObject &event);
    void setState(const QString &state,const QString &status);
    void finish(const QString &status);
    bool load();
    bool writeRuntime();
    QString configPath()const;
    bool saveConfiguration(QJsonObject object);
    bool firewallMatches()const;
    void stopBackend();
    void completeFinish(const QString &status);
    bool m_enabled=false,m_ready=false,m_muted=false,m_video=false,m_waitingAnswer=false;
    QString m_state="disabled",m_status="Calls are disabled",m_peerName,m_peerUri,m_callId;
    QString m_runtime,m_localAddress;
    QString m_ringtone="soft",m_resolution="1024x768",m_settingsProblem;
    bool m_reconfiguring=false;
    QString m_finishStatus,m_previewProblem;
    bool m_previewActive=false;
    QSet<QString> m_previewTokens;
    QByteArray m_expectedConfig;
    QVariantList m_peers;
    QSet<QString> m_allowedUris;
    QProcess m_process;
    QTcpSocket m_socket;
    QTimer m_connectTimer,m_callTimeout,m_configTimer,m_endTimer;
    int m_endAttempts=0;
    int m_configAttempts=0;
    QByteArray m_input;
    int m_attempts=0,m_token=0;
    QSet<QString> m_pending;
#ifdef THINKSMART_CALLS_TESTING
    friend class CallsTests;
#endif
#ifdef THINKSMART_VOICE_TESTING
    friend class HomeUiTests;
#endif
};
