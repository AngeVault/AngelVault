#pragma once
#include "editor_context.h"

#include <QList>
#include <QWidget>

class QComboBox;
class QLabel;
class QScrollArea;
class QToolButton;
class TilesetView;

// tilesets de la tilemap active façon calques (en haut = dessiné par-dessus), les outils sont dans SceneToolbar
class TilePalettePanel : public QWidget {
    Q_OBJECT
public:
    explicit TilePalettePanel(EditorContext& context, QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void buildTilesets();
    void showTileset(int slot);
    void syncBrush(const TileBrush& brush);
    void currentSlotChanged(int slot);
    void gridSelectionChanged(const QRect& tiles);

    void newTilesetFromSheet();
    void newTilesetFromImages();
    void addExistingTileset();
    void editTileset();
    void removeTileset();
    // +1 = monter, -1 = descendre
    void moveTileset(int delta);
    void updateOrderControls();
    // OK enregistre le .tileset et l'ajoute à la carte si isNew
    bool runTilesetDialog(const Tileset& start, bool isNew, int slot);

    int currentSlot() const;
    QString projectDir() const;

    EditorContext& m_ctx;

    QLabel* m_mapInfo = nullptr;
    QWidget* m_tilesetBar = nullptr;
    QComboBox* m_tilesets = nullptr;
    QToolButton* m_editTs = nullptr;
    QToolButton* m_removeTs = nullptr;
    QToolButton* m_upTs = nullptr;
    QToolButton* m_downTs = nullptr;
    QToolButton* m_autotile = nullptr;
    QLabel* m_selectionInfo = nullptr;
    QScrollArea* m_scroll = nullptr;
    TilesetView* m_view = nullptr;
    int m_shownSlot = -2;
    uint32_t m_shownVersion = 0;
};
