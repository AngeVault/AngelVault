#include "scene_toolbar.h"
#include "sfml_widget.h"

#include <QAction>
#include <QActionGroup>
#include <QBitmap>
#include <QChildEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QPainter>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStyleOption>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

#include <algorithm>

namespace {
constexpr int kMargin = 12;
constexpr int kMinIcon = 12;
constexpr int kMaxIcon = 18;

// png de 72 px ou plus : nets jusqu'en haute densité
QPixmap tinted(const QString& name, const QColor& color) {
    QImage image(QString(":/resources/icons/tools/%1.png").arg(name));
    if (image.isNull()) return {};
    image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter p(&image);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(image.rect(), color);
    p.end();
    QPixmap pix = QPixmap::fromImage(image);
    pix.setDevicePixelRatio(image.width() / qreal(kMaxIcon));
    return pix;
}

// qwidget::raise ne restacke pas la fenêtre native si la barre est déjà la dernière enfant
void raiseNative(QWidget* bar) {
    bar->raise();
    if (QWindow* w = bar->windowHandle()) w->raise();
}

QAction* checkableAction(const QString& text, const QString& tip, QObject* parent) {
    auto* a = new QAction(text, parent);
    a->setToolTip(tip);
    a->setCheckable(true);
    return a;
}

// icônes plus petites quand la vue rétrécit
int iconSizeFor(const QWidget* host) {
    return std::clamp(std::min(host->width() / 55, host->height() / 30), kMinIcon, kMaxIcon);
}
} // namespace

FloatingBar::FloatingBar(QWidget* parent) : QFrame(parent) {
    setObjectName("sceneFloatingBar");
    setAttribute(Qt::WA_StyledBackground);
    setAttribute(Qt::WA_NativeWindow);
    // comme la vue sfml : le reste de la fenêtre ne devient pas natif
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(4, 4, 4, 4);
    row->setSpacing(2);
    row->setSizeConstraint(QLayout::SetFixedSize);
}

QToolButton* FloatingBar::addAction(QAction* action, const QString& icon) {
    auto* b = new QToolButton;
    b->setObjectName("paletteTool");
    b->setDefaultAction(action);
    b->setIconSize(QSize(m_iconSize, m_iconSize));
    // le clavier reste à la vue
    b->setFocusPolicy(Qt::NoFocus);
    layout()->addWidget(b);
    if (!icon.isEmpty()) {
        m_icons.push_back({ action, icon });
        retint();
    }
    return b;
}

void FloatingBar::addSeparator() {
    auto* line = new QFrame;
    line->setObjectName("sceneToolbarSeparator");
    line->setFixedSize(9, m_iconSize + 4);
    layout()->addWidget(line);
}

void FloatingBar::setIconSize(int px) {
    if (px == m_iconSize) return;
    m_iconSize = px;
    for (QToolButton* b : findChildren<QToolButton*>(Qt::FindDirectChildrenOnly)) b->setIconSize(QSize(px, px));
    for (QFrame* line : findChildren<QFrame*>("sceneToolbarSeparator", Qt::FindDirectChildrenOnly)) line->setFixedHeight(px + 4);
}

void FloatingBar::setIconColor(const QColor& color) {
    if (!color.isValid() || color == m_iconColor) return;
    m_iconColor = color;
    retint();
}

void FloatingBar::setCheckedIconColor(const QColor& color) {
    if (!color.isValid() || color == m_checkedIconColor) return;
    m_checkedIconColor = color;
    retint();
}

void FloatingBar::setBarOpacity(qreal opacity) {
    m_barOpacity = std::clamp(opacity, 0.0, 1.0);
    update();
}

void FloatingBar::setBackdrop(const QImage& image) {
    // vue immobile : rien à repeindre
    if (image == m_backdrop) return;
    m_backdrop = image;
    update();
}

void FloatingBar::paintEvent(QPaintEvent* event) {
    if (m_backdrop.isNull()) return QFrame::paintEvent(event);
    // une fenêtre native ne se mélange pas avec la vue : on peint sa copie, puis le fond du thème par-dessus
    QPainter p(this);
    p.drawImage(rect(), m_backdrop);
    p.setOpacity(m_barOpacity);
    QStyleOption option;
    option.initFrom(this);
    style()->drawPrimitive(QStyle::PE_Widget, &option, &p, this);
}

void FloatingBar::retint() {
    QColor disabled = m_iconColor;
    disabled.setAlphaF(0.35);
    for (const auto& [action, name] : m_icons) {
        QIcon icon;
        icon.addPixmap(tinted(name, m_iconColor), QIcon::Normal, QIcon::Off);
        icon.addPixmap(tinted(name, m_checkedIconColor), QIcon::Normal, QIcon::On);
        icon.addPixmap(tinted(name, disabled), QIcon::Disabled, QIcon::Off);
        icon.addPixmap(tinted(name, disabled), QIcon::Disabled, QIcon::On);
        action->setIcon(icon);
    }
}

void FloatingBar::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    // une fenêtre native ne peut pas être transparente : coins arrondis par masque
    QBitmap mask(size());
    mask.fill(Qt::color0);
    QPainter p(&mask);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::color1);
    p.drawRoundedRect(rect(), 8, 8);
    p.end();
    setMask(mask);
}

SceneToolbar::SceneToolbar(EditorContext& context, QWidget* host) : QObject(host), m_ctx(context), m_host(host) {
    m_toolsBar = new FloatingBar(host);
    m_optionsBar = new FloatingBar(host);
    m_playBar = new FloatingBar(host);
    m_viewBar = new FloatingBar(host);

    m_tools = new QActionGroup(this);
    struct ToolDef { EditorTool tool; QString text; QString tip; QKeySequence key; const char* icon; };
    const ToolDef defs[] = {
        { EditorTool::Select, tr("Sélection"), tr("sélection (V)"), QKeySequence(Qt::Key_V), "select" },
        { EditorTool::Paint, tr("Pinceau"), tr("pinceau (B)"), QKeySequence(Qt::Key_B), "edit" },
        { EditorTool::Erase, tr("Gomme"), tr("gomme (E)"), QKeySequence(Qt::Key_E), "erase" },
        { EditorTool::Fill, tr("Remplir"), tr("remplir (G)"), QKeySequence(Qt::Key_G), "fill" },
        { EditorTool::Pick, tr("Pipette"), tr("pipette (I)"), QKeySequence(Qt::Key_I), "pick" },
        { EditorTool::Resize, tr("Taille"), tr("taille (R)"), QKeySequence(Qt::Key_R), "resize" },
    };
    for (const ToolDef& d : defs) {
        QAction* a = checkableAction(d.text, d.tip, this);
        a->setShortcut(d.key);
        // un champ texte qui a le focus garde ses lettres
        a->setShortcutContext(Qt::WindowShortcut);
        a->setData(int(d.tool));
        m_tools->addAction(a);
        m_toolsBar->addAction(a, d.icon);
        // entités | tilemap | entités
        if (d.tool == EditorTool::Select || d.tool == EditorTool::Pick) m_toolsBar->addSeparator();
        const EditorTool tool = d.tool;
        connect(a, &QAction::triggered, this, [this, tool] { m_ctx.setTool(tool); });
        m_toolActions.push_back(a);
    }

    m_brushSpin = new QSpinBox;
    m_brushSpin->setRange(1, EditorContext::kMaxBrushSize);
    m_brushSpin->setToolTip(tr("taille pinceau"));
    m_brushSpin->setValue(m_ctx.brushSize());
    m_optionsBar->layout()->addWidget(m_brushSpin);
    m_brushOptions.push_back(m_brushSpin);
    connect(m_brushSpin, &QSpinBox::valueChanged, &m_ctx, &EditorContext::setBrushSize);
    connect(&m_ctx, &EditorContext::brushSizeChanged, this, [this](int size) {
        QSignalBlocker block(m_brushSpin);
        m_brushSpin->setValue(size);
    });

    auto* shapes = new QActionGroup(this);
    QAction* square = checkableAction(tr("Carré"), tr("carré"), shapes);
    QAction* circle = checkableAction(tr("Rond"), tr("rond"), shapes);
    m_brushOptions.push_back(m_optionsBar->addAction(square, "brush_square"));
    m_brushOptions.push_back(m_optionsBar->addAction(circle, "brush_circle"));
    connect(square, &QAction::triggered, this, [this] { m_ctx.setBrushShape(BrushShape::Square); });
    connect(circle, &QAction::triggered, this, [this] { m_ctx.setBrushShape(BrushShape::Circle); });
    const auto syncShape = [square, circle](BrushShape s) { (s == BrushShape::Circle ? circle : square)->setChecked(true); };
    connect(&m_ctx, &EditorContext::brushShapeChanged, this, syncShape);
    syncShape(m_ctx.brushShape());

    // [ ] en qwerty, - + en azerty (touches sans altgr)
    struct SizeKey { QKeySequence key; int delta; };
    const SizeKey sizeKeys[] = { { QKeySequence(Qt::Key_BracketLeft), -1 }, { QKeySequence(Qt::Key_BracketRight), +1 }, { QKeySequence(Qt::Key_Minus), -1 }, { QKeySequence(Qt::Key_Plus), +1 }, { QKeySequence(Qt::Key_Equal), +1 } };
    for (const SizeKey& k : sizeKeys) {
        auto* a = new QAction(k.delta < 0 ? tr("Pinceau plus petit") : tr("Pinceau plus grand"), this);
        a->setShortcut(k.key);
        a->setShortcutContext(Qt::WindowShortcut);
        const int delta = k.delta;
        connect(a, &QAction::triggered, this, [this, delta] { m_ctx.setBrushSize(m_ctx.brushSize() + delta); });
        m_toolActions.push_back(a);
    }

    auto* targets = new QActionGroup(this);
    struct TargetDef { ResizeTarget target; QString text; QString tip; const char* icon; };
    const TargetDef targetDefs[] = {
        { ResizeTarget::Both, tr("Les deux"), tr("forme + collision"), "resize_both" },
        { ResizeTarget::Geometry, tr("Forme"), tr("forme"), "resize_shape" },
        { ResizeTarget::Collider, tr("Collision"), tr("collision"), "resize_collider" },
    };
    for (const TargetDef& t : targetDefs) {
        QAction* a = checkableAction(t.text, t.tip, targets);
        a->setChecked(m_ctx.resizeTarget() == t.target);
        a->setData(int(t.target));
        m_resizeOptions.push_back(m_optionsBar->addAction(a, t.icon));
        const ResizeTarget target = t.target;
        connect(a, &QAction::triggered, this, [this, target] { m_ctx.setResizeTarget(target); });
    }
    connect(&m_ctx, &EditorContext::resizeTargetChanged, this, [targets](ResizeTarget t) {
        for (QAction* a : targets->actions()) if (a->data().toInt() == int(t)) a->setChecked(true);
    });

    connect(&m_ctx, &EditorContext::toolChanged, this, &SceneToolbar::syncTool);
    // vides tant que la fenêtre n'a pas donné ses actions
    m_playBar->hide();
    m_viewBar->hide();
    watchHost(host, { m_toolsBar, m_optionsBar, m_playBar, m_viewBar });
    syncTool(m_ctx.tool());
}

void SceneToolbar::addPlayAction(QAction* action, const QString& icon) {
    m_playBar->addAction(action, icon);
    m_playActions.push_back({ action, icon });
    m_playBar->show();
    placeAll();
}

void SceneToolbar::addViewAction(QAction* action, const QString& icon) {
    m_viewBar->addAction(action, icon);
    m_viewBar->show();
    placeAll();
}

void SceneToolbar::addPlayBarTo(QWidget* host) {
    auto* bar = new FloatingBar(host);
    for (const auto& [action, icon] : m_playActions) bar->addAction(action, icon);
    watchHost(host, { bar });
}

void SceneToolbar::setBackdropView(SfmlWidget* view) {
    view->backdropAreas = [this, view] {
        QList<QRect> areas;
        for (FloatingBar* bar : m_hosts.value(m_host)) areas.push_back(bar->isVisible() ? QRect(view->mapFrom(m_host, bar->pos()), bar->size()) : QRect());
        return areas;
    };
    view->onBackdrop = [this](const QList<QImage>& images) {
        const QList<FloatingBar*> bars = m_hosts.value(m_host);
        for (qsizetype i = 0; i < std::min(bars.size(), images.size()); ++i) bars[i]->setBackdrop(images[i]);
    };
}

void SceneToolbar::watchHost(QWidget* host, const QList<FloatingBar*>& bars) {
    m_hosts.insert(host, bars);
    host->installEventFilter(this);
    for (FloatingBar* bar : bars) bar->installEventFilter(this);
    // vues déjà là (tilemap) : leurs fenêtres natives peuvent être recréées (dock détaché)
    for (QWidget* child : host->findChildren<QWidget*>(Qt::FindDirectChildrenOnly))
        if (!bars.contains(child)) child->installEventFilter(this);
    placeAll();
}

bool SceneToolbar::eventFilter(QObject* watched, QEvent* event) {
    const QEvent::Type type = event->type();
    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget) return QObject::eventFilter(watched, event);

    if (m_hosts.contains(widget)) {
        if (type == QEvent::Resize || type == QEvent::Show) placeAll();
        // vue ajoutée plus tard (gameview, au lancement du jeu)
        if (type == QEvent::ChildAdded)
            if (auto* child = qobject_cast<QWidget*>(static_cast<QChildEvent*>(event)->child()); child && !qobject_cast<FloatingBar*>(child))
                child->installEventFilter(this);
    } else if (qobject_cast<FloatingBar*>(widget)) {
        if (type == QEvent::LayoutRequest) placeAll();
    } else if (m_hosts.contains(widget->parentWidget())) {
        // fenêtre native créée ou recréée (lancement du jeu, dock détaché) : elle arrive au-dessus des barres
        if (type == QEvent::Show || type == QEvent::WinIdChange) schedulePlace();
    }
    return QObject::eventFilter(watched, event);
}

void SceneToolbar::schedulePlace() {
    if (m_placePending) return;
    m_placePending = true;
    QTimer::singleShot(0, this, [this] {
        m_placePending = false;
        placeAll();
    });
}

void SceneToolbar::placeAll() {
    for (auto it = m_hosts.cbegin(); it != m_hosts.cend(); ++it) {
        if (it.key() == m_host) placeSceneBars();
        else placeHostBar(it.key());
    }
}

void SceneToolbar::placeSceneBars() {
    const QRect area = m_host->rect();
    const int icon = iconSizeFor(m_host);
    for (FloatingBar* bar : m_hosts.value(m_host)) bar->setIconSize(icon);
    m_brushSpin->setFixedHeight(icon + 10);

    const auto place = [](FloatingBar* bar, int x, int y) {
        bar->setGeometry(QRect(QPoint(x, y), bar->sizeHint()));
        raiseNative(bar);
    };
    const QSize tools = m_toolsBar->sizeHint();
    const int toolsY = area.bottom() - kMargin - tools.height();
    place(m_toolsBar, area.center().x() - tools.width() / 2, toolsY);
    const QSize options = m_optionsBar->sizeHint();
    place(m_optionsBar, area.center().x() - options.width() / 2, toolsY - 6 - options.height());
    place(m_playBar, area.center().x() - m_playBar->sizeHint().width() / 2, kMargin);
    place(m_viewBar, area.right() - kMargin - m_viewBar->sizeHint().width(), kMargin);
}

void SceneToolbar::placeHostBar(QWidget* host) {
    for (FloatingBar* bar : m_hosts.value(host)) {
        bar->setIconSize(iconSizeFor(host));
        const QSize size = bar->sizeHint();
        bar->setGeometry(QRect(QPoint(host->rect().center().x() - size.width() / 2, kMargin), size));
        raiseNative(bar);
    }
}

void SceneToolbar::syncTool(EditorTool tool) {
    for (QAction* a : m_tools->actions()) if (a->data().toInt() == int(tool)) a->setChecked(true);
    const bool brush = tool == EditorTool::Paint || tool == EditorTool::Erase;
    const bool resize = tool == EditorTool::Resize;
    for (QWidget* w : m_brushOptions) w->setVisible(brush);
    for (QWidget* w : m_resizeOptions) w->setVisible(resize);
    m_optionsBar->setVisible(brush || resize);
    placeAll();
}
