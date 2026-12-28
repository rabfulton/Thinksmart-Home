#pragma once
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QTimer>

class AquariumClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled CONSTANT)
    Q_PROPERTY(bool installed READ installed NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
public:
    explicit AquariumClient(QObject *parent = nullptr);
    ~AquariumClient() override;
    bool enabled() const { return m_enabled; }
    bool installed() const { return m_installed; }
    bool busy() const { return m_starting || m_process.state() != QProcess::NotRunning; }
    QString status() const { return m_status; }
    QString problem() const { return m_problem; }
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void launch();
    Q_INVOKABLE void stop();
    void audioReady(bool ready);
    QJsonObject snapshot() const;
signals:
    void changed();
    void audioRequested();
private:
    QString root() const;
    QString binaryPath() const;
    QString configDir() const;
    void finish(const QString &status, const QString &problem = {});
    bool m_enabled = false;
    bool m_installed = false;
    bool m_starting = false;
    bool m_stopping = false;
    QProcess m_process;
    QTimer m_kill;
    QString m_status = "Living fish tanks";
    QString m_problem;
};
