#pragma once
#include "editor_context.h"

#include <QColor>
#include <QFrame>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPair>

class QAction;
class QActionGroup;
class QSpinBox;
class QToolButton;

// barre posée sur une vue sfml : native sinon elle passe dessous, icônes blanches teintées par le thème (qproperty-iconColor)
class FloatingBar : public QFrame {
    Q_OBJECT
    Q_PROPERTY(QColor iconColor READ iconColor WRITE setIconColor)
    Q_PROPERTY(QColor checkedIconColor READ checkedIconColor WRITE setCheckedIconColor)
public:
    explicit FloatingBar(QWidget* parent);

    // icon : nom dans icons/tools, vide = texte de l'action
    QToolButton* addAction(QAction* action, const QString& icon = {});
    void addSeparator();
    void setIconSize(int px);

    QColor iconColor() const { return m_iconColor; }
    void setIconColor(const QColor& color);
    QColor checkedIconColor() const { return m_checkedIconColor; }
    void setCheckedIconColor(const QColor& color);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void retint();
    int m_iconSize = 18;
    QColor m_iconColor{ 220, 220, 220 };
    QColor m_checkedIconColor{ 255, 255, 255 };
    QList<QPair<QAction*, QString>> m_icons;
};

// barres posées sur la vue plutôt qu'une toolbar qt : la scène garde toute la place
class SceneToolbar : public QObject {
    Q_OBJECT
public:
    // host : le widget de la vue scène, les barres sont ses enfants
    SceneToolbar(EditorContext& context, QWidget* host);

    // à ajouter à la fenêtre (window.addActions) pour que les raccourcis marchent partout
    QList<QAction*> toolActions() const { return m_toolActions; }

    void addPlayAction(QAction* action, const QString& icon);
    void addViewAction(QAction* action, const QString& icon);
    // même barre jouer / pause / arrêter sur une autre vue (dock game), après les addPlayAction
    void addPlayBarTo(QWidget* host);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void watchHost(QWidget* host, const QList<FloatingBar*>& bars);
    void schedulePlace();
    void placeAll();
    void placeSceneBars();
    void placeHostBar(QWidget* host);
    void syncTool(EditorTool tool);

    EditorContext& m_ctx;
    QWidget* m_host;
    FloatingBar* m_toolsBar = nullptr;
    FloatingBar* m_optionsBar = nullptr;
    FloatingBar* m_playBar = nullptr;
    FloatingBar* m_viewBar = nullptr;
    QList<QPair<QAction*, QString>> m_playActions;
    QHash<QWidget*, QList<FloatingBar*>> m_hosts;   // vue -> ses barres
    bool m_placePending = false;
    QActionGroup* m_tools = nullptr;
    QList<QAction*> m_toolActions;
    QList<QWidget*> m_brushOptions;
    QList<QWidget*> m_resizeOptions;
    QSpinBox* m_brushSpin = nullptr;
};
