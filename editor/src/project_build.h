#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QObject>
#include <QProcess>
#include <QString>

// compile le code de jeu du projet (cible <dossier>_game) dans un processus à part, sortie dans la console
class ProjectBuild : public QObject {
    Q_OBJECT
public:
    explicit ProjectBuild(QObject* parent = nullptr);
    ~ProjectBuild() override;

    bool start(const QString& projectDir, QString* error = nullptr);
    bool isRunning() const { return m_process.state() != QProcess::NotRunning; }

signals:
    // changed : game.so a été réécrit, il faut relancer pour le charger
    void finished(bool ok, bool changed);

private:
    void readOutput(bool flush = false);

    QProcess m_process;
    QString m_module;
    QDateTime m_before;
    QByteArray m_pending;
};
