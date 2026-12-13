#pragma once
#include <QDateTime>
#include <QString>
#include <QToolButton>

class QTimer;

// bouton de compilation en bas à droite : sa couleur suit le code du jeu, ses flèches tournent pendant la compilation
class CompileButton : public QToolButton {
    Q_OBJECT
public:
    enum class State { UpToDate, Modified, Building, Failed };

    explicit CompileButton(QWidget* parent = nullptr);

    // caché si le projet n'a pas de code
    void setProjectDir(const QString& dir);
    void buildStarted();
    void buildFinished(bool ok);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void setState(State state);
    void check();
    QDateTime newestSource() const;

    QString m_dir;
    State m_state = State::UpToDate;
    QDateTime m_failedSources;   // sources au moment de l'échec : rouge tant qu'elles n'ont pas bougé
    QTimer* m_spin = nullptr;
    QTimer* m_poll = nullptr;
    int m_angle = 0;
};
