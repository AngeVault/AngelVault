#include "compile_button.h"
#include "game_module.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include <algorithm>

namespace {
QColor colorOf(CompileButton::State state) {
    switch (state) {
    case CompileButton::State::UpToDate: return QColor(63, 185, 80);
    case CompileButton::State::Modified: return QColor(219, 150, 30);
    case CompileButton::State::Building: return QColor(56, 139, 253);
    case CompileButton::State::Failed: return QColor(218, 54, 51);
    }
    return Qt::gray;
}
} // namespace

CompileButton::CompileButton(QWidget* parent) : QToolButton(parent) {
    setFixedSize(30, 20);
    setCursor(Qt::PointingHandCursor);
    setToolTip("compiler");
    setVisible(false);
    m_spin = new QTimer(this);
    m_spin->setInterval(30);
    connect(m_spin, &QTimer::timeout, this, [this] { m_angle = (m_angle + 12) % 360; update(); });
    // le code change dans l'ide, pas dans l'éditeur : on regarde les dates des fichiers
    m_poll = new QTimer(this);
    m_poll->setInterval(1500);
    connect(m_poll, &QTimer::timeout, this, &CompileButton::check);
}

void CompileButton::setProjectDir(const QString& dir) {
    if (dir == m_dir) return;
    m_dir = dir;
    const bool code = !dir.isEmpty() && GameModule::required(dir.toStdString());
    setVisible(code);
    code ? m_poll->start() : m_poll->stop();
    if (m_state != State::Building) setState(State::UpToDate);
    check();
}

void CompileButton::buildStarted() { setState(State::Building); }

void CompileButton::buildFinished(bool ok) {
    if (ok) { setState(State::UpToDate); check(); return; }
    m_failedSources = newestSource();
    setState(State::Failed);
}

void CompileButton::setState(State state) {
    m_state = state;
    if (state == State::Building) m_spin->start();
    else { m_spin->stop(); m_angle = 0; }
    update();
}

QDateTime CompileButton::newestSource() const {
    QDateTime newest = QFileInfo(m_dir + "/CMakeLists.txt").lastModified();
    for (const char* sub : { "components", "behaviors", "systems" }) {
        QDirIterator it(m_dir + "/" + sub, { "*.h", "*.hpp", "*.inl", "*.cpp" }, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) newest = std::max(newest, it.nextFileInfo().lastModified());
    }
    return newest;
}

void CompileButton::check() {
    if (m_dir.isEmpty() || m_state == State::Building || !isVisible()) return;
    const QDateTime sources = newestSource();
    if (m_state == State::Failed && sources <= m_failedSources) return;
    const std::string dir = m_dir.toStdString();
    const QFileInfo module(QString::fromStdString(GameModule::path(dir)));
    const bool stale = !module.exists() || !GameModule::upToDate(dir) || sources > module.lastModified();
    const State state = stale ? State::Modified : State::UpToDate;
    if (state != m_state) setState(state);
}

void CompileButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QColor color = colorOf(m_state);
    if (!isEnabled()) color.setAlphaF(0.4f);
    else if (isDown()) color = color.darker(120);
    else if (underMouse()) color = color.lighter(120);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 4, 4);

    // flèche circulaire (recompiler), ouverte en haut à droite, elle tourne dans son sens pendant la compilation
    p.translate(QRectF(rect()).center());
    p.rotate(-m_angle);
    const qreal r = 5.5;
    QPen pen(Qt::white, 1.8);
    pen.setCapStyle(Qt::FlatCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(-r, -r, 2 * r, 2 * r), 90 * 16, 270 * 16);
    QPainterPath head;   // au bout de l'arc, à droite, pointe vers le haut
    head.moveTo(r, -3.6);
    head.lineTo(r - 3.0, 0.6);
    head.lineTo(r + 3.0, 0.6);
    head.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    p.drawPath(head);
}
