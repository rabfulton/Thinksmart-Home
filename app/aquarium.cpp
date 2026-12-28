#include "aquarium.h"
#include "deviceconfig.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <csignal>
#include <sys/prctl.h>

QString AquariumClient::root() const {
#if defined(THINKSMART_AQUARIUM_TESTING) || defined(THINKSMART_VOICE_TESTING)
    const QString env = qEnvironmentVariable("THINKSMART_AQUARIUM_ROOT");
    if (!env.isEmpty())
        return env;
#endif
    return "/usr/local/share/thinksmart/aquarium";
}

QString AquariumClient::binaryPath() const {
    return root() + "/thinksmart-aquarium";
}

QString AquariumClient::configDir() const {
#if defined(THINKSMART_AQUARIUM_TESTING) || defined(THINKSMART_VOICE_TESTING)
    const QString env = qEnvironmentVariable("THINKSMART_AQUARIUM_CONFIG_DIR");
    if (!env.isEmpty())
        return env;
#endif
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/aquarium";
}

AquariumClient::AquariumClient(QObject *parent)
    : QObject(parent), m_enabled(DeviceConfig::enabled("aquarium")) {
    m_kill.setSingleShot(true);
    m_kill.setInterval(2000);
    connect(&m_kill, &QTimer::timeout, this, [this]() { m_process.kill(); });
    m_process.setChildProcessModifier([]() { prctl(PR_SET_PDEATHSIG, SIGTERM); });
    m_process.setStandardOutputFile(QProcess::nullDevice());
    m_process.setStandardErrorFile(QProcess::nullDevice());
    connect(&m_process, &QProcess::started, this, [this]() {
        m_starting = false;
        m_status = "Running · tap screen for menu";
        emit changed();
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish("Could not start aquarium", "Could not start aquarium");
    });
    connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {
                const bool clean = m_stopping || code == 0;
                finish(clean ? "Tap to open · resumes last tank" : "Aquarium exited unexpectedly",
                       clean ? QString() : QString("Aquarium exited unexpectedly"));
            });
    if (m_enabled)
        refresh();
}

AquariumClient::~AquariumClient() {
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        if (!m_process.waitForFinished(500)) {
            m_process.kill();
            m_process.waitForFinished(500);
        }
    }
}

void AquariumClient::refresh() {
    if (!m_enabled || busy())
        return;
    m_problem.clear();
    m_installed = QFileInfo(binaryPath()).isExecutable();
    m_status = m_installed ? "Tap to open · resumes last tank" : "Install aquarium from your build computer";
    emit changed();
}

void AquariumClient::launch() {
    if (!m_enabled || busy())
        return;
    refresh();
    if (!m_installed) {
        m_problem = m_status = "Aquarium is not installed";
        emit changed();
        return;
    }
    m_problem.clear();
    m_starting = true;
    m_stopping = false;
    m_status = "Opening aquarium…";
    emit changed();
    emit audioRequested();
}

void AquariumClient::audioReady(bool ready) {
    if (!m_starting || m_process.state() != QProcess::NotRunning)
        return;
    if (!ready) {
        finish("Finish the active session before opening aquarium", "Audio handoff unavailable");
        return;
    }
    const QString cfgDir = configDir();
    if (!QDir().mkpath(cfgDir)) {
        finish("Could not create aquarium config folder", "Could not create aquarium config folder");
        return;
    }
    QFile::setPermissions(cfgDir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("SDL_VIDEODRIVER", "wayland");
    env.insert("SDL_AUDIODRIVER", "alsa");
    env.insert("THINKSMART_AQUARIUM_DATA_DIR", root() + "/data");
    env.insert("THINKSMART_AQUARIUM_CONFIG_DIR", cfgDir);
    m_process.setProcessEnvironment(env);
    m_process.setWorkingDirectory(cfgDir);
    m_process.start(binaryPath(), {});
}

void AquariumClient::stop() {
    if (!busy())
        return;
    m_stopping = true;
    if (m_process.state() == QProcess::NotRunning) {
        finish("Tap to open · resumes last tank");
        return;
    }
    m_status = "Closing aquarium…";
    m_process.terminate();
    m_kill.start();
    emit changed();
}

void AquariumClient::finish(const QString &status, const QString &problem) {
    m_kill.stop();
    m_starting = false;
    m_stopping = false;
    m_status = status;
    m_problem = problem;
    emit changed();
}

QJsonObject AquariumClient::snapshot() const {
    return {{"enabled", m_enabled}, {"installed", m_installed}, {"busy", busy()}, {"status", m_status},
            {"problem", m_problem}};
}
