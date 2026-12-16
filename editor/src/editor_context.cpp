#include "editor_context.h"
#include "component_descriptors.h"

#include "components/camera2d.h"
#include "components/camera_follow.h"
#include "components/name.h"
#include "components/persistent_id.h"
#include "components/script_component.h"
#include "ecs/behavior_factory.h"
#include "ecs/game_components.h"
#include "game_module.h"
#include "scene/missing_components.h"
#include "scene/prefab.h"
#include "scene/tilemaps.h"
#include "components/transform2d.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMimeData>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QTimer>

#include <algorithm>
#include <iostream>


namespace {
quint64 entityKey(Entity e) { return (quint64(e.index) << 32) | e.generation; }
}

EditorContext::EditorContext(QObject* parent) : QObject(parent) {
    // Toute modification de la scène la rend « modifiée » (sauf pendant un chargement)
    connect(this, &EditorContext::sceneChanged, this, [this] { if (!m_loading) setDirty(true); });
    connect(this, &EditorContext::entityModified, this, [this] { if (!m_loading) setDirty(true); });
    // Historique (Ctrl+Z) : toute modification devient une étape
    m_commitTimer = new QTimer(this);
    m_commitTimer->setSingleShot(true);
    connect(m_commitTimer, &QTimer::timeout, this, &EditorContext::commitChanges);
    connect(this, &EditorContext::sceneChanged, this, &EditorContext::markChanged);
    connect(this, &EditorContext::entityModified, this, &EditorContext::markChanged);
    connect(this, &EditorContext::componentsChanged, this, &EditorContext::markChanged);
    // La tilemap active suit la sélection (et les tilemaps ajoutées / supprimées)
    connect(this, &EditorContext::selectionChanged, this, [this] { refreshActiveTilemap(); });
    connect(this, &EditorContext::sceneChanged, this, [this] { refreshActiveTilemap(); });
    // Pinceau : dernière taille / forme utilisées
    const QSettings settings;
    m_brushSize = std::clamp(settings.value("tilePalette/brushSize", 1).toInt(), 1, kMaxBrushSize);
    m_brushShape = settings.value("tilePalette/brushShape").toString() == "circle" ? BrushShape::Circle : BrushShape::Square;
}

QString EditorContext::addCategory(const QString& name, const QString& parent) {
    QString base = name.trimmed().isEmpty() ? tr("Nouvelle catégorie") : name.trimmed();
    QString unique = base;
    for (int i = 2; m_categories.contains(unique); ++i) unique = QString("%1 %2").arg(base).arg(i);
    m_categories.push_back(unique);
    if (m_categories.contains(parent)) m_categoryParent.insert(unique, parent);
    emit sceneChanged();
    return unique;
}

bool EditorContext::isInsideCategory(const QString& name, const QString& ancestor) const {
    for (QString c = name; !c.isEmpty(); c = m_categoryParent.value(c))
        if (c == ancestor) return true;
    return false;
}

bool EditorContext::setCategoryParent(const QString& name, const QString& parent) {
    if (!m_categories.contains(name)) return false;
    if (!parent.isEmpty() && (!m_categories.contains(parent) || isInsideCategory(parent, name))) return false;
    if (m_categoryParent.value(name) == parent) return true;
    if (parent.isEmpty()) m_categoryParent.remove(name);
    else m_categoryParent.insert(name, parent);
    emit sceneChanged();
    return true;
}

void EditorContext::renameCategory(const QString& oldName, const QString& newName) {
    const QString name = newName.trimmed();
    const int i = m_categories.indexOf(oldName);
    if (i < 0 || name.isEmpty() || name == oldName || m_categories.contains(name)) { emit sceneChanged(); return; }
    m_categories[i] = name;
    for (auto it = m_entityCategory.begin(); it != m_entityCategory.end(); ++it)
        if (it.value() == oldName) it.value() = name;
    if (m_categoryParent.contains(oldName)) m_categoryParent.insert(name, m_categoryParent.take(oldName));
    for (auto it = m_categoryParent.begin(); it != m_categoryParent.end(); ++it)
        if (it.value() == oldName) it.value() = name;
    emit sceneChanged();
}

void EditorContext::moveCategory(const QString& name, int index) {
    const int from = m_categories.indexOf(name);
    if (from < 0) return;
    if (index > from) --index;   // index compté avant le retrait
    index = std::clamp(index, 0, int(m_categories.size()) - 1);
    if (index == from) return;
    m_categories.move(from, index);
    emit sceneChanged();
}

void EditorContext::removeCategory(const QString& name) {
    if (!m_categories.removeOne(name)) return;
    const QString parent = m_categoryParent.take(name);   // le contenu remonte d'un niveau
    for (auto it = m_entityCategory.begin(); it != m_entityCategory.end();) {
        if (it.value() != name) { ++it; continue; }
        if (parent.isEmpty()) it = m_entityCategory.erase(it);
        else { it.value() = parent; ++it; }
    }
    for (auto it = m_categoryParent.begin(); it != m_categoryParent.end();) {
        if (it.value() != name) { ++it; continue; }
        if (parent.isEmpty()) it = m_categoryParent.erase(it);
        else { it.value() = parent; ++it; }
    }
    emit sceneChanged();
}

QString EditorContext::categoryOf(Entity e) const {
    return m_entityCategory.value(entityKey(e));
}

void EditorContext::setCategory(Entity e, const QString& category) {
    if (!isValid(e)) return;
    if (category.isEmpty() || !m_categories.contains(category)) m_entityCategory.remove(entityKey(e));
    else m_entityCategory.insert(entityKey(e), category);
    emit sceneChanged();
}


std::vector<Entity> EditorContext::entities() const {
    std::vector<Entity> list;
    m_scene.forEachEntity([&](Entity e) { list.push_back(e); });
    return list;
}

QString EditorContext::displayName(Entity e) {
    if (m_scene.hasComponent<NameComponent>(e)) {
        const std::string& name = m_scene.getComponent<NameComponent>(e).name;
        if (!name.empty()) return QString::fromStdString(name);
    }
    return tr("Entité %1").arg(e.index);
}

Entity EditorContext::createEntity(const QString& name) {
    Entity e = m_scene.createEntity();
    m_scene.addComponent<NameComponent>(e, name.toStdString());
    m_scene.addComponent<Transform2D>(e);
    m_scene.addComponent<PersistentId>(e).value = generatePersistentId();   // identité pour la sauvegarde
    emit sceneChanged();
    select(e);
    return e;
}

void EditorContext::destroyEntity(Entity e) {
    if (!isValid(e)) return;
    markChanged();   // avant de désélectionner : l'étape d'avant garde l'entité sélectionnée
    const bool wasSelected = e == m_selected;
    m_entityCategory.remove(entityKey(e));
    m_scene.destroyEntity(e);
    m_scene.flushPendingDestroys();   // l'éditeur n'a pas de boucle de jeu : on applique tout de suite
    if (wasSelected) clearSelection();
    emit sceneChanged();
}

void EditorContext::renameEntity(Entity e, const QString& name) {
    if (!isValid(e)) return;
    if (m_scene.hasComponent<NameComponent>(e))
        m_scene.getComponent<NameComponent>(e).name = name.toStdString();
    else
        m_scene.addComponent<NameComponent>(e, name.toStdString());
    emit sceneChanged();
    emit entityModified(e, nullptr);
}

void EditorContext::select(Entity e) {
    if (!isValid(e)) e = NULL_ENTITY;
    if (e == m_selected) return;
    m_selected = e;
    // L'étape courante retient la sélection (Ctrl+Z après une suppression resélectionne l'entité)
    if (!m_restoring && !m_pending)
        m_current.selected = (isValid(e) && m_scene.hasComponent<PersistentId>(e)) ? m_scene.getComponent<PersistentId>(e).value : 0;
    emit selectionChanged(e);
}

void EditorContext::clearSelection() { select(NULL_ENTITY); }

void EditorContext::notifyEntityModified(Entity e, QObject* source) {
    if (!isValid(e)) return;
    emit entityModified(e, source);
    snapFollowers(e);   // la cible a peut-être bougé : ses caméras suivent
}

Entity EditorContext::followTarget(Entity camera) {
    if (!isValid(camera) || !m_scene.hasComponent<CameraFollow>(camera)) return NULL_ENTITY;
    const Entity target = m_scene.getComponent<CameraFollow>(camera).target;
    return (target != camera && isValid(target)) ? target : NULL_ENTITY;
}

void EditorContext::setFollowTarget(Entity camera, Entity target) {
    if (!isValid(camera) || !m_scene.hasComponent<Camera2d>(camera)) return;
    if (followTarget(camera) == target) return;
    if (target == NULL_ENTITY && !m_scene.hasComponent<CameraFollow>(camera)) return;
    // CameraFollow ajouté au besoin ; libérer garde ses réglages (cible vide)
    if (!m_scene.hasComponent<CameraFollow>(camera)) m_scene.addComponent<CameraFollow>(camera);
    CameraFollow& follow = m_scene.getComponent<CameraFollow>(camera);
    follow.setTarget(target);
    if (isValid(target) && m_scene.hasComponent<Transform2D>(target) && m_scene.hasComponent<Transform2D>(camera))
        m_scene.getComponent<Transform2D>(camera).setPosition(m_scene.getComponent<Transform2D>(target).getPosition() + follow.offset);
    emit followTargetChanged(camera);
    emit entityModified(camera, nullptr);
    snapFollowers(camera);
    emit sceneChanged();   // la Hierarchy se réorganise
}

void EditorContext::snapFollowers(Entity target, int depth) {
    if (depth > 8 || !m_scene.hasComponent<Transform2D>(target)) return;   // garde-fou : chaîne/boucle de caméras
    const sf::Vector2f targetPos = m_scene.getComponent<Transform2D>(target).getPosition();
    std::vector<Entity> moved;
    m_scene.view<CameraFollow, Transform2D>([&](Entity cam, CameraFollow& c, Transform2D& t) {
        const sf::Vector2f pos = targetPos + c.offset;
        if (cam == target || c.target != target || t.getPosition() == pos) return;
        t.setPosition(pos);
        moved.push_back(cam);
    });
    for (Entity cam : moved) {
        emit entityModified(cam, nullptr);
        snapFollowers(cam, depth + 1);
    }
}

void EditorContext::snapAllFollowers() {
    for (Entity e : entities()) snapFollowers(e);
}

void EditorContext::setTool(EditorTool tool) {
    if (tool == m_tool) return;
    m_tool = tool;
    emit toolChanged(tool);
}

void EditorContext::setBrush(const TileBrush& brush) {
    if (brush == m_brush) return;
    m_brush = brush;
    emit brushChanged(m_brush);
}

void EditorContext::setBrushSize(int size) {
    size = std::clamp(size, 1, kMaxBrushSize);
    if (size == m_brushSize) return;
    m_brushSize = size;
    QSettings().setValue("tilePalette/brushSize", size);
    emit brushSizeChanged(size);
}

void EditorContext::setResizeTarget(ResizeTarget target) {
    if (target == m_resizeTarget) return;
    m_resizeTarget = target;
    emit resizeTargetChanged(target);
}

void EditorContext::setBrushShape(BrushShape shape) {
    if (shape == m_brushShape) return;
    m_brushShape = shape;
    QSettings().setValue("tilePalette/brushShape", shape == BrushShape::Circle ? "circle" : "square");
    emit brushShapeChanged(shape);
}

// ---- Projet et scène sur le disque -------------------------------------------------------------

namespace {
std::string toUtf8(const QString& s) { return s.toUtf8().toStdString(); }
QString fromUtf8(const std::string& s) { return QString::fromUtf8(s.data(), qsizetype(s.size())); }
}

QString EditorContext::projectDir() const {
    return hasProject() ? fromUtf8(m_project.directory()) : QString();
}

QString EditorContext::sceneName() const {
    return m_scenePath.isEmpty() ? tr("Sans titre") : QFileInfo(m_scenePath).fileName();
}

void EditorContext::setDirty(bool dirty) {
    if (m_dirty == dirty) return;
    m_dirty = dirty;
    emit dirtyChanged(dirty);
}

void EditorContext::resetScene() {
    m_selected = NULL_ENTITY;
    emit selectionChanged(NULL_ENTITY);
    clearRegistry(m_scene);
    m_categories.clear();
    m_categoryParent.clear();
    m_entityCategory.clear();
}

Json EditorContext::editorData() {
    Json categories = Json::array();
    for (const QString& c : m_categories) categories.push_back(toUtf8(c));
    Json entityCategory = Json::object();
    for (Entity e : entities()) {
        const QString category = categoryOf(e);
        if (category.isEmpty() || !m_scene.hasComponent<PersistentId>(e)) continue;
        entityCategory[std::to_string(m_scene.getComponent<PersistentId>(e).value)] = toUtf8(category);
    }
    Json categoryParent = Json::object();
    for (auto it = m_categoryParent.begin(); it != m_categoryParent.end(); ++it)
        categoryParent[toUtf8(it.key())] = toUtf8(it.value());
    return Json{ { "categories", categories }, { "categoryParent", categoryParent }, { "entityCategory", entityCategory } };
}

void EditorContext::applyEditorData(const Json& editor) {
    m_categories.clear();
    m_categoryParent.clear();
    m_entityCategory.clear();
    if (editor.contains("categories") && editor["categories"].is_array())
        for (const Json& c : editor["categories"])
            if (c.is_string() && !m_categories.contains(fromUtf8(c.get<std::string>()))) m_categories.push_back(fromUtf8(c.get<std::string>()));
    if (editor.contains("categoryParent") && editor["categoryParent"].is_object())
        for (auto it = editor["categoryParent"].begin(); it != editor["categoryParent"].end(); ++it) {
            if (!it->is_string()) continue;
            const QString name = fromUtf8(it.key()), parent = fromUtf8(it->get<std::string>());
            // parente inconnue ou boucle : la catégorie reste à la racine
            if (m_categories.contains(name) && m_categories.contains(parent) && !isInsideCategory(parent, name))
                m_categoryParent.insert(name, parent);
        }
    if (!editor.contains("entityCategory") || !editor["entityCategory"].is_object()) return;
    const Json& map = editor["entityCategory"];
    for (Entity e : entities()) {
        if (!m_scene.hasComponent<PersistentId>(e)) continue;
        const auto it = map.find(std::to_string(m_scene.getComponent<PersistentId>(e).value));
        if (it == map.end() || !it->is_string()) continue;
        const QString category = fromUtf8(it->get<std::string>());
        if (m_categories.contains(category)) m_entityCategory.insert(entityKey(e), category);
    }
}

SceneMeta EditorContext::sceneMeta() {
    SceneMeta meta;
    meta.name = toUtf8(QFileInfo(m_scenePath).completeBaseName());
    meta.editor = editorData();
    return meta;
}

bool EditorContext::openProject(const QString& path, QString* error) {
    Project project;
    std::string err;
    if (!project.load(toUtf8(path), &err)) { if (error) *error = fromUtf8(err); return false; }
    // avant la scène ; sans module ses composants restent manquants mais gardés : on peut compiler puis relancer
    if (!GameModule::load(project.directory(), &err)) std::cerr << "[Module] " << err << std::endl;
    m_project = std::move(project);
    const QString start = fromUtf8(m_project.resolve(m_project.startScene));
    if (QFileInfo::exists(start)) {
        if (!openScene(start, error)) newScene();   // fichier abîmé : on ne l'écrase pas (Enregistrer sous)
    } else {
        newScene();
        m_scenePath = start;   // pas encore de fichier : le premier Ctrl+S le crée
    }
    emit documentChanged();
    return true;
}

bool EditorContext::openScene(const QString& path, QString* error) {
    std::string text, err;
    if (!readFile(toUtf8(path), text, &err)) { if (error) *error = fromUtf8(err); return false; }
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || j.value("format", std::string()) != "angeVault.scene") {
        if (error) *error = tr("%1 n'est pas une scène AngeVault valide").arg(QDir::toNativeSeparators(path));
        return false;
    }

    m_loading = true;
    resetScene();
    SceneMeta meta;
    const SceneLoadResult result = sceneFromJson(m_scene, meta, j);
    for (const std::string& w : result.warnings) std::cerr << "[Scene] " << w << std::endl;
    applyEditorData(meta.editor);
    snapAllFollowers();
    {   // fichiers .map des entités Tilemap
        std::vector<std::string> warnings;
        loadTilemaps(m_scene, toUtf8(projectDir()), &warnings);
        for (const std::string& w : warnings) std::cerr << "[Scene] " << w << std::endl;
    }
    m_scenePath = QFileInfo(path).absoluteFilePath();
    emit sceneChanged();
    m_loading = false;
    setDirty(false);
    resetHistory();
    emit documentChanged();
    std::cout << "[Scene] " << toUtf8(QDir::toNativeSeparators(m_scenePath)) << " : "
              << result.entities.size() << " entites" << std::endl;
    if (!result.ok && error) *error = fromUtf8(result.error);
    return result.ok;
}

bool EditorContext::saveScene(QString* error) {
    if (m_scenePath.isEmpty()) { if (error) *error = tr("La scène n'a pas encore de fichier."); return false; }
    std::string err;
    if (!::save_maps(m_scene, toUtf8(projectDir()), &err)) { if (error) *error = fromUtf8(err); return false; }

    if (!::saveScene(m_scene, sceneMeta(), toUtf8(m_scenePath), &err)) { if (error) *error = fromUtf8(err); return false; }
    if (hasProject()) {   // scène connue du projet (liste de l'éditeur, scène de départ si c'est la première)
        const std::string rel = m_project.relative(toUtf8(m_scenePath));
        const std::size_t before = m_project.scenes.size();
        m_project.addScene(rel);
        if (m_project.scenes.size() != before) m_project.save(&err);
    }
    setDirty(false);
    std::cout << "[Scene] Enregistree : " << toUtf8(QDir::toNativeSeparators(m_scenePath)) << std::endl;
    return true;
}

bool EditorContext::saveSceneAs(const QString& path, QString* error) {
    const QString previous = m_scenePath;
    m_scenePath = QFileInfo(path).absoluteFilePath();
    if (!saveScene(error)) { m_scenePath = previous; return false; }
    emit documentChanged();
    return true;
}

void EditorContext::newScene() {
    m_loading = true;
    resetScene();
    m_scenePath.clear();
    emit sceneChanged();
    m_loading = false;
    setDirty(false);
    resetHistory();
    emit documentChanged();
}

std::string EditorContext::sceneSnapshot() {
    return sceneToString(m_scene, sceneMeta());
}

void EditorContext::importEntities(const std::function<void(Registry&)>& fill) {
    fill(m_scene);
    ensurePersistentIds(m_scene);
    loadTilemaps(m_scene, toUtf8(projectDir()));
    snapAllFollowers();
    emit sceneChanged();
    resetHistory();   // scène de départ : rien à annuler
}

// ---- Annuler / Rétablir --------------------------------------------------------------------------

namespace {
constexpr std::size_t kMaxUndo = 100;   // étapes gardées
constexpr int kCommitDelayMs = 400;     // modifications rapprochées = une seule étape
}

EditorContext::Snapshot EditorContext::captureSnapshot() {
    Snapshot s;
    s.scene = sceneToString(m_scene, sceneMeta());   // donne aussi un PersistentId aux entités qui n'en ont pas
    m_scene.view<Tilemap>([&](Entity e, Tilemap& tm) {
        if (!tm.data || !m_scene.hasComponent<PersistentId>(e)) return;
        // Copie seulement si la carte a changé depuis l'instantané courant (sinon on partage l'ancienne)
        const uint64_t id = m_scene.getComponent<PersistentId>(e).value;
        for (const auto& [prevId, prev] : m_current.maps)
            if (prevId == id && prev->version == tm.data->version) { s.maps.emplace_back(id, prev); return; }
        s.maps.emplace_back(id, std::make_shared<const TileMapData>(*tm.data));
    });
    if (isValid(m_selected) && m_scene.hasComponent<PersistentId>(m_selected))
        s.selected = m_scene.getComponent<PersistentId>(m_selected).value;
    return s;
}

bool EditorContext::sameSnapshot(const Snapshot& a, const Snapshot& b) const {
    if (a.scene != b.scene || a.maps.size() != b.maps.size()) return false;
    for (std::size_t i = 0; i < a.maps.size(); ++i)
        if (a.maps[i].first != b.maps[i].first || a.maps[i].second != b.maps[i].second) return false;
    return true;
}

void EditorContext::restoreSnapshot(const Snapshot& s) {
    m_restoring = true;
    m_loading = true;
    m_commitTimer->stop();
    // La sélection actuelle est gardée si l'entité existe encore après le retour en arrière
    const uint64_t keepSelected = (isValid(m_selected) && m_scene.hasComponent<PersistentId>(m_selected))
                                      ? m_scene.getComponent<PersistentId>(m_selected).value : 0;
    // les layers cachés le restent : ce n'est pas une modification de la scène
    std::vector<std::pair<uint64_t, std::string>> hidden;
    m_scene.view<Tilemap>([&](Entity e, Tilemap& tm) {
        if (!tm.data || !m_scene.hasComponent<PersistentId>(e)) return;
        for (int l = 0; l < tm.data->layerCount(); ++l)
            if (tm.data->layer(l)->hidden) hidden.emplace_back(m_scene.getComponent<PersistentId>(e).value, tm.data->layer(l)->name);
    });
    resetScene();
    m_activeTilemap = NULL_ENTITY;   // entité de l'ancienne scène
    SceneMeta meta;
    const SceneLoadResult result = sceneFromString(m_scene, meta, s.scene);
    for (const std::string& w : result.warnings) std::cerr << "[Annuler] " << w << std::endl;
    applyEditorData(meta.editor);
    // Les cases des tilemaps viennent de l'instantané (elles ne sont pas dans le JSON de la scène)
    m_scene.view<Tilemap>([&](Entity e, Tilemap& tm) {
        if (!m_scene.hasComponent<PersistentId>(e)) return;
        const uint64_t id = m_scene.getComponent<PersistentId>(e).value;
        for (const auto& [mapId, data] : s.maps)
            if (mapId == id) { tm.data = std::make_shared<TileMapData>(*data); break; }
        if (!tm.data) return;
        for (int l = 0; l < tm.data->layerCount(); ++l) {
            TileLayer& layer = *tm.data->layer(l);
            layer.hidden = std::find(hidden.begin(), hidden.end(), std::make_pair(id, layer.name)) != hidden.end();
        }
    });
    loadTilemaps(m_scene, toUtf8(projectDir()));   // tilemap sans instantané : depuis son fichier
    // Les cartes restaurées gardent leur numéro de version : l'instantané courant les reconnaît
    emit sceneChanged();
    m_loading = false;
    auto findEntity = [this](uint64_t id) {
        if (id)
            for (Entity e : entities())
                if (m_scene.hasComponent<PersistentId>(e) && m_scene.getComponent<PersistentId>(e).value == id) return e;
        return NULL_ENTITY;
    };
    Entity selected = findEntity(keepSelected);
    if (!isValid(selected)) selected = findEntity(s.selected);
    select(selected);
    m_restoring = false;
    // Palette refaite une seule fois, une fois la scène complète
    m_activeTilemap = activeTilemap();
    emit tilemapChanged();
    setDirty(true);
    m_pending = false;
}

void EditorContext::markChanged() {
    if (m_restoring || m_loading) return;
    const bool wasPending = m_pending;
    m_pending = true;
    if (m_interaction == 0) m_commitTimer->start(kCommitDelayMs);
    if (!wasPending) emit undoStateChanged();
}

void EditorContext::commitChanges() {
    m_commitTimer->stop();
    if (!m_pending || m_restoring) return;
    m_pending = false;
    Snapshot now = captureSnapshot();
    if (sameSnapshot(now, m_current)) { emit undoStateChanged(); return; }
    m_undo.push_back(std::move(m_current));
    if (m_undo.size() > kMaxUndo) m_undo.erase(m_undo.begin());
    m_current = std::move(now);
    m_redo.clear();
    emit undoStateChanged();
}

void EditorContext::resetHistory() {
    m_commitTimer->stop();
    m_undo.clear();
    m_redo.clear();
    m_pending = false;
    m_current = captureSnapshot();
    emit undoStateChanged();
}

void EditorContext::beginInteraction() {
    ++m_interaction;
    m_commitTimer->stop();
}

void EditorContext::endInteraction() {
    m_interaction = std::max(0, m_interaction - 1);
    if (m_interaction == 0 && m_pending) commitChanges();
}

void EditorContext::undo() {
    commitChanges();   // ce qui vient d'être fait devient d'abord une étape
    if (m_undo.empty()) { emit statusMessage(tr("Rien à annuler")); return; }
    m_redo.push_back(std::move(m_current));
    m_current = std::move(m_undo.back());
    m_undo.pop_back();
    restoreSnapshot(m_current);
    emit statusMessage(tr("Annulé (%1 étape(s) restante(s))").arg(m_undo.size()));
    emit undoStateChanged();
}

void EditorContext::redo() {
    commitChanges();
    if (m_redo.empty()) { emit statusMessage(tr("Rien à rétablir")); return; }
    m_undo.push_back(std::move(m_current));
    m_current = std::move(m_redo.back());
    m_redo.pop_back();
    restoreSnapshot(m_current);
    emit statusMessage(tr("Rétabli"));
    emit undoStateChanged();
}

// ---- Comportements et prefabs --------------------------------------------------------------------

bool EditorContext::addBehavior(Entity e, const std::string& name) {
    if (!isValid(e)) return false;
    std::unique_ptr<IBehavior> b = BehaviorFactory::get().create(name);
    if (!b) return false;
    Script& script = m_scene.hasComponent<Script>(e) ? m_scene.getComponent<Script>(e) : m_scene.addComponent<Script>(e);
    script.add(std::move(b));
    emit entityModified(e, nullptr);
    emit componentsChanged(e);
    return true;
}

bool EditorContext::addComponent(Entity e, const QString& key) {
    if (!isValid(e)) return false;
    const QString name = key.section(':', 1);
    if (key.startsWith("behavior:")) return addBehavior(e, name.toStdString());
    for (const ComponentDesc& d : componentDescriptors()) {
        if (d.name != name) continue;
        if (!d.add || d.has(m_scene, e)) return false;
        d.add(m_scene, e);
        removeMissing(e, name.toStdString());   // le vrai composant remplace l'ancien json
        emit entityModified(e, nullptr);
        emit componentsChanged(e);
        return true;
    }
    return false;
}

// un comportement peut être mis plusieurs fois : jamais « déjà présent »
bool EditorContext::hasComponent(Entity e, const QString& key) {
    if (!isValid(e) || key.startsWith("behavior:")) return false;
    const QString name = key.section(':', 1);
    for (const ComponentDesc& d : componentDescriptors())
        if (d.name == name) return d.has(m_scene, e);
    return false;
}

bool EditorContext::reloadGameModule(QString* error) {
    if (!hasProject()) return false;
    if (m_pending) commitChanges();
    const Snapshot snapshot = captureSnapshot();
    const bool dirty = m_dirty;
    // avant le déchargement, plus rien ne doit venir du code du jeu : widgets, entités, pools, descripteurs
    emit codeUnloading();
    resetScene();
    m_scene.clearPools();
    clearComponentDescriptors();
    std::string err;
    const bool ok = GameModule::reload(toUtf8(projectDir()), &err);
    if (!ok) {
        std::cerr << "[Module] " << err << std::endl;
        if (error) *error = fromUtf8(err);
    }
    restoreSnapshot(snapshot);   // module raté : ses composants restent manquants mais gardés
    setDirty(dirty);
    emit codeReloaded();
    return ok;
}

void EditorContext::removeMissingComponent(Entity e, const std::string& name) {
    if (!isValid(e) || !removeMissing(e, name)) return;
    emit entityModified(e, nullptr);
    emit componentsChanged(e);
}

bool EditorContext::removeMissing(Entity e, const std::string& name) {
    if (!m_scene.hasComponent<MissingComponents>(e)) return false;
    Json& missing = m_scene.getComponent<MissingComponents>(e).components;
    if (missing.erase(name) == 0) return false;
    if (missing.empty()) m_scene.removeComponent<MissingComponents>(e);
    return true;
}

void EditorContext::removeBehavior(Entity e, std::size_t index) {
    if (!isValid(e) || !m_scene.hasComponent<Script>(e)) return;
    Script& script = m_scene.getComponent<Script>(e);
    script.remove(index);
    if (script.empty()) m_scene.removeComponent<Script>(e);
    emit entityModified(e, nullptr);
    emit componentsChanged(e);
}

QByteArray EditorContext::entitiesToMime(const std::vector<Entity>& entities) {
    QByteArray data;
    for (Entity e : entities) data += QByteArray::number(e.index) + ':' + QByteArray::number(e.generation) + '\n';
    return data;
}

std::vector<Entity> EditorContext::entitiesFromMime(const QByteArray& data) const {
    std::vector<Entity> out;
    for (const QByteArray& line : data.split('\n')) {
        const QList<QByteArray> parts = line.split(':');
        if (parts.size() != 2) continue;
        const Entity e{ parts[0].toUInt(), parts[1].toUInt() };
        if (isValid(e)) out.push_back(e);
    }
    return out;
}

QString EditorContext::defaultPrefabPath(Entity root, const QString& folder) {
    QString base = displayName(root).trimmed();
    for (QChar& ch : base) if (QString("\\/:*?\"<>|").contains(ch)) ch = '_';   // caractères interdits (Windows)
    if (base.isEmpty()) base = "Prefab";
    const QString dir = !folder.isEmpty() ? folder : (hasProject() ? projectDir() : QDir::homePath()) + "/prefabs";
    QString path = dir + "/" + base + kPrefabExtension;
    for (int i = 2; QFileInfo::exists(path); ++i) path = QString("%1/%2 %3%4").arg(dir, base).arg(i).arg(kPrefabExtension);
    return path;
}

bool EditorContext::createPrefab(Entity root, const QString& path, QString* error) {
    if (!isValid(root)) { if (error) *error = tr("Aucune entité."); return false; }
    std::string err;
    const std::vector<Entity> group = prefabGroup(m_scene, root);
    const std::string name = toUtf8(QFileInfo(path).completeBaseName());
    if (!savePrefab(m_scene, group, name, toUtf8(path), &err)) { if (error) *error = fromUtf8(err); return false; }
    emit statusMessage(tr("Prefab créé : %1 (%2 entité(s))").arg(QDir::toNativeSeparators(path)).arg(group.size()));
    std::cout << "[Prefab] Cree : " << toUtf8(QDir::toNativeSeparators(path)) << std::endl;
    return true;
}

std::vector<Entity> EditorContext::instantiatePrefab(const QString& path, std::optional<sf::Vector2f> position, QString* error) {
    std::string text, err;
    if (!readFile(toUtf8(path), text, &err)) { if (error) *error = fromUtf8(err); return {}; }
    const Json j = Json::parse(text, nullptr, false);   // relu à chaque fois : le prefab a pu changer
    const SceneLoadResult r = ::instantiatePrefab(m_scene, j, position);
    for (const std::string& w : r.warnings) std::cerr << "[Prefab] " << w << std::endl;
    if (!r.ok) { if (error) *error = tr("%1 : %2").arg(QFileInfo(path).fileName(), fromUtf8(r.error)); return {}; }
    loadTilemaps(m_scene, toUtf8(projectDir()));   // prefab avec une tilemap
    snapAllFollowers();
    emit sceneChanged();
    if (!r.entities.empty()) select(r.entities.front());
    return r.entities;
}

namespace {
constexpr const char* kClipboardMime = "application/x-angevault-prefab";
}

bool EditorContext::copySelection() {
    if (!hasSelection()) return false;
    Json j = prefabToJson(m_scene, { m_selected }, toUtf8(displayName(m_selected)));
    j["category"] = toUtf8(categoryOf(m_selected));   // éditeur seulement : le collage reste dans le même dossier
    auto* mime = new QMimeData;
    mime->setData(kClipboardMime, QByteArray::fromStdString(j.dump()));
    QGuiApplication::clipboard()->setMimeData(mime);
    m_pasteCount = 1;
    return true;
}

bool EditorContext::cutSelection() {
    if (!copySelection()) return false;
    m_pasteCount = 0;   // collé à sa place d'origine
    destroyEntity(m_selected);
    return true;
}

std::vector<Entity> EditorContext::paste() {
    const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
    if (!mime || !mime->hasFormat(kClipboardMime)) return {};
    const Json j = Json::parse(mime->data(kClipboardMime).toStdString(), nullptr, false);
    const SceneLoadResult r = ::instantiatePrefab(m_scene, j, std::nullopt);
    if (!r.ok || r.entities.empty()) return {};

    const TileMapData* map = activeMap();
    const sf::Vector2f step = map ? map->tileSize : sf::Vector2f{ 16.f, 16.f };
    for (Entity e : r.entities)
        if (m_scene.hasComponent<Transform2D>(e)) m_scene.getComponent<Transform2D>(e).move(step * float(m_pasteCount));
    ++m_pasteCount;

    const QString category = fromUtf8(j.value("category", std::string()));
    if (m_categories.contains(category))
        for (Entity e : r.entities) setCategory(e, category);
    loadTilemaps(m_scene, toUtf8(projectDir()));
    snapAllFollowers();
    emit sceneChanged();
    select(r.entities.front());
    return r.entities;
}

std::vector<Entity> EditorContext::dropFiles(const QStringList& paths, Entity target, std::optional<sf::Vector2f> position) {
    std::vector<Entity> created;
    QStringList done, problems;
    for (const QString& path : paths) {
        const QFileInfo fi(path);
        const QString ext = fi.suffix().toLower();
        if ("." + ext == QString(kPrefabExtension)) {
            QString err;
            const std::vector<Entity> made = instantiatePrefab(path, position, &err);
            if (made.empty()) problems << err;
            else { created.insert(created.end(), made.begin(), made.end()); done << fi.completeBaseName(); }
        } else if (ext == "map") {   // une tilemap existante : nouvelle entité Tilemap
            QString err;
            const Entity e = addTilemapFromFile(path, &err);
            if (isValid(e)) { created.push_back(e); done << fi.completeBaseName(); }
            else problems << err;
        } else if (ext == "tileset") {   // un tileset : ajouté à la tilemap active
            TileMapData* map = activeMap();
            auto ts = std::make_shared<Tileset>();
            std::string err;
            const QString rel = QDir(projectDir()).relativeFilePath(path);
            ts->file = toUtf8(rel.startsWith("..") ? path : rel);
            if (!map) problems << tr("Ajoutez d'abord une tilemap à la scène (Hierarchy > +)");
            else if (!loadTileset(*ts, toUtf8(path), &err)) problems << fromUtf8(err);
            else {
                const int slot = map->addTileset(ts);
                done << fi.completeBaseName();
                notifyTilesChanged();
                setBrush(TileBrush{ slot, map->tileset(slot)->isAutotile(), map->tileset(slot)->previewTile() });
            }
        } else if (ext == "h" || ext == "hpp") {
            // Comportements (REGISTER_BEHAVIOR) et composants de jeu (REGISTER_COMPONENT) déclarés dans ce fichier
            const std::vector<std::string> names = BehaviorFactory::get().namesInFile(toUtf8(fi.fileName()));
            const auto components = GameComponentRegistry::get().inFile(toUtf8(fi.fileName()));
            if (names.empty() && components.empty()) {
                problems << tr("« %1 » : rien de compilé dedans (REGISTER_BEHAVIOR / REGISTER_COMPONENT manquant, "
                               "ou recompilez l'éditeur)").arg(fi.fileName());
            } else if (!isValid(target)) {
                problems << tr("Déposez « %1 » sur une entité").arg(fi.fileName());
            } else {
                for (const std::string& n : names) if (addBehavior(target, n)) done << fromUtf8(n);
                for (const GameComponentInfo* info : components) {
                    if (info->has(m_scene, target)) continue;
                    info->add(m_scene, target);
                    done << fromUtf8(info->name);
                    emit entityModified(target, nullptr);
                    emit componentsChanged(target);
                }
            }
        } else {
            problems << tr("« %1 » : ni un prefab, ni une tilemap (.map), ni un tileset (.tileset), ni un comportement (.h)").arg(fi.fileName());
        }
    }
    if (!problems.isEmpty()) emit statusMessage(problems.join("  —  "));
    else if (!done.isEmpty()) emit statusMessage(tr("Ajouté : %1").arg(done.join(", ")));
    return created;
}

// ---- Tilemaps ------------------------------------------------------------------------------------

Entity EditorContext::activeTilemap() {
    if (isValid(m_selected) && m_scene.hasComponent<Tilemap>(m_selected)) return m_selected;
    if (isValid(m_activeTilemap) && m_scene.hasComponent<Tilemap>(m_activeTilemap)) return m_activeTilemap;
    Entity first = NULL_ENTITY;
    m_scene.view<Tilemap>([&](Entity e, Tilemap&) { if (first == NULL_ENTITY) first = e; });
    return first;
}

TileMapData* EditorContext::activeMap() {
    const Entity e = activeTilemap();
    return isValid(e) ? m_scene.getComponent<Tilemap>(e).data.get() : nullptr;
}

sf::Vector2f EditorContext::activeMapOffset() {
    const Entity e = activeTilemap();
    return (isValid(e) && m_scene.hasComponent<Transform2D>(e)) ? m_scene.getComponent<Transform2D>(e).getPosition()
                                                                : sf::Vector2f{};
}

sf::Vector2f EditorContext::activeLayerOffset() {
    sf::Vector2f o = activeMapOffset();
    if (const TileMapData* map = activeMap(); map && map->validLayer(activeLayer())) o.y -= map->layer(activeLayer())->height;
    return o;
}

void EditorContext::refreshActiveTilemap() {
    if (m_restoring) return;   // restoreSnapshot émet tilemapChanged une seule fois à la fin
    const Entity e = activeTilemap();
    if (e == m_activeTilemap) return;
    m_activeTilemap = e;
    emit tilemapChanged();
}

void EditorContext::notifyMapEdited() {
    if (!m_loading) setDirty(true);
    markChanged();
}

// ---- Layers ------------------------------------------------------------------------------------


TileMapData* EditorContext::mapOf(Entity tilemap) {
    return (isValid(tilemap) && m_scene.hasComponent<Tilemap>(tilemap)) ? m_scene.getComponent<Tilemap>(tilemap).data.get() : nullptr;
}

// PersistentId : le layer actif survit à un Ctrl+Z, qui recrée les entités
quint64 EditorContext::layerKey(Entity tilemap) {
    if (m_scene.hasComponent<PersistentId>(tilemap)) return m_scene.getComponent<PersistentId>(tilemap).value;
    return entityKey(tilemap);
}

int EditorContext::activeLayer() { return activeLayer(activeTilemap()); }

int EditorContext::activeLayer(Entity tilemap) {
    const TileMapData* map = mapOf(tilemap);
    if (!map || map->layerCount() == 0) return -1;
    return std::clamp(m_activeLayers.value(layerKey(tilemap), 0), 0, map->layerCount() - 1);
}

void EditorContext::setActiveLayer(Entity tilemap, int layer) {
    const TileMapData* map = mapOf(tilemap);
    if (!map || !map->validLayer(layer)) return;
    const bool changed = activeLayer(tilemap) != layer;
    m_activeLayers.insert(layerKey(tilemap), layer);
    if (m_selected != tilemap) select(tilemap);
    if (changed) emit activeLayerChanged(tilemap, layer);
}

// les layers font partie de la carte : une étape d'historique et la Hierarchy à refaire
void EditorContext::layersEdited(TileMapData& map) {
    map.modified = true;
    ++map.version;
    setDirty(true);
    emit sceneChanged();
    emit tilemapChanged();
}

int EditorContext::addLayer(Entity tilemap) {
    TileMapData* map = mapOf(tilemap);
    if (!map) return -1;
    QStringList names;
    for (int l = 0; l < map->layerCount(); ++l) names << fromUtf8(map->layer(l)->name);
    QString name = "layer";
    for (int i = 2; names.contains(name); ++i) name = QString("layer %1").arg(i);
    const int layer = map->addLayer(toUtf8(name), TileLayerMode::Below, activeLayer(tilemap) + 1);
    m_activeLayers.insert(layerKey(tilemap), layer);
    layersEdited(*map);
    emit activeLayerChanged(tilemap, layer);
    return layer;
}

void EditorContext::removeLayer(Entity tilemap, int layer) {
    TileMapData* map = mapOf(tilemap);
    if (!map || !map->validLayer(layer) || map->layerCount() <= 1) return;   // une carte garde au moins un layer
    const int active = activeLayer(tilemap);
    map->removeLayer(layer);
    m_activeLayers.insert(layerKey(tilemap), std::max(0, active > layer ? active - 1 : std::min(active, map->layerCount() - 1)));
    layersEdited(*map);
    emit activeLayerChanged(tilemap, activeLayer(tilemap));
}

void EditorContext::moveLayer(Entity tilemap, int from, int to) {
    TileMapData* map = mapOf(tilemap);
    if (!map || !map->validLayer(from) || !map->validLayer(to) || from == to) return;
    // le layer actif reste le même layer
    int active = activeLayer(tilemap);
    if (active == from) active = to;
    else if (from < active && to >= active) --active;
    else if (from > active && to <= active) ++active;
    map->moveLayer(from, to);
    m_activeLayers.insert(layerKey(tilemap), active);
    layersEdited(*map);
    emit activeLayerChanged(tilemap, active);
}

void EditorContext::renameLayer(Entity tilemap, int layer, const QString& name) {
    TileMapData* map = mapOf(tilemap);
    const QString trimmed = name.trimmed();
    if (!map || !map->validLayer(layer) || trimmed.isEmpty() || fromUtf8(map->layer(layer)->name) == trimmed) return;
    map->layer(layer)->name = toUtf8(trimmed);
    layersEdited(*map);
}

void EditorContext::setLayerMode(Entity tilemap, int layer, TileLayerMode mode) {
    TileMapData* map = mapOf(tilemap);
    if (!map || !map->validLayer(layer) || map->layer(layer)->mode == mode) return;
    map->layer(layer)->mode = mode;
    layersEdited(*map);
}

void EditorContext::setLayerHeight(Entity tilemap, int layer, float height) {
    TileMapData* map = mapOf(tilemap);
    if (!map || !map->validLayer(layer) || map->layer(layer)->height == height) return;
    map->layer(layer)->height = height;
    layersEdited(*map);
}

void EditorContext::setLayerHidden(Entity tilemap, int layer, bool hidden) {
    TileMapData* map = mapOf(tilemap);
    if (!map || !map->validLayer(layer)) return;
    map->layer(layer)->hidden = hidden;
    emit layerVisibilityChanged(tilemap, layer);
}

void EditorContext::notifyTilesChanged() {
    if (TileMapData* map = activeMap()) { map->modified = true; ++map->version; }
    setDirty(true);
    markChanged();
    emit tilemapChanged();
}

void EditorContext::notifyTilesetSaved(const std::shared_ptr<Tileset>& tileset) {
    if (!tileset) return;
    m_scene.view<Tilemap>([&](Entity, Tilemap& tm) {
        if (!tm.data) return;
        for (auto& ts : tm.data->tilesets)
            if (ts && ts != tileset && ts->file == tileset->file) { *ts = *tileset; ++tm.data->version; }
    });
    if (TileMapData* map = activeMap()) ++map->version;
    emit tilemapChanged();
}

Entity EditorContext::createTilemap(TileMapOrientation orientation, int width, int height, QString* error) {
    if (!hasProject()) { if (error) *error = tr("Ouvrez d'abord un projet."); return NULL_ENTITY; }
    const bool iso = orientation == TileMapOrientation::Isometric;
    const QString base = iso ? "tilemap_iso" : "tilemap";
    QString rel = QString("maps/%1.map").arg(base);
    for (int i = 2; QFileInfo::exists(projectDir() + "/" + rel); ++i) rel = QString("maps/%1_%2.map").arg(base).arg(i);

    auto data = makeTileMap(orientation, width, height, toUtf8(projectDir()));   // en mémoire : pas d'enregistrement ici

    Entity e = m_scene.createEntity();
    m_scene.addComponent<NameComponent>(e, toUtf8(QFileInfo(rel).completeBaseName()));
    m_scene.addComponent<Transform2D>(e);
    m_scene.addComponent<PersistentId>(e).value = generatePersistentId();
    Tilemap& tm = m_scene.addComponent<Tilemap>(e);
    tm.file = toUtf8(rel);
    tm.data = std::move(data);
    emit sceneChanged();
    select(e);
    emit statusMessage(tr("Tilemap créée : %1 — ajoutez ses tiles dans le panneau Tile Palette").arg(rel));
    return e;
}

Entity EditorContext::addTilemapFromFile(const QString& mapPath, QString* error) {
    auto data = std::make_shared<TileMapData>();
    std::string err;
    if (!loadTileMap(*data, toUtf8(mapPath), toUtf8(projectDir()), &err)) { if (error) *error = fromUtf8(err); return NULL_ENTITY; }
    Entity e = m_scene.createEntity();
    m_scene.addComponent<NameComponent>(e, toUtf8(QFileInfo(mapPath).completeBaseName()));
    m_scene.addComponent<Transform2D>(e);
    m_scene.addComponent<PersistentId>(e).value = generatePersistentId();
    Tilemap& tm = m_scene.addComponent<Tilemap>(e);
    tm.file = hasProject() ? m_project.relative(toUtf8(QFileInfo(mapPath).absoluteFilePath())) : toUtf8(mapPath);
    tm.data = std::move(data);
    emit sceneChanged();
    select(e);
    return e;
}

bool EditorContext::setSystemEnabled(const QString& name, bool enabled, QString* error) {
    const std::string key = name.toStdString();
    if (enabled) m_project.systems.erase(key);   // activé = valeur par défaut, inutile de l'écrire
    else m_project.systems[key] = false;
    if (!hasProject()) return true;
    std::string err;
    if (!m_project.save(&err)) {
        if (error) *error = QString::fromStdString(err);
        return false;
    }
    emit statusMessage(tr("%1 %2 (enregistré dans %3)").arg(name, enabled ? tr("activé") : tr("désactivé"),
                                                            QFileInfo(projectFile()).fileName()));
    return true;
}
