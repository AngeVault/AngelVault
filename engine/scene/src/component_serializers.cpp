#include "scene/component_serializer.h"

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
#include "components/sprite_animator.h"
#include "components/name.h"
#include "components/spawn_point.h"
#include "components/rigid_body2d.h"
#include "components/script_component.h"
#include "components/transform2d.h"
#include "components/wanderZone_component.h"
#include "components/steering_component.h"
#include "components/steeringSeek_component.h"
#include "components/steeringFlee_component.h"
#include "components/steeringWander_component.h"
#include "components/tableau_deplacement.h"
#include "components/steeringAStar_component.h"
#include "components/UIText.h"
#include "components/UIButton.h"
#include "tilemap/tilemap.h"
#include "ecs/behavior_factory.h"
#include "ecs/game_components.h"

#include <cstdio>
#include <cstdlib>

#include "components/Dialog.h"
#include "components/audio_listener.h"
#include "components/audio_source.h"
#include "components/audio_zone.h"


using namespace SceneJson;

// ---- Aides JSON --------------------------------------------------------------------------------

Json SceneJson::color(sf::Color c) {
    char buf[10];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", c.r, c.g, c.b, c.a);
    return buf;
}

sf::Color SceneJson::color(const Json& j, sf::Color fallback) {
    if (!j.is_string()) return fallback;
    const std::string s = j.get<std::string>();
    if (s.size() != 7 && s.size() != 9) return fallback;
    if (s[0] != '#') return fallback;
    const unsigned long v = std::strtoul(s.c_str() + 1, nullptr, 16);
    if (s.size() == 7) return sf::Color(uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v), 255);
    return sf::Color(uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v));
}

Json SceneJson::property(const PropertyInfo& p) {
    switch (p.type) {
    case PropertyInfo::Type::Float:  return p.as<float>();
    case PropertyInfo::Type::Int:    return p.as<int>();
    case PropertyInfo::Type::Bool:   return p.as<bool>();
    case PropertyInfo::Type::Vec2f:  return vec2(p.as<sf::Vector2f>());
    case PropertyInfo::Type::String: return p.as<std::string>();
    }
    return nullptr;
}

void SceneJson::readProperty(const Json& j, PropertyInfo& p) {
    switch (p.type) {
    case PropertyInfo::Type::Float:  if (j.is_number()) p.as<float>() = j.get<float>(); break;
    case PropertyInfo::Type::Int:    if (j.is_number()) p.as<int>() = j.get<int>(); break;
    case PropertyInfo::Type::Bool:   if (j.is_boolean()) p.as<bool>() = j.get<bool>(); break;
    case PropertyInfo::Type::Vec2f:  if (j.is_array()) p.as<sf::Vector2f>() = vec2(j, p.as<sf::Vector2f>()); break;
    case PropertyInfo::Type::String: if (j.is_string()) p.as<std::string>() = j.get<std::string>(); break;
    }
}

// ---- Registre ------------------------------------------------------------------------------------

void SerializerRegistry::addSerializer(ComponentSerializer serializer) {
    for (ComponentSerializer& s : m_serializers)
        if (s.name == serializer.name) { s = std::move(serializer); return; }
    m_serializers.push_back(std::move(serializer));
}

const ComponentSerializer* SerializerRegistry::find(const std::string& name) const {
    for (const ComponentSerializer& s : m_serializers)
        if (s.name == name) return &s;
    return nullptr;
}

namespace {

// Formes de Geometry : même ordre que Geometry::GeoData
const char* const kGeometryShapes[] = { "Box", "Circle", "Polygon", "Sprite" };

Json styleToJson(const Geometry::ShapeStyle& s) {
    Json j = { { "fill", color(s.fillColor) }, { "outline", color(s.outlineColor) },
               { "outlineThickness", s.outlineThickness } };
    if (!s.textureId.empty()) j["texture"] = s.textureId;
    return j;
}

Geometry::ShapeStyle styleFromJson(const Json& j) {
    Geometry::ShapeStyle s;
    s.fillColor = color(j.value("fill", Json()), s.fillColor);
    s.outlineColor = color(j.value("outline", Json()), s.outlineColor);
    s.outlineThickness = value(j, "outlineThickness", s.outlineThickness);
    s.textureId = value<std::string>(j, "texture", ""); 
    return s;
}

Json pointsToJson(const std::vector<sf::Vector2f>& points) {
    Json a = Json::array();
    for (sf::Vector2f p : points) a.push_back(vec2(p));
    return a;
}

std::vector<sf::Vector2f> pointsFromJson(const Json& j) {
    std::vector<sf::Vector2f> points;
    if (j.is_array()) for (const Json& p : j) points.push_back(vec2(p));
    return points;
}

// Entity sauvegardée par son PersistentId (null = aucune)
Entity entityRef(const Json& j, const char* key, const LoadContext& ctx, const char* component) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_unsigned()) return NULL_ENTITY;
    const uint64_t id = it->get<uint64_t>();
    const Entity e = ctx.entityOf ? ctx.entityOf(id) : NULL_ENTITY;
    if (e == NULL_ENTITY && ctx.warn)
        ctx.warn(std::string(component) + " : l'entité suivie (" + std::to_string(id) + ") n'existe plus, la caméra devient libre");
    return e;
}

// Ancien Camera2d (tout dans un composant) -> CameraFollow / CameraBounds / CameraControl
void migrateOldCamera(Registry& r, Entity e, const Json& j, const LoadContext& ctx) {
    if (j.contains("targetLock")) {
        const Entity target = entityRef(j, "targetLock", ctx, "Camera2d");
        if (target != NULL_ENTITY && !r.hasComponent<CameraFollow>(e)) r.addComponent<CameraFollow>(e).setTarget(target);
    }
    if (j.contains("worldMin") || j.contains("worldMax")) {
        CameraBounds b;
        b.set(vec2(j.value("worldMin", Json()), b.min), vec2(j.value("worldMax", Json()), b.max));
        if (b.valid() && !r.hasComponent<CameraBounds>(e)) r.addComponent<CameraBounds>(e, b);
    }
    if (j.contains("panSpeedKeyboard") && !r.hasComponent<CameraControl>(e)) {
        CameraControl& c = r.addComponent<CameraControl>(e);
        c.zoomEnabled = !value(j, "zoomLocked", false);
        c.targetZoom = value(j, "targetZoom", 0.f);
    }
}

void registerBuiltins(SerializerRegistry& reg) {
    // ---- Name
    reg.add<NameComponent>("Name",
        [](NameComponent& c, const SaveContext&) { return Json{ { "name", c.name } }; },
        [](NameComponent& c, const Json& j, const LoadContext&) { c.name = value<std::string>(j, "name", c.name); });

    // ---- Transform2D (position / rotation / échelle privées : on passe par les accesseurs)
    reg.add<Transform2D>("Transform2D",
        [](Transform2D& t, const SaveContext&) {
            return Json{ { "position", vec2(t.getPosition()) }, { "rotation", t.getRotation().asDegrees() },
                         { "scale", vec2(t.getScale()) }, { "depth", t.depth } };
        },
        [](Transform2D& t, const Json& j, const LoadContext&) {
            t.setPosition(vec2(j.value("position", Json()), t.getPosition()));
            t.setRotation(sf::degrees(value(j, "rotation", t.getRotation().asDegrees())));
            t.setScale(vec2(j.value("scale", Json()), t.getScale()));
            t.depth = value(j, "depth", t.depth);
        });

    // ---- Geometry (std::variant : "shape" dit laquelle)
    reg.add<Geometry>("Geometry",
        [](Geometry& g, const SaveContext&) {
            Json j = { { "layer", g.layer },{ "isHud", g.isHUD }, { "shape", kGeometryShapes[g.data.index()] } };
            std::visit([&](auto& d) {
                using T = std::decay_t<decltype(d)>;
                if constexpr (std::is_same_v<T, Geometry::BoxData>) { j["halfSize"] = vec2(d.halfSize); j["style"] = styleToJson(d.style); }
                else if constexpr (std::is_same_v<T, Geometry::CircleData>) { j["radius"] = d.radius; j["style"] = styleToJson(d.style); }
                else if constexpr (std::is_same_v<T, Geometry::PolygonData>) { j["points"] = pointsToJson(d.points); j["style"] = styleToJson(d.style); }
                else { j["texture"] = d.textureId; j["rect"] = rect(d.rect); j["tint"] = color(d.tint); }
            }, g.data);
            return j;
        },
        [](Geometry& g, const Json& j, const LoadContext& ctx) {
            g.layer = value(j, "layer", g.layer);
            g.isHUD = value(j, "isHud", g.isHUD);
            const std::string shape = value<std::string>(j, "shape", "Box");
            const Json style = j.value("style", Json::object());
            if (shape == "Circle") g.data = Geometry::CircleData{ value(j, "radius", 16.f), styleFromJson(style) };
            else if (shape == "Polygon") g.data = Geometry::PolygonData{ pointsFromJson(j.value("points", Json())), styleFromJson(style) };
            else if (shape == "Sprite")
                g.data = Geometry::SpriteData{ value<std::string>(j, "texture", ""), rect(j.value("rect", Json())),
                                               color(j.value("tint", Json()), sf::Color::White) };
            else {
                if (shape != "Box" && ctx.warn) ctx.warn("Geometry : forme inconnue « " + shape + " », remplacée par Box");
                g.data = Geometry::BoxData{ vec2(j.value("halfSize", Json()), { 16.f, 16.f }), styleFromJson(style) };
            }
        });

    // ---- RigidBody2D : champs réfléchis (mass, linearDrag, friction, isStatic, useGravity, inertia, fixedRotation)
    reg.addReflected<RigidBody2D>("RigidBody2D");

    // ---- Collider2D
    reg.add<Collider2D>("Collider2D",
        [](Collider2D& c, const SaveContext&) {
            Json j = { { "offset", vec2(c.offset) }, { "isTrigger", c.isTrigger },
                       { "restitution", c.restitution }, { "friction", c.friction } };
            std::visit([&](auto& s) {
                using T = std::decay_t<decltype(s)>;
                if constexpr (std::is_same_v<T, Collider2D::Box>) { j["shape"] = "Box"; j["halfSize"] = vec2(s.halfSize); }
                else if constexpr (std::is_same_v<T, Collider2D::Circle>) { j["shape"] = "Circle"; j["radius"] = s.radius; }
                else if constexpr (std::is_same_v<T, Collider2D::Ellipse>) { j["shape"] = "Ellipse"; j["radii"] = vec2(s.radii); }
                else if constexpr (std::is_same_v<T, Collider2D::Capsule>) { j["shape"] = "Capsule"; j["radius"] = s.radius; j["height"] = s.height; }
                else { j["shape"] = "Polygon"; j["points"] = pointsToJson(s.points); }
            }, c.shape);
            return j;
        },
        [](Collider2D& c, const Json& j, const LoadContext&) {
            c.offset = vec2(j.value("offset", Json()), c.offset);
            c.isTrigger = value(j, "isTrigger", c.isTrigger);
            c.restitution = value(j, "restitution", c.restitution);
            c.friction = value(j, "friction", c.friction);
            const std::string shape = value<std::string>(j, "shape", "Box");
            if (shape == "Circle") c.shape = Collider2D::Circle{ value(j, "radius", 16.f) };
            else if (shape == "Ellipse") c.shape = Collider2D::Ellipse{ vec2(j.value("radii", Json()), { 16.f, 8.f }) };
            else if (shape == "Capsule") c.shape = Collider2D::Capsule{ value(j, "radius", 8.f), value(j, "height", 24.f) };
            else if (shape == "Polygon") c.shape = Collider2D::Polygon{ pointsFromJson(j.value("points", Json())) };
            else c.shape = Collider2D::Box{ vec2(j.value("halfSize", Json()), { 16.f, 16.f }) };
        });

    // ---- Caméra : Camera2d + composants optionnels
    {
        ComponentSerializer s;
        s.name = "Camera2d";
        s.has = [](Registry& r, Entity e) { return r.hasComponent<Camera2d>(e); };
        s.save = [](Registry& r, Entity e, const SaveContext&) {
            Json j = Json::object();
            for (const PropertyInfo& p : reflectComponent<Camera2d>(r.getComponent<Camera2d>(e)).fields) j[p.name] = property(p);
            return j;
        };
        s.load = [](Registry& r, Entity e, const Json& j, const LoadContext& ctx) {
            Camera2d& c = r.hasComponent<Camera2d>(e) ? r.getComponent<Camera2d>(e) : r.addComponent<Camera2d>(e);
            for (PropertyInfo& p : reflectComponent<Camera2d>(c).fields)
                if (j.contains(p.name)) readProperty(j[p.name], p);
            migrateOldCamera(r, e, j, ctx);
        };
        reg.addSerializer(std::move(s));
    }

    // CameraFollow : target est une Entity, passe par les PersistentId
    reg.add<CameraFollow>("CameraFollow",
        [](CameraFollow& c, const SaveContext& ctx) {
            Json j = Json::object();
            const uint64_t target = ctx.idOf ? ctx.idOf(c.target) : 0;
            j["target"] = target ? Json(target) : Json(nullptr);
            for (const PropertyInfo& p : reflectComponent<CameraFollow>(c).fields) j[p.name] = property(p);
            return j;
        },
        [](CameraFollow& c, const Json& j, const LoadContext& ctx) {
            for (PropertyInfo& p : reflectComponent<CameraFollow>(c).fields)
                if (j.contains(p.name)) readProperty(j[p.name], p);
            c.setTarget(entityRef(j, "target", ctx, "CameraFollow"));
        });

    reg.addReflected<CameraBounds>("CameraBounds");
    reg.addReflected<CameraControl>("CameraControl");
    reg.addReflected<CameraShake>("CameraShake");

    // ---- DayNightCycle
    reg.add<DayNightCycle>("DayNightCycle",
        [](DayNightCycle& c, const SaveContext&) {
            Json j = Json::object();
            for (const PropertyInfo& p : reflectComponent<DayNightCycle>(c).fields) j[p.name] = property(p);
            j["dawnColor"] = color(c.dawnColor);
            j["dayColor"] = color(c.dayColor);
            j["duskColor"] = color(c.duskColor);
            j["nightColor"] = color(c.nightColor);
            return j;
        },
        [](DayNightCycle& c, const Json& j, const LoadContext&) {
            for (PropertyInfo& p : reflectComponent<DayNightCycle>(c).fields)
                if (j.contains(p.name)) readProperty(j[p.name], p);
            c.dawnColor = color(j.value("dawnColor", Json()), c.dawnColor);
            c.dayColor = color(j.value("dayColor", Json()), c.dayColor);
            c.duskColor = color(j.value("duskColor", Json()), c.duskColor);
            c.nightColor = color(j.value("nightColor", Json()), c.nightColor);
        });

    // ---- changement de map
    reg.addReflected<DontDestroy>("DontDestroy");
    reg.addReflected<SpawnPoint>("SpawnPoint");
    reg.addReflected<MapTransition>("MapTransition");
    reg.addReflected<Interactor>("Interactor");
    reg.addReflected<Interactable>("Interactable");
    reg.addReflected<SpriteAnimator>("SpriteAnimator");
    reg.addReflected<Pickup>("Pickup");
    reg.addReflected<Chest>("Chest");
    reg.addReflected<QuestGiver>("QuestGiver");
    reg.addReflected<QuestObjective>("QuestObjective");
    reg.addReflected<AudioSource>("AudioSource");
    reg.addReflected<AudioListener>("AudioListener");
    reg.addReflected<AudioZone>("AudioZone");

    // "Inventory": { "capacity": 20, "maxStack": 99, "stacks": [ { "item": "potion", "count": 3 } ] }
    reg.add<Inventory>("Inventory",
        [](Inventory& inv, const SaveContext&) {
            Json stacks = Json::array();
            for (const ItemStack& s : inv.stacks) stacks.push_back({ { "item", s.item }, { "count", s.count } });
            return Json{ { "capacity", inv.capacity }, { "maxStack", inv.maxStack }, { "stacks", stacks } };
        },
        [](Inventory& inv, const Json& j, const LoadContext&) {
            inv.capacity = value(j, "capacity", inv.capacity);
            inv.maxStack = value(j, "maxStack", inv.maxStack);
            inv.stacks.clear();
            const auto it = j.find("stacks");
            if (it == j.end() || !it->is_array()) return;
            for (const Json& s : *it) {
                ItemStack st{ value<std::string>(s, "item", ""), value(s, "count", 1) };
                if (!st.item.empty() && st.count > 0) inv.stacks.push_back(st);
            }
        });

    // ---- Tilemap : seulement le fichier .map (les cases sont dedans) et « visible »
    reg.add<Tilemap>("Tilemap",
        [](Tilemap& t, const SaveContext&) { return Json{ { "file", t.file }, { "visible", t.visible } }; },
        [](Tilemap& t, const Json& j, const LoadContext&) {
            t.file = value<std::string>(j, "file", t.file);
            t.visible = value(j, "visible", t.visible);
            t.data.reset();   // rechargée par loadTilemaps()
        });

    reg.add<WanderZoneComponent>("wanderZone",
    [](WanderZoneComponent& s, const SaveContext&){
        return Json{ { "x", s.x }};
    },
    [](WanderZoneComponent& s, const Json& j, const LoadContext&){
        s.x = value(j, "x", s.x);
    });

    reg.add<TableauDeplacement>("TableauDeplacement",
        [](TableauDeplacement& s, const SaveContext&) {
            return Json{ { "Taille", vec2(s.m_Taille) }, { "TailleTile", vec2(s.m_TailleTile) } };
        },
        [](TableauDeplacement& s, const Json& j, const LoadContext&) {
            s.m_Taille = vec2(j.value("Taille", Json()), s.m_Taille);
            s.m_TailleTile = vec2(j.value("TailleTile", Json()),s.m_TailleTile);
        });

    reg.add<SteeringAStarComponent>("SteeringAStarComponent",[](SteeringAStarComponent& s, const SaveContext&) {
            return Json{ { "isActif", s.isActif } , {"m_destination", vec2(s.m_destination) } };
        },
        [](SteeringAStarComponent& s, const Json& j, const LoadContext&) {
            s.isActif  = value(j, "isActif", s.isActif);
            s.m_destination = vec2(j.value("m_destination", Json()),s.m_destination);
        });

    reg.add<SteeringComponent>("Steering",
        [](SteeringComponent& s, const SaveContext&) {
            return Json{ { "direction", vec2(s.direction) }, { "rapidite", s.rapidite } };
        },
        [](SteeringComponent& s, const Json& j, const LoadContext&) {
            s.direction = vec2(j.value("direction", Json()), s.direction);
            s.rapidite = value(j, "rapidite", s.rapidite);
        });

    reg.add<SteeringSeekComponent>("SteeringSeek",[](SteeringSeekComponent& s, const SaveContext&) {
            return Json{ { "isActif",  s.isActif }, { "positionCible", vec2(s.positionCible) } };
        },
        [](SteeringSeekComponent& s, const Json& j, const LoadContext&) {
            s.isActif  = value(j, "isActif", s.isActif);
            s.positionCible = vec2(j.value("positionCible", Json()), s.positionCible);
        });

    reg.add<SteeringFleeComponent>("SteeringFlee",[](SteeringFleeComponent& s, const SaveContext&) {
            return Json{ { "isActif",  s.isActif } };
        },
        [](SteeringFleeComponent& s, const Json& j, const LoadContext&) {
            s.isActif  = value(j, "isActif", s.isActif);
        });

    reg.add<SteeringWanderComponent>("SteeringWander",[](SteeringWanderComponent& s, const SaveContext&) {
            return Json{ { "isActif",  s.isActif }, { "lockable",  s.lockable }, { "nameZone",  s.nameZone } };
        },
        [](SteeringWanderComponent& s, const Json& j, const LoadContext&) {
            s.isActif  = value(j, "isActif", s.isActif);
            s.lockable  = value(j, "lockable", s.lockable);
            s.nameZone  = value(j, "nameZone", s.nameZone);
        });

    reg.add<UIText>("UIText",
        [](UIText& t, const SaveContext&) { return Json{ { "text", t.text },
{"HUD", t.isHUD},{"offset", vec2(t.offset)} };
        },[](UIText& t, const Json& j, const LoadContext&) {
            t.text = j.value("text", std::string());
            t.defaultText = j.value("text", std::string());
            t.isHUD = j.value("HUD", t.isHUD);
            t.offset = vec2(j.value("offset", Json()), t.offset);
        });

    reg.add<UIButton>("UIButton",
        [](UIButton& t, const SaveContext&) { return Json{ { "clickedColor", color(t.clickedColor)} };
        },[](UIButton& t, const Json& j, const LoadContext&) {
            t.clickedColor = color(j.value("clickedColor", color(sf::Color())));
    });
    //
    reg.add<Dialog>("Dialog",
        [](Dialog& d, const SaveContext&) { return Json{ {"json", d.filePath }, {"speed", d.textSpeed }};
        },[](Dialog& d, const Json& j, const LoadContext&) {
            d.filePath = j.value("json", "");
            d.textSpeed = j.value("speed", 0.04f);
    });

    // ---- Script : liste de comportements, chacun = son nom (BehaviorFactory) + ses PROPERTY
    //   "Script": { "behaviors": [ { "name": "PlayerBehavior", "properties": { "speed": 250 } } ] }
    reg.add<Script>("Script",
        [](Script& s, const SaveContext&) {
            Json list = Json::array();
            for (const Script::Slot& slot : s.behaviors) {
                if (!slot.behavior) {
                    if (!slot.missing.empty()) list.push_back(Json::parse(slot.missing, nullptr, false));
                    continue;
                }
                Json props = Json::object();
                for (const PropertyInfo& p : slot.behavior->m_properties) props[p.name] = property(p);
                list.push_back({ { "name", BehaviorFactory::get().nameOf(*slot.behavior) }, { "properties", props } });
            }
            return Json{ { "behaviors", list } };
        },
        [](Script& s, const Json& j, const LoadContext& ctx) {
            s.behaviors.clear();
            Json list = j.value("behaviors", Json::array());
            if (j.contains("behavior") && j["behavior"].is_string())   // ancien format : un seul comportement
                list = Json::array({ { { "name", j["behavior"] }, { "properties", j.value("properties", Json::object()) } } });
            if (!list.is_array()) return;
            for (const Json& entry : list) {
                const std::string name = value<std::string>(entry, "name", "");
                if (name.empty()) {
                    if (ctx.warn) ctx.warn("Script : comportement sans nom (ajoutez REGISTER_BEHAVIOR sous sa classe)");
                    continue;
                }
                std::unique_ptr<IBehavior> b = BehaviorFactory::get().create(name);
                if (!b) {   // gardé tel quel, à sa place dans la liste
                    if (ctx.warn) ctx.warn("Script : comportement inconnu « " + name + " » gardé tel quel (pas encore compilé ?)");
                    s.behaviors.push_back({ nullptr, false, entry.dump() });
                    continue;
                }
                const Json props = entry.value("properties", Json::object());
                for (PropertyInfo& p : b->m_properties)
                    if (props.contains(p.name)) readProperty(props[p.name], p);
                s.add(std::move(b));
            }
        });
}

} // namespace

SerializerRegistry& SerializerRegistry::get() {
    static SerializerRegistry instance = [] {
        SerializerRegistry r;
        registerBuiltins(r);
        return r;
    }();
    instance.syncGameComponents();
    return instance;
}

// Composants de jeu (projet) : enregistrés champ par champ grâce à REGISTER_COMPONENT / FIELD
// refait en entier à chaque changement : un module déchargé (hot reload) emporte le code de ses lambdas
void SerializerRegistry::syncGameComponents() {
    const GameComponentRegistry& registry = GameComponentRegistry::get();
    if (registry.revision() == m_gameRevision) return;
    std::erase_if(m_serializers, [](const ComponentSerializer& s) { return s.game; });
    for (const GameComponentInfo& info : registry.all()) {
        ComponentSerializer s;
        s.name = info.name;
        s.game = true;
        s.has = info.has;
        s.save = [info](Registry& r, Entity e, const SaveContext&) {
            Json j = Json::object();
            for (const PropertyInfo& p : info.reflect(r, e).fields) j[p.name] = property(p);
            return j;
        };
        s.load = [info](Registry& r, Entity e, const Json& j, const LoadContext&) {
            info.add(r, e);
            for (PropertyInfo& p : info.reflect(r, e).fields)
                if (j.contains(p.name)) readProperty(j[p.name], p);
        };
        addSerializer(std::move(s));
    }
    m_gameRevision = registry.revision();
}
