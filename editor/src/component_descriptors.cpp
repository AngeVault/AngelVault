#include "component_descriptors.h"

#include "components/camera2d.h"
#include "components/camera_bounds.h"
#include "components/camera_control.h"
#include "components/camera_follow.h"
#include "components/camera_shake.h"
#include "components/collider2d.h"
#include "components/day_night_cycle.h"
#include "components/dont_destroy.h"
#include "components/geometry.h"
#include "components/interaction.h"
#include "components/chest.h"
#include "components/inventory.h"
#include "components/pickup.h"
#include "components/quest.h"
#include "components/map_transition.h"
#include "components/name.h"
#include "components/spawn_point.h"
#include "components/sprite_animator.h"
#include "components/rigid_body2d.h"
#include "components/script_component.h"
#include "components/transform2d.h"
#include "components/UIText.h"
#include "ecs/behavior_factory.h"
#include "ecs/game_components.h"
#include "tilemap/tilemap.h"
#include "components/steering_component.h"
#include "components/steeringSeek_component.h"
#include "components/steeringFlee_component.h"
#include "components/steeringWander_component.h"
#include "components/wanderZone_component.h"
#include "components/tableau_deplacement.h"
#include "components/steeringAStar_component.h"

#include <QColor>
#include <QHash>
#include <algorithm>
#include <QPointF>
#include <cmath>
#include <typeinfo>

#include "components/Dialog.h"
#include "components/audio_listener.h"
#include "components/audio_source.h"
#include "components/audio_zone.h"
#include "components/UIButton.h"


/**
 * @file component_descriptors.cpp
 * @brief Builds metadata used by the editor to inspect and edit ECS components.
 *
 * This file is the bridge between the runtime ECS component types and the Qt-based
 * inspector UI. Its purpose is to describe, for each component:
 * - whether it exists on an entity,
 * - how to add/remove it,
 * - which fields to display and how to read/write them.
 *
 * The model is intentionally generic: helper functions generate FieldDesc values
 * from component member references, so the editor can expose values to widgets
 * without needing hardcoded per-field code for each component.
 *
 * The descriptor system is centered around:
 * - QVariant conversion between SFML and Qt types,
 * - per-component field builders,
 * - runtime reflection for script-driven behavior properties.
 */

namespace {

/**
 * Converts an SFML 2D vector into a Qt point-based QVariant.
 *
 * The editor UI generally uses QPointF/QVariant to represent 2D values.
 *
 * @param v The SFML vector to convert.
 * @return A QVariant carrying a QPointF.
 */
QVariant v2(sf::Vector2f v) { return QPointF(v.x, v.y); }

/**
 * Converts a QVariant representing a 2D point into an SFML vector.
 *
 * @param v The QVariant carrying a 2D point.
 * @return The equivalent sf::Vector2f.
 */
sf::Vector2f toV2(const QVariant& v) { const QPointF p = v.toPointF(); return { float(p.x()), float(p.y()) }; }

/**
 * Converts an SFML integer vector into a Qt point-based QVariant.
 *
 * @param v The integer SFML vector.
 * @return A QVariant containing the point representation.
 */
QVariant v2i(sf::Vector2i v) { return QPointF(v.x, v.y); }

/**
 * Converts a QVariant point into an SFML integer vector.
 *
 * @param v QVariant containing point coordinates.
 * @return Equivalent sf::Vector2i.
 */
sf::Vector2i toV2i(const QVariant& v) { const QPointF p = v.toPointF(); return { int(p.x()), int(p.y()) }; }

/**
 * Converts an SFML color into a QVariant backed by QColor.
 *
 * @param c SFML color.
 * @return QVariant containing a QColor.
 */
QVariant col(sf::Color c) { return QColor(c.r, c.g, c.b, c.a); }

/**
 * Converts a QColor QVariant into an SFML color.
 *
 * @param v QVariant representing a QColor.
 * @return Equivalent sf::Color with alpha preserved.
 */
sf::Color toCol(const QVariant& v) {
    const QColor c = v.value<QColor>();
    return sf::Color(uint8_t(c.red()), uint8_t(c.green()), uint8_t(c.blue()), uint8_t(c.alpha()));
}

/**
 * Creates a FieldDesc for a floating-point property backed by a component member.
 *
 * This helper is used to expose a field such as mass, radius, friction, etc.
 * as editable data in the inspector. The getter/setter capture the target
 * entity and component by reference and read/write the underlying value.
 *
 * @tparam C Component type.
 * @tparam Acc Accessor function returning a float reference for the component.
 * @param r Registry used to access the component.
 * @param e Entity owning the component.
 * @param name User-facing field name.
 * @param acc Function returning a reference to the underlying float.
 * @param min Minimum value allowed in the inspector.
 * @param max Maximum value allowed in the inspector.
 * @param step Increment used by numeric editors.
 * @return A field description ready to be displayed in the editor.
 */
template<typename C, typename Acc>
FieldDesc floatRef(Registry& r, Entity e, QString name, Acc acc, double min = -1e9, double max = 1e9, double step = 1.0) {
    FieldDesc f{ name, FieldKind::Float };
    f.get = [&r, e, acc] { return QVariant(double(acc(r.getComponent<C>(e)))); };
    f.set = [&r, e, acc](const QVariant& v) { acc(r.getComponent<C>(e)) = float(v.toDouble()); };
    f.min = min; f.max = max; f.step = step;
    return f;
}

/**
 * Creates a FieldDesc for an integer property backed by a component member.
 *
 * @tparam C Component type.
 * @tparam Acc Accessor function returning an int reference.
 * @param r Registry used to access the component.
 * @param e Entity owning the component.
 * @param name User-facing field name.
 * @param acc Function returning a reference to the integer field.
 * @return A field description ready for the inspector.
 */
template<typename C, typename Acc>
FieldDesc intRef(Registry& r, Entity e, QString name, Acc acc) {
    FieldDesc f{ name, FieldKind::Int };
    f.get = [&r, e, acc] { return QVariant(acc(r.getComponent<C>(e))); };
    f.set = [&r, e, acc](const QVariant& v) { acc(r.getComponent<C>(e)) = v.toInt(); };
    return f;
}

/**
 * Creates a FieldDesc for a boolean property backed by a component member.
 *
 * @tparam C Component type.
 * @tparam Acc Accessor function returning a bool reference.
 * @param r Registry used to access the component.
 * @param e Entity owning the component.
 * @param name User-facing field name.
 * @param acc Function returning a reference to the boolean field.
 * @param readOnly If true, the field is shown but not editable.
 * @return A field description ready for the inspector.
 */
template<typename C, typename Acc>
FieldDesc boolRef(Registry& r, Entity e, QString name, Acc acc, bool readOnly = false) {
    FieldDesc f{ name, FieldKind::Bool };
    f.get = [&r, e, acc] { return QVariant(bool(acc(r.getComponent<C>(e)))); };
    if (!readOnly) f.set = [&r, e, acc](const QVariant& v) { acc(r.getComponent<C>(e)) = v.toBool(); };
    return f;
}

/**
 * Creates a FieldDesc for a 2D vector property backed by a component member.
 *
 * @tparam C Component type.
 * @tparam Acc Accessor function returning an sf::Vector2f reference.
 * @param r Registry used to access the component.
 * @param e Entity owning the component.
 * @param name User-facing field name.
 * @param acc Function returning a reference to the vector field.
 * @param step Numeric increment used when editing the vector.
 * @return A field description ready for the inspector.
 */
template<typename C, typename Acc>
FieldDesc vecRef(Registry& r, Entity e, QString name, Acc acc, double step = 1.0) {
    FieldDesc f{ name, FieldKind::Vec2 };
    f.get = [&r, e, acc] { return v2(acc(r.getComponent<C>(e))); };
    f.set = [&r, e, acc](const QVariant& v) { acc(r.getComponent<C>(e)) = toV2(v); };
    f.step = step;
    return f;
}

/**
 * Creates a FieldDesc for a color property backed by a component member.
 *
 * @tparam C Component type.
 * @tparam Acc Accessor function returning an sf::Color reference.
 * @param r Registry used to access the component.
 * @param e Entity owning the component.
 * @param name User-facing field name.
 * @param acc Function returning a reference to the color field.
 * @return A field description ready for the inspector.
 */
template<typename C, typename Acc>
FieldDesc colorRef(Registry& r, Entity e, QString name, Acc acc) {
    FieldDesc f{ name, FieldKind::Color };
    f.get = [&r, e, acc] { return col(acc(r.getComponent<C>(e))); };
    f.set = [&r, e, acc](const QVariant& v) { acc(r.getComponent<C>(e)) = toCol(v); };
    return f;
}

/**
 * Creates a FieldDesc for a string property backed by a component member.
 *
 * @tparam C Component type.
 * @tparam Acc Accessor function returning a std::string reference.
 * @param r Registry used to access the component.
 * @param e Entity owning the component.
 * @param name User-facing field name.
 * @param acc Function returning a reference to the string field.
 * @return A field description ready for the inspector.
 */
template<typename C, typename Acc>
FieldDesc stringRef(Registry& r, Entity e, QString name, Acc acc) {
    FieldDesc f{ name, FieldKind::String };
    f.get = [&r, e, acc] { return QVariant(QString::fromStdString(acc(r.getComponent<C>(e)))); };
    f.set = [&r, e, acc](const QVariant& v) { acc(r.getComponent<C>(e)) = v.toString().toStdString(); };
    return f;
}

/**
 * Creates a static label field.
 *
 * A label is not editable; it is used to display read-only information like
 * "Rectangle", "Cercle", or the name of a script behavior.
 *
 * @param name Field name shown in the inspector.
 * @param text Value to display.
 * @return A read-only FieldDesc of type Label.
 */
FieldDesc label(QString name, QString text) {
    FieldDesc f{ name, FieldKind::Label };
    f.get = [text] { return QVariant(text); };
    return f;
}

/**
 * Adds common drawing style fields to the output vector for geometry shapes.
 *
 * This groups properties shared by box, circle, and polygon shapes:
 * - fill color,
 * - outline color,
 * - outline thickness,
 * - texture id.
 *
 * @tparam Pick Accessor returning a Geometry::ShapeStyle reference.
 * @param out Output vector receiving field descriptions.
 * @param r Registry used to access the Geometry component.
 * @param e Entity owning the Geometry.
 * @param pick Function selecting the appropriate ShapeStyle.
 */
template<typename Pick>
void styleFields(std::vector<FieldDesc>& out, Registry& r, Entity e, Pick pick) {
    out.push_back(colorRef<Geometry>(r, e, QObject::tr("Remplissage"), [pick](Geometry& g) -> sf::Color& { return pick(g).fillColor; }));
    out.push_back(colorRef<Geometry>(r, e, QObject::tr("Contour"), [pick](Geometry& g) -> sf::Color& { return pick(g).outlineColor; }));
    out.push_back(floatRef<Geometry>(r, e, QObject::tr("Épaisseur contour"),
                                     [pick](Geometry& g) -> float& { return pick(g).outlineThickness; }, 0, 100, 0.5));
    out.push_back(stringRef<Geometry>(r, e, QObject::tr("Texture"), [pick](Geometry& g) -> std::string& { return pick(g).textureId; }));
}

/**
 * Normalizes a C++ type name for display in the editor.
 *
 * This strips leading qualifiers such as "class " or "struct " and removes the
 * leading numeric prefix produced by some compilers for type names.
 *
 * Example:
 * - "class PlayerBehavior" -> "PlayerBehavior"
 * - "14PlayerBehavior" -> "PlayerBehavior"
 *
 * @param raw Raw type name from typeid(...).name().
 * @return The cleaned type name ready for UI display.
 */
QString cleanTypeName(const char* raw) {
    QString n = QString::fromLatin1(raw);
    n.remove(QStringLiteral("class ")).remove(QStringLiteral("struct "));
    int i = 0;
    while (i < n.size() && n[i].isDigit()) ++i;
    return n.mid(i);
}

/**
 * Changes the shape of a Collider2D (Rectangle / Cercle / Ellipse / Capsule / Polygone),
 * keeping roughly the same size (bounding half-extents) and the offset.
 */
void setColliderShape(Collider2D& c, int kind) {
    using C = Collider2D;
    if (kind == int(c.type())) return;
    sf::Vector2f half{ 16.f, 16.f };
    std::visit([&](const auto& s) {
        using T = std::decay_t<decltype(s)>;
        if constexpr (std::is_same_v<T, C::Box>) half = s.halfSize;
        else if constexpr (std::is_same_v<T, C::Circle>) half = { s.radius, s.radius };
        else if constexpr (std::is_same_v<T, C::Ellipse>) half = s.radii;
        else if constexpr (std::is_same_v<T, C::Capsule>) half = { s.radius, s.height * 0.5f };
        else if (!s.points.empty()) {
            sf::Vector2f mn = s.points[0], mx = s.points[0];
            for (sf::Vector2f p : s.points) { mn = { std::min(mn.x, p.x), std::min(mn.y, p.y) }; mx = { std::max(mx.x, p.x), std::max(mx.y, p.y) }; }
            half = (mx - mn) * 0.5f;
        }
    }, c.shape);
    half = { std::max(half.x, 1.f), std::max(half.y, 1.f) };
    switch (C::ShapeType(kind)) {
    case C::ShapeType::Box:     c.shape = C::Box{ half }; break;
    case C::ShapeType::Circle:  c.shape = C::Circle{ std::max(half.x, half.y) }; break;
    case C::ShapeType::Ellipse: c.shape = C::Ellipse{ half }; break;
    case C::ShapeType::Capsule: c.shape = C::Capsule{ half.x, std::max(half.y * 2.f, half.x * 2.f) }; break;
    case C::ShapeType::Polygon:
        c.shape = C::Polygon{ { { -half.x, -half.y }, { half.x, -half.y }, { half.x, half.y }, { -half.x, half.y } } };
        break;
    }
}

/**
 * Changes the shape held by a Geometry (Rectangle / Cercle / Polygone / Sprite).
 *
 * The new shape keeps what makes sense from the old one: its size
 * (half-size, radius, sprite rect...) and its style (colors, texture).
 *
 * @param geo Geometry to modify.
 * @param kind Index of the new shape: 0 box, 1 circle, 2 polygon, 3 sprite (variant order).
 */
void setGeometryShape(Geometry& geo, int kind) {
    if (kind < 0 || kind > 3 || int(geo.data.index()) == kind) return;

    // Ce qu'on garde de l'ancienne forme : une demi-taille et un style
    sf::Vector2f half{ 16.f, 16.f };
    Geometry::ShapeStyle style;
    sf::IntRect spriteRect{};
    std::visit([&](auto& s) {
        using T = std::decay_t<decltype(s)>;
        if constexpr (std::is_same_v<T, Geometry::BoxData>) { half = s.halfSize; style = s.style; }
        else if constexpr (std::is_same_v<T, Geometry::CircleData>) { half = { s.radius, s.radius }; style = s.style; }
        else if constexpr (std::is_same_v<T, Geometry::PolygonData>) {
            style = s.style;
            if (!s.points.empty()) {
                sf::Vector2f m{ 0.f, 0.f };
                for (const sf::Vector2f& p : s.points) m = { std::max(m.x, std::abs(p.x)), std::max(m.y, std::abs(p.y)) };
                half = m;
            }
        } else {   // Sprite
            half = { s.rect.size.x / 2.f, s.rect.size.y / 2.f };
            style.fillColor = s.tint;
            style.textureId = s.textureId;
            spriteRect = s.rect;
        }
    }, geo.data);
    if (half.x <= 0.f) half.x = 16.f;
    if (half.y <= 0.f) half.y = 16.f;

    switch (kind) {
    case 0: geo.data = Geometry::BoxData{ half, style }; break;
    case 1: geo.data = Geometry::CircleData{ std::max(half.x, half.y), style }; break;
    case 2: {   // hexagone régulier centré (même repère que les autres formes)
        Geometry::PolygonData poly{ {}, style };
        for (int i = 0; i < 6; ++i) {
            const float a = 3.14159265f * 2.f * i / 6.f - 3.14159265f / 2.f;
            poly.points.push_back({ std::cos(a) * half.x, std::sin(a) * half.y });
        }
        geo.data = poly;
        break;
    }
    default: {
        if (spriteRect.size.x <= 0 || spriteRect.size.y <= 0)
            spriteRect = sf::IntRect({ 0, 0 }, { int(half.x * 2.f), int(half.y * 2.f) });
        geo.data = Geometry::SpriteData{ style.textureId, spriteRect, style.fillColor };
        break;
    }
    }
}

/**
 * Builds the full list of component descriptors for the editor inspector.
 *
 * Each descriptor contains:
 * - the component name,
 * - a predicate to test if the component exists on an entity,
 * - add/remove callbacks,
 * - field descriptions used by the property panel.
 *
 * @return A vector describing all supported components.
 */
std::vector<ComponentDesc> build() {
    std::vector<ComponentDesc> list;

    // ---------------------------------------------------------------- Transform2D
    {
        /**
         * Describes the Transform2D component.
         *
         * Exposes:
         * - position,
         * - rotation,
         * - scale,
         * - depth.
         */
        ComponentDesc d{ "Transform2D" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Transform2D>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<Transform2D>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Transform2D>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            FieldDesc pos{ QObject::tr("Position"), FieldKind::Vec2 };
            pos.get = [&r, e] { return v2(r.getComponent<Transform2D>(e).getPosition()); };
            // Entité qui suit une cible (CameraFollow) : position dictée par la cible -> lecture seule
            const bool locked = r.hasComponent<CameraFollow>(e) && r.isValid(r.getComponent<CameraFollow>(e).target);
            if (!locked)
                pos.set = [&r, e](const QVariant& v) { r.getComponent<Transform2D>(e).setPosition(toV2(v)); };
            f.push_back(pos);

            FieldDesc rot{ QObject::tr("Rotation (°)"), FieldKind::Float };
            rot.get = [&r, e] { return QVariant(double(r.getComponent<Transform2D>(e).getRotation().asDegrees())); };
            rot.set = [&r, e](const QVariant& v) { r.getComponent<Transform2D>(e).setRotation(sf::degrees(float(v.toDouble()))); };
            rot.min = -36000; rot.max = 36000;
            f.push_back(rot);

            FieldDesc scale{ QObject::tr("Échelle"), FieldKind::Vec2 };
            scale.get = [&r, e] { return v2(r.getComponent<Transform2D>(e).getScale()); };
            scale.set = [&r, e](const QVariant& v) { r.getComponent<Transform2D>(e).setScale(toV2(v)); };
            scale.step = 0.1;
            f.push_back(scale);

            f.push_back(floatRef<Transform2D>(r, e, QObject::tr("Profondeur"), [](Transform2D& t) -> float& { return t.depth; }));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Geometry
    {
        /**
         * Describes the Geometry component.
         *
         * This component can hold several geometry variants:
         * - box,
         * - circle,
         * - polygon,
         * - sprite.
         *
         * Depending on the active variant, different fields are exposed:
         * - box: half-size and style settings,
         * - circle: radius and style settings,
         * - polygon: shape label and style settings,
         * - sprite: texture, rect position, rect size, tint.
         */
        ComponentDesc d{ "Geometry" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Geometry>(e); };
        d.add = [](Registry& r, Entity e) {
            r.addComponent<Geometry>(e, Geometry::BoxData{ { 16.f, 16.f }, { sf::Color::White, sf::Color::Transparent, 0.f, "" } }, 1);
        };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Geometry>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(intRef<Geometry>(r, e, QObject::tr("Calque"), [](Geometry& g) -> int& { return g.layer; }));
            f.push_back(boolRef<Geometry>(r, e, QObject::tr("afiché en HUD"), [](Geometry& g) -> bool& { return g.isHUD; }));
            Geometry& geo = r.getComponent<Geometry>(e);

            // Forme : liste déroulante (même ordre que le std::variant Geometry::GeoData)
            FieldDesc shape{ QObject::tr("Forme"), FieldKind::Choice };
            shape.choices = { QObject::tr("Rectangle"), QObject::tr("Cercle"), QObject::tr("Polygone"), QObject::tr("Sprite") };
            shape.get = [&r, e] { return QVariant(int(r.getComponent<Geometry>(e).data.index())); };
            shape.set = [&r, e](const QVariant& v) { setGeometryShape(r.getComponent<Geometry>(e), v.toInt()); };
            shape.rebuildOnChange = true;
            f.push_back(shape);

            if (std::holds_alternative<Geometry::BoxData>(geo.data)) {
                f.push_back(vecRef<Geometry>(r, e, QObject::tr("Demi-taille"),
                                             [](Geometry& g) -> sf::Vector2f& { return std::get<Geometry::BoxData>(g.data).halfSize; }));
                styleFields(f, r, e, [](Geometry& g) -> Geometry::ShapeStyle& { return std::get<Geometry::BoxData>(g.data).style; });
            } else if (std::holds_alternative<Geometry::CircleData>(geo.data)) {
                f.push_back(floatRef<Geometry>(r, e, QObject::tr("Rayon"),
                                               [](Geometry& g) -> float& { return std::get<Geometry::CircleData>(g.data).radius; }, 0));
                styleFields(f, r, e, [](Geometry& g) -> Geometry::ShapeStyle& { return std::get<Geometry::CircleData>(g.data).style; });
            } else if (std::holds_alternative<Geometry::PolygonData>(geo.data)) {
                const auto n = std::get<Geometry::PolygonData>(geo.data).points.size();
                f.push_back(label(QObject::tr("Points"), QString::number(n)));
                styleFields(f, r, e, [](Geometry& g) -> Geometry::ShapeStyle& { return std::get<Geometry::PolygonData>(g.data).style; });
            } else {
                f.push_back(stringRef<Geometry>(r, e, QObject::tr("Texture"),
                                                [](Geometry& g) -> std::string& { return std::get<Geometry::SpriteData>(g.data).textureId; }));
                FieldDesc pos{ QObject::tr("Zone : position"), FieldKind::Vec2 };
                pos.get = [&r, e] { return v2i(std::get<Geometry::SpriteData>(r.getComponent<Geometry>(e).data).rect.position); };
                pos.set = [&r, e](const QVariant& v) { std::get<Geometry::SpriteData>(r.getComponent<Geometry>(e).data).rect.position = toV2i(v); };
                pos.decimals = 0;
                f.push_back(pos);
                FieldDesc size{ QObject::tr("Zone : taille"), FieldKind::Vec2 };
                size.get = [&r, e] { return v2i(std::get<Geometry::SpriteData>(r.getComponent<Geometry>(e).data).rect.size); };
                size.set = [&r, e](const QVariant& v) { std::get<Geometry::SpriteData>(r.getComponent<Geometry>(e).data).rect.size = toV2i(v); };
                size.decimals = 0; size.min = 0;
                f.push_back(size);
                f.push_back(colorRef<Geometry>(r, e, QObject::tr("Teinte"),
                                               [](Geometry& g) -> sf::Color& { return std::get<Geometry::SpriteData>(g.data).tint; }));
            }
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- RigidBody2D
    {
        /**
         * Describes the RigidBody2D component.
         *
         * Exposes:
         * - mass,
         * - damping / drag,
         * - friction,
         * - static state,
         * - gravity usage,
         * - fixed rotation,
         * - velocity,
         * - grounded flag.
         */
        ComponentDesc d{ "RigidBody2D" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<RigidBody2D>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<RigidBody2D>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<RigidBody2D>(e); };
        d.fields = [](Registry& r, Entity e) {
            using RB = RigidBody2D;
            return std::vector<FieldDesc>{
                floatRef<RB>(r, e, QObject::tr("Masse"), [](RB& b) -> float& { return b.mass; }, 0.001, 1e9, 0.1),
                floatRef<RB>(r, e, QObject::tr("Amortissement"), [](RB& b) -> float& { return b.linearDrag; }, 0, 100, 0.01),
                floatRef<RB>(r, e, QObject::tr("Friction"), [](RB& b) -> float& { return b.friction; }, 0, 10, 0.05),
                boolRef<RB>(r, e, QObject::tr("Statique"), [](RB& b) -> bool& { return b.isStatic; }),
                boolRef<RB>(r, e, QObject::tr("Gravité"), [](RB& b) -> bool& { return b.useGravity; }),
                boolRef<RB>(r, e, QObject::tr("Rotation bloquée"), [](RB& b) -> bool& { return b.fixedRotation; }),
                vecRef<RB>(r, e, QObject::tr("Vitesse"), [](RB& b) -> sf::Vector2f& { return b.velocity; }),
                boolRef<RB>(r, e, QObject::tr("Au sol"), [](RB& b) -> bool& { return b.isGrounded; }, true),
            };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- UIText
    {
        ComponentDesc d{ "UIText" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<UIText>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<UIText>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<UIText>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<UIText>(r,e, QObject::tr("Text"), [](UIText& t) -> std::string& {return t.text;}));
            f.push_back(boolRef<UIText>(r,e, QObject::tr("est de l'HUD"), [](UIText& t) -> bool& {return t.isHUD;}));
            f.push_back(vecRef<UIText>(r,e, QObject::tr("Offset"), [](UIText& t) -> sf::Vector2f& {return t.offset;}));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- UIButton
    {
        ComponentDesc d{ "UIButton" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<UIButton>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<UIButton>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<UIButton>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(colorRef<UIButton>(r,e, QObject::tr("ClickedColor"), [](UIButton& t) -> sf::Color& {return t.clickedColor;}));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- UIButton
    {
        ComponentDesc d{ "Dialog" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Dialog>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<Dialog>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Dialog>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<Dialog>(r,e, QObject::tr("Fichier json"), [](Dialog& di) -> std::string& {return di.filePath;}));
            f.push_back(floatRef<Dialog>(r,e, QObject::tr("Interval d'apparition des caractère"), [](Dialog& di) -> float& {return di.textSpeed;}));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Collider2D
    {
        /**
         * Describes the Collider2D component.
         *
         * The collider may use different shapes:
         * - Box,
         * - Circle,
         * - Ellipse,
         * - Capsule,
         * - Polygon.
         *
         * Each shape exposes specific geometry parameters, while common collider
         * properties are shown for all variants:
         * - offset,
         * - trigger flag,
         * - restitution,
         * - friction.
         */
        ComponentDesc d{ "Collider2D" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Collider2D>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<Collider2D>(e, Collider2D::makeBox({ 16.f, 16.f })); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Collider2D>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = Collider2D;
            std::vector<FieldDesc> f;
            // Forme : liste déroulante (même ordre que Collider2D::ShapeType). Changer garde la taille.
            FieldDesc shape{ QObject::tr("Forme"), FieldKind::Choice };
            shape.choices = { QObject::tr("Rectangle"), QObject::tr("Cercle"), QObject::tr("Ellipse"),
                              QObject::tr("Capsule"), QObject::tr("Polygone") };
            shape.get = [&r, e] { return QVariant(int(r.getComponent<C>(e).type())); };
            shape.set = [&r, e](const QVariant& v) { setColliderShape(r.getComponent<C>(e), v.toInt()); };
            shape.rebuildOnChange = true;
            f.push_back(shape);
            switch (r.getComponent<C>(e).type()) {
            case C::ShapeType::Box:
                f.push_back(vecRef<C>(r, e, QObject::tr("Demi-taille"), [](C& c) -> sf::Vector2f& { return std::get<C::Box>(c.shape).halfSize; }));
                break;
            case C::ShapeType::Circle:
                f.push_back(floatRef<C>(r, e, QObject::tr("Rayon"), [](C& c) -> float& { return std::get<C::Circle>(c.shape).radius; }, 0));
                break;
            case C::ShapeType::Ellipse:
                f.push_back(vecRef<C>(r, e, QObject::tr("Rayons"), [](C& c) -> sf::Vector2f& { return std::get<C::Ellipse>(c.shape).radii; }));
                break;
            case C::ShapeType::Capsule:
                f.push_back(floatRef<C>(r, e, QObject::tr("Rayon"), [](C& c) -> float& { return std::get<C::Capsule>(c.shape).radius; }, 0));
                f.push_back(floatRef<C>(r, e, QObject::tr("Hauteur"), [](C& c) -> float& { return std::get<C::Capsule>(c.shape).height; }, 0));
                break;
            case C::ShapeType::Polygon:
                f.push_back(label(QObject::tr("Points"),
                                  QObject::tr("%1 (outil Taille pour l'agrandir)").arg(std::get<C::Polygon>(r.getComponent<C>(e).shape).points.size())));
                break;
            }
            if (!r.hasComponent<RigidBody2D>(e))
                f.push_back(label(QObject::tr("Physique"),
                                  QObject::tr("Sans RigidBody2D : contact détecté, mais ne bloque pas")));
            f.push_back(vecRef<C>(r, e, QObject::tr("Décalage"), [](C& c) -> sf::Vector2f& { return c.offset; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Déclencheur"), [](C& c) -> bool& { return c.isTrigger; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Rebond"), [](C& c) -> float& { return c.restitution; }, 0, 1, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Friction"), [](C& c) -> float& { return c.friction; }, 0, 1, 0.05));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Caméra
    // Le CameraSystem lit la position dans Transform2D : ajouté si besoin
    auto withTransform = [](Registry& r, Entity e) { if (!r.hasComponent<Transform2D>(e)) r.addComponent<Transform2D>(e); };
    {
        ComponentDesc d{ "Camera2d" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Camera2d>(e); };
        d.add = [withTransform](Registry& r, Entity e) { withTransform(r, e); r.addComponent<Camera2d>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Camera2d>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = Camera2d;
            std::vector<FieldDesc> f;
            f.push_back(floatRef<C>(r, e, QObject::tr("Zoom"), [](C& c) -> float& { return c.zoom; }, 0.01, 100, 0.1));
            f.push_back(floatRef<C>(r, e, QObject::tr("Zoom min"), [](C& c) -> float& { return c.minZoom; }, 0.01, 100, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Zoom max"), [](C& c) -> float& { return c.maxZoom; }, 0.01, 100, 0.1));
            f.push_back(floatRef<C>(r, e, QObject::tr("Rotation (°)"), [](C& c) -> float& { return c.rotation; }, -36000, 36000, 1));
            f.push_back(intRef<C>(r, e, QObject::tr("Priorité"), [](C& c) -> int& { return c.priority; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Active"), [](C& c) -> bool& { return c.active; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Fondu (s)"), [](C& c) -> float& { return c.blendTime; }, 0, 60, 0.1));
            return f;
        };
        list.push_back(d);
    }
    {
        ComponentDesc d{ "CameraFollow" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<CameraFollow>(e); };
        d.add = [withTransform](Registry& r, Entity e) { withTransform(r, e); r.addComponent<CameraFollow>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<CameraFollow>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = CameraFollow;
            std::vector<FieldDesc> f;
            // Cible : glisser la caméra sur une entité dans la Hierarchy (ou clic droit > Suivre)
            FieldDesc target{ QObject::tr("Suit"), FieldKind::Label };
            target.get = [&r, e] {
                const Entity t = r.getComponent<CameraFollow>(e).target;
                if (t == NULL_ENTITY || !r.isValid(t)) return QVariant(QObject::tr("(rien : glisser sur une entité)"));
                if (r.hasComponent<NameComponent>(t) && !r.getComponent<NameComponent>(t).name.empty())
                    return QVariant(QString::fromStdString(r.getComponent<NameComponent>(t).name));
                return QVariant(QObject::tr("Entité %1").arg(t.index));
            };
            f.push_back(target);
            f.push_back(vecRef<C>(r, e, QObject::tr("Décalage"), [](C& c) -> sf::Vector2f& { return c.offset; }, 10));
            f.push_back(floatRef<C>(r, e, QObject::tr("Lissage (s)"), [](C& c) -> float& { return c.smoothTime; }, 0, 10, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Vitesse max"), [](C& c) -> float& { return c.maxSpeed; }, 0, 1e6, 50));
            f.push_back(vecRef<C>(r, e, QObject::tr("Zone morte"), [](C& c) -> sf::Vector2f& { return c.deadZone; }, 5));
            f.push_back(floatRef<C>(r, e, QObject::tr("Avance"), [](C& c) -> float& { return c.lookAhead; }, 0, 1e5, 10));
            f.push_back(floatRef<C>(r, e, QObject::tr("Lissage de l'avance (s)"), [](C& c) -> float& { return c.lookAheadTime; }, 0, 10, 0.05));
            f.push_back(boolRef<C>(r, e, QObject::tr("Se caler au départ"), [](C& c) -> bool& { return c.snapOnStart; }));
            return f;
        };
        list.push_back(d);
    }
    {
        ComponentDesc d{ "CameraBounds" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<CameraBounds>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<CameraBounds>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<CameraBounds>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = CameraBounds;
            std::vector<FieldDesc> f;
            f.push_back(vecRef<C>(r, e, QObject::tr("Min"), [](C& c) -> sf::Vector2f& { return c.min; }, 10));
            f.push_back(vecRef<C>(r, e, QObject::tr("Max"), [](C& c) -> sf::Vector2f& { return c.max; }, 10));
            f.push_back(boolRef<C>(r, e, QObject::tr("Limiter le zoom"), [](C& c) -> bool& { return c.limitZoom; }));
            return f;
        };
        list.push_back(d);
    }
    {
        ComponentDesc d{ "CameraControl" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<CameraControl>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<CameraControl>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<CameraControl>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = CameraControl;
            std::vector<FieldDesc> f;
            f.push_back(boolRef<C>(r, e, QObject::tr("Déplacement"), [](C& c) -> bool& { return c.panEnabled; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Zoom"), [](C& c) -> bool& { return c.zoomEnabled; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Vitesse"), [](C& c) -> float& { return c.panSpeed; }, 0, 1e6, 50));
            f.push_back(floatRef<C>(r, e, QObject::tr("Vitesse du zoom"), [](C& c) -> float& { return c.zoomSpeed; }, 0, 100, 0.1));
            f.push_back(floatRef<C>(r, e, QObject::tr("Cran de molette"), [](C& c) -> float& { return c.wheelStep; }, 0, 10, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Lissage du zoom"), [](C& c) -> float& { return c.zoomSharpness; }, 0, 1000, 1));
            f.push_back(stringRef<C>(r, e, QObject::tr("Action X"), [](C& c) -> std::string& { return c.actionX; }));
            f.push_back(stringRef<C>(r, e, QObject::tr("Action Y"), [](C& c) -> std::string& { return c.actionY; }));
            f.push_back(stringRef<C>(r, e, QObject::tr("Action zoom"), [](C& c) -> std::string& { return c.actionZoom; }));
            f.push_back(stringRef<C>(r, e, QObject::tr("Action molette"), [](C& c) -> std::string& { return c.actionZoomWheel; }));
            return f;
        };
        list.push_back(d);
    }
    {
        ComponentDesc d{ "CameraShake" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<CameraShake>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<CameraShake>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<CameraShake>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = CameraShake;
            std::vector<FieldDesc> f;
            f.push_back(floatRef<C>(r, e, QObject::tr("Trauma"), [](C& c) -> float& { return c.trauma; }, 0, 1, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Atténuation (/s)"), [](C& c) -> float& { return c.decay; }, 0, 100, 0.1));
            f.push_back(vecRef<C>(r, e, QObject::tr("Amplitude"), [](C& c) -> sf::Vector2f& { return c.maxOffset; }, 1));
            f.push_back(floatRef<C>(r, e, QObject::tr("Rotation max (°)"), [](C& c) -> float& { return c.maxRotation; }, 0, 180, 0.5));
            f.push_back(floatRef<C>(r, e, QObject::tr("Fréquence (Hz)"), [](C& c) -> float& { return c.frequency; }, 0, 200, 1));
            f.push_back(floatRef<C>(r, e, QObject::tr("Exposant"), [](C& c) -> float& { return c.exponent; }, 0.1, 10, 0.1));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- DayNightCycle
    {
        ComponentDesc d{ "DayNightCycle" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<DayNightCycle>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<DayNightCycle>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<DayNightCycle>(e); };
        d.fields = [](Registry& r, Entity e) {
            using C = DayNightCycle;
            std::vector<FieldDesc> f;
            f.push_back(floatRef<C>(r, e, QObject::tr("Heure"), [](C& c) -> float& { return c.hour; }, 0, 24, 0.5));
            f.push_back(floatRef<C>(r, e, QObject::tr("Min. réelles / heure"), [](C& c) -> float& { return c.minutesPerGameHour; }, 0.01, 1e4, 1));
            f.push_back(boolRef<C>(r, e, QObject::tr("En pause"), [](C& c) -> bool& { return c.paused; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Aube"), [](C& c) -> float& { return c.dawnHour; }, 0, 24, 0.5));
            f.push_back(colorRef<C>(r, e, QObject::tr("Couleur aube"), [](C& c) -> sf::Color& { return c.dawnColor; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Jour"), [](C& c) -> float& { return c.dayHour; }, 0, 24, 0.5));
            f.push_back(colorRef<C>(r, e, QObject::tr("Couleur jour"), [](C& c) -> sf::Color& { return c.dayColor; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Soir"), [](C& c) -> float& { return c.duskHour; }, 0, 24, 0.5));
            f.push_back(colorRef<C>(r, e, QObject::tr("Couleur soir"), [](C& c) -> sf::Color& { return c.duskColor; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Nuit"), [](C& c) -> float& { return c.nightHour; }, 0, 24, 0.5));
            f.push_back(colorRef<C>(r, e, QObject::tr("Couleur nuit"), [](C& c) -> sf::Color& { return c.nightColor; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Transition (h)"), [](C& c) -> float& { return c.transitionHours; }, 0, 12, 0.25));
            f.push_back(floatRef<C>(r, e, QObject::tr("Vignettage"), [](C& c) -> float& { return c.vignette; }, 0, 1, 0.05));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Tilemap
    {
        // Carte facultative : retirer le composant = plus de tilemap (le fichier .map reste).
        // Pour en créer une : Hierarchy > + > Tilemap.
        ComponentDesc d{ "Tilemap" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Tilemap>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Tilemap>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            Tilemap& tm = r.getComponent<Tilemap>(e);
            f.push_back(label(QObject::tr("Fichier"), QString::fromStdString(tm.file)));
            FieldDesc visible{ QObject::tr("Activée"), FieldKind::Bool };
            visible.get = [&r, e] { return QVariant(r.getComponent<Tilemap>(e).visible); };
            visible.set = [&r, e](const QVariant& v) { r.getComponent<Tilemap>(e).visible = v.toBool(); };
            f.push_back(visible);
            if (!tm.data) { f.push_back(label(QObject::tr("Carte"), QObject::tr("(fichier introuvable)"))); return f; }

            auto data = [&r, e]() -> TileMapData& { return *r.getComponent<Tilemap>(e).data; };
            FieldDesc orient{ QObject::tr("Orientation"), FieldKind::Choice };
            orient.choices = { QObject::tr("Orthogonale"), QObject::tr("Isométrique") };
            orient.get = [data] { return QVariant(int(data().orientation)); };
            orient.set = [data](const QVariant& v) {
                TileMapData& m = data();
                const auto o = TileMapOrientation(v.toInt());
                if (o == m.orientation) return;
                m.orientation = o;
                // tailles de case habituelles : 32 x 32 en orthogonal, losange 2:1 en isométrique
                if (o == TileMapOrientation::Isometric && m.tileSize.x == m.tileSize.y) m.tileSize.y = m.tileSize.x * 0.5f;
                if (o == TileMapOrientation::Orthogonal && m.tileSize.x == 2.f * m.tileSize.y) m.tileSize.y = m.tileSize.x;
                ++m.version; m.modified = true;
            };
            orient.rebuildOnChange = true;
            f.push_back(orient);

            FieldDesc size{ QObject::tr("Taille (cases)"), FieldKind::Vec2 };
            size.get = [data] { return QVariant(QPointF(data().width(), data().height())); };
            size.set = [data](const QVariant& v) {
                const QPointF p = v.toPointF();
                data().resize(std::clamp(int(std::lround(p.x())), 1, 4096), std::clamp(int(std::lround(p.y())), 1, 4096));
            };
            size.decimals = 0; size.min = 1; size.max = 4096;
            f.push_back(size);

            FieldDesc cell{ QObject::tr("Taille de case"), FieldKind::Vec2 };
            cell.get = [data] { return v2(data().tileSize); };
            cell.set = [data](const QVariant& v) {
                const sf::Vector2f s = toV2(v);
                data().tileSize = { std::max(1.f, s.x), std::max(1.f, s.y) };
                ++data().version; data().modified = true;
            };
            cell.min = 1;
            f.push_back(cell);
            f.push_back(label(QObject::tr("Tilesets"), QObject::tr("%1  (panneau Tile Palette)").arg(tm.data->tilesets.size())));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Composants de jeu (projet)
    // Déclarés avec REGISTER_COMPONENT dans projects/rpg/components/ : champs lus par réflexion.
    // Les valeurs sont relues à chaque accès (le composant peut changer de place en mémoire).
    for (const GameComponentInfo& info : GameComponentRegistry::get().all()) {
        ComponentDesc d{ QString::fromStdString(info.name) };
        d.has = info.has;
        d.add = info.add;
        d.remove = info.remove;
        d.fields = [info](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            const ReflectedComponent rc = info.reflect(r, e);
            for (std::size_t i = 0; i < rc.fields.size(); ++i) {
                FieldDesc fd{ QString::fromStdString(rc.fields[i].name) };
                auto prop = [info, &r, e, i]() { return info.reflect(r, e).fields[i]; };
                switch (rc.fields[i].type) {
                case PropertyInfo::Type::Float:
                    fd.kind = FieldKind::Float;
                    fd.get = [prop] { return QVariant(double(prop().as<float>())); };
                    fd.set = [prop](const QVariant& v) { prop().as<float>() = float(v.toDouble()); };
                    break;
                case PropertyInfo::Type::Int:
                    fd.kind = FieldKind::Int;
                    fd.get = [prop] { return QVariant(prop().as<int>()); };
                    fd.set = [prop](const QVariant& v) { prop().as<int>() = v.toInt(); };
                    break;
                case PropertyInfo::Type::Bool:
                    fd.kind = FieldKind::Bool;
                    fd.get = [prop] { return QVariant(prop().as<bool>()); };
                    fd.set = [prop](const QVariant& v) { prop().as<bool>() = v.toBool(); };
                    break;
                case PropertyInfo::Type::Vec2f:
                    fd.kind = FieldKind::Vec2;
                    fd.get = [prop] { return v2(prop().as<sf::Vector2f>()); };
                    fd.set = [prop](const QVariant& v) { prop().as<sf::Vector2f>() = toV2(v); };
                    break;
                case PropertyInfo::Type::String:
                    fd.kind = FieldKind::String;
                    fd.get = [prop] { return QVariant(QString::fromStdString(prop().as<std::string>())); };
                    fd.set = [prop](const QVariant& v) { prop().as<std::string>() = v.toString().toStdString(); };
                    break;
                }
                f.push_back(fd);
            }
            if (f.empty()) f.push_back(label(QObject::tr("(aucun champ)"), QObject::tr("ajoutez FIELD(...) à REGISTER_COMPONENT")));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Steering
    {
        ComponentDesc d{ "TableauDeplacement" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<TableauDeplacement>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<TableauDeplacement>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<TableauDeplacement>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(vecRef<TableauDeplacement>(r, e, QObject::tr("Taille"), [](TableauDeplacement& s) -> sf::Vector2f& { return s.m_Taille; } , 0 ));
            f.push_back(vecRef<TableauDeplacement>(r, e, QObject::tr("TailleTile"), [](TableauDeplacement& s) -> sf::Vector2f& { return s.m_TailleTile; } , 0 ));
            return f;
        };
        list.push_back(d);
    }
    {
        ComponentDesc d{ "SteeringAStar" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<SteeringAStarComponent>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<SteeringAStarComponent>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<SteeringAStarComponent>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(boolRef<SteeringAStarComponent>(r, e, QObject::tr("is actif"), [](SteeringAStarComponent& s) -> bool& { return s.isActif; }));
            f.push_back(vecRef<SteeringAStarComponent>(r, e, QObject::tr("position cible"), [](SteeringAStarComponent& s) -> sf::Vector2f& { return s.m_destination; }, 0));
            return f;
        };
        list.push_back(d);
    }


    {
    ComponentDesc d{ "wanderZone" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<WanderZoneComponent>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<WanderZoneComponent>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<WanderZoneComponent>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(boolRef<WanderZoneComponent>(r, e, QObject::tr("x"), [](WanderZoneComponent& s) -> bool& { return s.x; } , 0 ));
            return f;
        };
        list.push_back(d);
    }

    {
        ComponentDesc d{ "Steering" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<SteeringComponent>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<SteeringComponent>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<SteeringComponent>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(vecRef<SteeringComponent>(r, e, QObject::tr("direction"), [](SteeringComponent& s) -> sf::Vector2f& { return s.direction; } , 0 ));
            f.push_back(floatRef<SteeringComponent>(r, e, QObject::tr("rapidite"), [](SteeringComponent& s) -> float& { return s.rapidite; }, 0));
            return f;
        };
        list.push_back(d);
    }

    {
        ComponentDesc d{ "SteeringSeek" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<SteeringSeekComponent>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<SteeringSeekComponent>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<SteeringSeekComponent>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(boolRef<SteeringSeekComponent>(r, e, QObject::tr("is actif"), [](SteeringSeekComponent& s) -> bool& { return s.isActif; } ,0));
            f.push_back(vecRef<SteeringSeekComponent>(r, e, QObject::tr("position cible"), [](SteeringSeekComponent& s) -> sf::Vector2f& { return s.positionCible; }, 0));
            return f;
        };
        list.push_back(d);
    }

    {
        ComponentDesc d{ "SteeringFlee" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<SteeringFleeComponent>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<SteeringFleeComponent>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<SteeringFleeComponent>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(boolRef<SteeringFleeComponent>(r, e, QObject::tr("is actif"), [](SteeringFleeComponent& s) -> bool& { return s.isActif; } ,0));
            return f;
        };
        list.push_back(d);
    }

    {
        ComponentDesc d{ "SteeringWander" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<SteeringWanderComponent>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<SteeringWanderComponent>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<SteeringWanderComponent>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(boolRef<SteeringWanderComponent>(r, e, QObject::tr("is actif"), [](SteeringWanderComponent& s) -> bool& { return s.isActif; } ,0));
            f.push_back(boolRef<SteeringWanderComponent>(r, e, QObject::tr("lokable"), [](SteeringWanderComponent& s) -> bool& { return s.lockable; } ,0));
            f.push_back(stringRef<SteeringWanderComponent>(r, e, QObject::tr("name Zone"), [](SteeringWanderComponent& s) -> std::string& { return s.nameZone; }));
            return f;
        };
        list.push_back(d);
    }

    // Script : pas de descripteur ici. Chaque comportement a sa propre section dans l'Inspector
    // (voir behaviorFields() plus bas et InspectorPanel::rebuild).

    // ---------------------------------------------------------------- DontDestroy
    {
        ComponentDesc d{ "DontDestroy" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<DontDestroy>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<DontDestroy>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<DontDestroy>(e); };
        d.fields = [](Registry& r, Entity e) {
            return std::vector<FieldDesc>{ stringRef<DontDestroy>(r, e, QObject::tr("Clé"),
                [](DontDestroy& c) -> std::string& { return c.key; }) };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- SpawnPoint
    {
        ComponentDesc d{ "SpawnPoint" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<SpawnPoint>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<SpawnPoint>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<SpawnPoint>(e); };
        d.fields = [](Registry& r, Entity e) {
            return std::vector<FieldDesc>{ stringRef<SpawnPoint>(r, e, QObject::tr("Nom"),
                [](SpawnPoint& c) -> std::string& { return c.name; }) };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- MapTransition
    {
        ComponentDesc d{ "MapTransition" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<MapTransition>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<MapTransition>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<MapTransition>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<MapTransition>(r, e, QObject::tr("Scène"),
                [](MapTransition& c) -> std::string& { return c.scene; }));
            f.push_back(stringRef<MapTransition>(r, e, QObject::tr("Spawn"),
                [](MapTransition& c) -> std::string& { return c.spawn; }));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- SpriteAnimator
    {
        using C = SpriteAnimator;
        ComponentDesc d{ "SpriteAnimator" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<C>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<C>(r, e, QObject::tr("Dossier"), [](C& c) -> std::string& { return c.folder; }));
            f.push_back(stringRef<C>(r, e, QObject::tr("Clip"), [](C& c) -> std::string& { return c.clip; }));
            f.push_back(vecRef<C>(r, e, QObject::tr("Case"), [](C& c) -> sf::Vector2f& { return c.frameSize; }));
            f.push_back(intRef<C>(r, e, QObject::tr("Images"), [](C& c) -> int& { return c.frames; }));
            f.push_back(intRef<C>(r, e, QObject::tr("Directions"), [](C& c) -> int& { return c.directions; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Angle ligne 0"), [](C& c) -> float& { return c.startAngle; }, -360, 360, 45));
            f.push_back(floatRef<C>(r, e, QObject::tr("Images / s"), [](C& c) -> float& { return c.fps; }, 0, 240, 1));
            f.push_back(boolRef<C>(r, e, QObject::tr("Boucle"), [](C& c) -> bool& { return c.loop; }));
            f.push_back(vecRef<C>(r, e, QObject::tr("Regard"), [](C& c) -> sf::Vector2f& { return c.facing; }, 0.1));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Interactor
    {
        ComponentDesc d{ "Interactor" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Interactor>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<Interactor>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Interactor>(e); };
        d.fields = [](Registry& r, Entity e) {
            return std::vector<FieldDesc>{ stringRef<Interactor>(r, e, QObject::tr("Action"),
                [](Interactor& c) -> std::string& { return c.action; }) };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Interactable
    {
        ComponentDesc d{ "Interactable" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<Interactable>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<Interactable>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<Interactable>(e); };
        d.fields = [](Registry& r, Entity e) {
            return std::vector<FieldDesc>{ boolRef<Interactable>(r, e, QObject::tr("Actif"),
                [](Interactable& c) -> bool& { return c.enabled; }) };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Pickup
    {
        using C = Pickup;
        ComponentDesc d{ "Pickup" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<C>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<C>(r, e, QObject::tr("Objet"), [](C& c) -> std::string& { return c.item; }));
            f.push_back(intRef<C>(r, e, QObject::tr("Nombre"), [](C& c) -> int& { return c.count; }));
            f.back().min = 1;
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Chest
    {
        using C = Chest;
        ComponentDesc d{ "Chest" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        // le contenu est l'Inventory, l'action passe par Interactable
        d.add = [](Registry& r, Entity e) {
            r.addComponent<C>(e);
            if (!r.hasComponent<Inventory>(e)) r.addComponent<Inventory>(e);
            if (!r.hasComponent<Interactable>(e)) r.addComponent<Interactable>(e);
        };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<C>(r, e, QObject::tr("Clé"), [](C& c) -> std::string& { return c.key; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Ouvert"), [](C& c) -> bool& { return c.opened; }));
            f.push_back(stringRef<C>(r, e, QObject::tr("Texture ouverte"), [](C& c) -> std::string& { return c.openTexture; }));
            f.push_back(vecRef<C>(r, e, QObject::tr("Décalage ouvert"), [](C& c) -> sf::Vector2f& { return c.openOffset; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Animation (s)"), [](C& c) -> float& { return c.openTime; }, 0, 5, 0.05));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- QuestGiver
    {
        using C = QuestGiver;
        ComponentDesc d{ "QuestGiver" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) {
            r.addComponent<C>(e);
            if (!r.hasComponent<Interactable>(e)) r.addComponent<Interactable>(e);
        };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            return std::vector<FieldDesc>{ stringRef<C>(r, e, QObject::tr("Quête"), [](C& c) -> std::string& { return c.quest; }) };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- QuestObjective
    {
        using C = QuestObjective;
        ComponentDesc d{ "QuestObjective" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) {
            r.addComponent<C>(e);
            if (!r.hasComponent<Interactable>(e)) r.addComponent<Interactable>(e);
        };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<C>(r, e, QObject::tr("Quête"), [](C& c) -> std::string& { return c.quest; }));
            f.push_back(stringRef<C>(r, e, QObject::tr("Récompense"), [](C& c) -> std::string& { return c.reward; }));
            f.push_back(intRef<C>(r, e, QObject::tr("Nombre"), [](C& c) -> int& { return c.rewardCount; }));
            f.back().min = 0;
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- Inventory
    {
        using C = Inventory;
        ComponentDesc d{ "Inventory" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<C>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(intRef<C>(r, e, QObject::tr("Cases"), [](C& c) -> int& { return c.capacity; }));
            f.back().min = 0;
            f.push_back(intRef<C>(r, e, QObject::tr("Pile max"), [](C& c) -> int& { return c.maxStack; }));
            f.back().min = 0;
            // une ligne par case, nom vide ou quantité 0 : la case est retirée
            const std::size_t n = r.getComponent<C>(e).stacks.size();
            for (std::size_t i = 0; i < n; ++i) {
                FieldDesc item{ QString::number(i + 1), FieldKind::String };
                item.get = [&r, e, i] { auto& s = r.getComponent<C>(e).stacks; return QVariant(i < s.size() ? QString::fromStdString(s[i].item) : QString()); };
                item.set = [&r, e, i](const QVariant& v) {
                    auto& s = r.getComponent<C>(e).stacks;
                    if (i >= s.size()) return;
                    s[i].item = v.toString().trimmed().toStdString();
                    if (s[i].item.empty()) s.erase(s.begin() + std::ptrdiff_t(i));
                };
                item.rebuildOnChange = true;
                f.push_back(item);
                FieldDesc count{ QStringLiteral("×"), FieldKind::Int };
                count.min = 0;
                count.get = [&r, e, i] { auto& s = r.getComponent<C>(e).stacks; return QVariant(i < s.size() ? s[i].count : 0); };
                count.set = [&r, e, i](const QVariant& v) {
                    auto& s = r.getComponent<C>(e).stacks;
                    if (i >= s.size()) return;
                    s[i].count = v.toInt();
                    if (s[i].count <= 0) s.erase(s.begin() + std::ptrdiff_t(i));
                };
                count.rebuildOnChange = true;
                f.push_back(count);
            }
            // case vide en bas pour ajouter un objet
            FieldDesc add{ QStringLiteral("+"), FieldKind::String };
            add.get = [] { return QVariant(QString()); };
            add.set = [&r, e](const QVariant& v) {
                const std::string item = v.toString().trimmed().toStdString();
                if (!item.empty()) r.getComponent<C>(e).add(item, 1);
            };
            add.rebuildOnChange = true;
            f.push_back(add);
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- AudioSource
    {
        using C = AudioSource;
        ComponentDesc d{ "AudioSource" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<C>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<C>(r, e, QObject::tr("Son"), [](C& c) -> std::string& { return c.sound; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Au démarrage"), [](C& c) -> bool& { return c.playOnStart; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Spatial"), [](C& c) -> bool& { return c.spatial; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Volume"), [](C& c) -> float& { return c.volume; }, 0, 4, 0.05));
            return f;
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- AudioListener
    {
        using C = AudioListener;
        ComponentDesc d{ "AudioListener" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<C>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            return std::vector<FieldDesc>{ floatRef<C>(r, e, QObject::tr("Hauteur"), [](C& c) -> float& { return c.height; }, 0, 10000, 1) };
        };
        list.push_back(d);
    }

    // ---------------------------------------------------------------- AudioZone
    {
        using C = AudioZone;
        ComponentDesc d{ "AudioZone" };
        d.has = [](Registry& r, Entity e) { return r.hasComponent<C>(e); };
        d.add = [](Registry& r, Entity e) { r.addComponent<C>(e); };
        d.remove = [](Registry& r, Entity e) { r.removeComponent<C>(e); };
        d.fields = [](Registry& r, Entity e) {
            std::vector<FieldDesc> f;
            f.push_back(stringRef<C>(r, e, QObject::tr("Bus"), [](C& c) -> std::string& { return c.bus; }));
            f.push_back(boolRef<C>(r, e, QObject::tr("Toute la scène"), [](C& c) -> bool& { return c.global; }));
            f.push_back(vecRef<C>(r, e, QObject::tr("Demi-taille"), [](C& c) -> sf::Vector2f& { return c.halfSize; }));
            f.push_back(floatRef<C>(r, e, QObject::tr("Réverb"), [](C& c) -> float& { return c.reverb; }, 0, 1, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Taille pièce"), [](C& c) -> float& { return c.roomSize; }, 0, 1, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Amorti"), [](C& c) -> float& { return c.damping; }, 0, 1, 0.05));
            f.push_back(floatRef<C>(r, e, QObject::tr("Passe-bas"), [](C& c) -> float& { return c.lowPass; }, 0, 20000, 100));
            f.push_back(floatRef<C>(r, e, QObject::tr("Fondu"), [](C& c) -> float& { return c.fade; }, 0, 10, 0.1));
            return f;
        };
        list.push_back(d);
    }

    // rangement du panneau composants : ce qui n'est pas listé vient du projet (REGISTER_COMPONENT)
    static const QHash<QString, std::pair<QString, QString>> meta = {
        { "Transform2D", { "base", "move" } },       { "DontDestroy", { "base", "lock" } },
        { "Geometry", { "render", "shape" } },       { "SpriteAnimator", { "render", "film" } },
        { "DayNightCycle", { "render", "sun" } },
        { "RigidBody2D", { "physics", "weight" } },  { "Collider2D", { "physics", "hexagon" } },
        { "Camera2d", { "camera", "camera" } },      { "CameraFollow", { "camera", "target" } },
        { "CameraBounds", { "camera", "frame" } },   { "CameraControl", { "camera", "gamepad" } },
        { "CameraShake", { "camera", "shake" } },
        { "Tilemap", { "map", "grid" } },            { "SpawnPoint", { "map", "pin" } },
        { "MapTransition", { "map", "door" } },
        { "UIText", { "ui", "text" } },              { "UIButton", { "ui", "button" } },
        { "Dialog", { "ui", "bubble" } },
        { "Interactor", { "gameplay", "pointer" } }, { "Interactable", { "gameplay", "spark" } },
        { "Pickup", { "gameplay", "gem" } },         { "Chest", { "gameplay", "chest" } },
        { "QuestGiver", { "gameplay", "flag" } },    { "QuestObjective", { "gameplay", "check" } },
        { "Inventory", { "gameplay", "bag" } },
        { "AudioSource", { "audio", "speaker" } },   { "AudioListener", { "audio", "ear" } },
        { "AudioZone", { "audio", "echo" } },
    };
    for (ComponentDesc& d : list) {
        const auto it = meta.find(d.name);
        d.category = it != meta.end() ? it.value().first : kGameCategory;
        d.icon = it != meta.end() ? it.value().second : QStringLiteral("cube");
    }
    return list;
}
} // namespace

const std::vector<ComponentCategory>& componentCategories() {
    static const std::vector<ComponentCategory> list = {
        { "base", QObject::tr("base"), "move" },
        { "render", QObject::tr("rendu"), "image" },
        { "physics", QObject::tr("physique"), "atom" },
        { "camera", QObject::tr("caméra"), "camera" },
        { "map", QObject::tr("carte"), "grid" },
        { "ui", QObject::tr("interface"), "text" },
        { "gameplay", QObject::tr("gameplay"), "sword" },
        { "audio", QObject::tr("audio"), "speaker" },
        { kBehaviorCategory, QObject::tr("comportements"), "code" },
        { kGameCategory, QObject::tr("jeu"), "cube" },
    };
    return list;
}

/**
 * Returns the global list of component descriptors.
 *
 * The list is built once and cached statically so the editor can query it
 * repeatedly without re-creating metadata every time.
 *
 * @return A constant reference to the cached component descriptor list.
 */
namespace {
std::vector<ComponentDesc> g_descriptors;
int g_descriptorsRevision = -1;
}

const std::vector<ComponentDesc>& componentDescriptors() {
    const int revision = GameComponentRegistry::get().revision();
    if (revision != g_descriptorsRevision) {
        g_descriptors = build();
        g_descriptorsRevision = revision;
    }
    return g_descriptors;
}

void clearComponentDescriptors() {
    g_descriptors.clear();
    g_descriptorsRevision = -1;
}

/**
 * Fields of one behavior: its PROPERTY values (float, int, bool, vec2, string).
 * Used by the Inspector, which shows one section per behavior of the Script component.
 */
std::vector<FieldDesc> behaviorFields(IBehavior* b) {
    std::vector<FieldDesc> f;
    if (!b) return f;
    // Properties exposed by the behavior instance
    for (size_t i = 0; i < b->m_properties.size(); ++i) {
        const PropertyInfo& p = b->m_properties[i];
        FieldDesc fd{ QString::fromStdString(p.name) };
        void* ptr = p.ptr;
        switch (p.type) {
        case PropertyInfo::Type::Float:
            fd.kind = FieldKind::Float;
            fd.get = [ptr] { return QVariant(double(*static_cast<float*>(ptr))); };
            fd.set = [ptr](const QVariant& v) { *static_cast<float*>(ptr) = float(v.toDouble()); };
            break;
        case PropertyInfo::Type::Int:
            fd.kind = FieldKind::Int;
            fd.get = [ptr] { return QVariant(*static_cast<int*>(ptr)); };
            fd.set = [ptr](const QVariant& v) { *static_cast<int*>(ptr) = v.toInt(); };
            break;
        case PropertyInfo::Type::Bool:
            fd.kind = FieldKind::Bool;
            fd.get = [ptr] { return QVariant(*static_cast<bool*>(ptr)); };
            fd.set = [ptr](const QVariant& v) { *static_cast<bool*>(ptr) = v.toBool(); };
            break;
        case PropertyInfo::Type::Vec2f:
            fd.kind = FieldKind::Vec2;
            fd.get = [ptr] { return v2(*static_cast<sf::Vector2f*>(ptr)); };
            fd.set = [ptr](const QVariant& v) { *static_cast<sf::Vector2f*>(ptr) = toV2(v); };
            break;
        case PropertyInfo::Type::String:
            fd.kind = FieldKind::String;
            fd.get = [ptr] { return QVariant(QString::fromStdString(*static_cast<std::string*>(ptr))); };
            fd.set = [ptr](const QVariant& v) { *static_cast<std::string*>(ptr) = v.toString().toStdString(); };
            break;
        }
        f.push_back(fd);
    }
    return f;
}
