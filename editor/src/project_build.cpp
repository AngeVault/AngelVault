#include "project_build.h"
#include "game_module.h"
#include "panels/console_panel.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace {
QDateTime modified(const QString& path) {
    const QFileInfo f(path);
    return f.exists() ? f.lastModified() : QDateTime();
}

LogLevel levelOf(const QString& line) {
    if (line.contains("error:") || line.startsWith("FAILED:")) return LogLevel::Error;
    if (line.contains("warning:")) return LogLevel::Warning;
    return LogLevel::Info;
}
} // namespace

ProjectBuild::ProjectBuild(QObject* parent) : QObject(parent) {
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        readOutput(true);
        const bool ok = status == QProcess::NormalExit && code == 0;
        emit finished(ok, ok && modified(m_module) != m_before);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;   // pas de finished dans ce cas
        LogCapture::instance().post(LogLevel::Error, "[Build] lancement impossible : " + m_process.program());
        emit finished(false, false);
    });
}

ProjectBuild::~ProjectBuild() {
    // éditeur fermé pendant la compilation : plus personne n'écoute
    disconnect(&m_process, nullptr, this, nullptr);
    if (isRunning()) {
        m_process.kill();
        m_process.waitForFinished(2000);
    }
}

bool ProjectBuild::start(const QString& projectDir, QString* error) {
    auto fail = [error](const QString& message) { if (error) *error = message; return false; };
    if (isRunning()) return fail("Compilation en cours");
#ifndef AV_BUILD_DIR
    return fail("Dossier de build inconnu");
#else
    QString cmake = QStringLiteral(AV_CMAKE);
    if (!QFileInfo::exists(cmake)) cmake = QStandardPaths::findExecutable("cmake");
    if (cmake.isEmpty()) return fail("cmake introuvable");
    // nom de la cible : av_game_module(<nom du dossier>)
    const QString target = QDir(projectDir).dirName() + "_game";
    m_module = QString::fromStdString(GameModule::path(projectDir.toStdString()));
    m_before = modified(m_module);
    m_pending.clear();
    LogCapture::instance().post(LogLevel::Info, "[Build] " + target);
    m_process.start(cmake, { "--build", QStringLiteral(AV_BUILD_DIR), "--target", target });
    return true;
#endif
}

void ProjectBuild::readOutput(bool flush) {
    m_pending += m_process.readAllStandardOutput();
    if (flush && !m_pending.endsWith('\n')) m_pending += '\n';
    qsizetype end;
    while ((end = m_pending.indexOf('\n')) >= 0) {
        const QString line = QString::fromLocal8Bit(m_pending.left(end)).trimmed();
        m_pending.remove(0, end + 1);
        if (!line.isEmpty()) LogCapture::instance().post(levelOf(line), line);
    }
}
