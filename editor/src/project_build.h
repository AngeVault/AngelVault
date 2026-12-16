#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>

// compile le code de jeu d'un projet, seul (<projet>/.build/cmake) avec le sdk du moteur, sortie dans la console
class ProjectBuild : public QObject {
    Q_OBJECT
public:
    explicit ProjectBuild(QObject* parent = nullptr);
    ~ProjectBuild() override;

    bool start(const QString& projectDir, QString* error = nullptr);
    bool isRunning() const { return m_process.state() != QProcess::NotRunning; }

    // nouveau projet : CMakeLists.txt, .gitignore, dossiers du code et un exemple (rien n'est écrasé)
    static bool createCode(const QString& projectDir, const QString& name, QString* error = nullptr);

signals:
    // changed : game.so a été réécrit, à recharger
    void finished(bool ok, bool changed);

private:
    void next();
    void readOutput(bool flush = false);

    QProcess m_process;
    QString m_cmake;
    QList<QStringList> m_steps;   // configurer puis compiler
    QList<QStringList> m_all;
    QString m_projectDir;
    bool m_clean = false;
    QString m_module;
    QDateTime m_before;
    QByteArray m_pending;
};
