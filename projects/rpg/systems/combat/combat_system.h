#pragma once
#include "game_systems.h"
#include "game_loop.h"
#include "scene/prefab.h"
#include "systems/collision_system.h"
#include "utils/camera_utils.h"
#include "components/transform2d.h"
#include "components/rigid_body2d.h"
#include "../../components/combat/damage.h"
#include "../../components/life.h"
#include "../../components/npc.h"

#include <algorithm>
#include <iostream>
#include <cmath>

// attaques (composant Damage) : deplacement, durée de vie, dégâts au contact
class CombatSystem : public ISystem {
public:
    explicit CombatSystem(Game& game) : m_game(&game) {
        priority = 4;   // après les collisions (1) et les scripts (2)
        s_game = &game;
    }
    // sans Game (tests) : prefabs lus depuis le dossier courant
    explicit CombatSystem(CollisionSystem& collision) : m_collision(&collision) { priority = 4; }
    ~CombatSystem() override { if (m_game && s_game == m_game) s_game = nullptr; }

    // crée l'attaque du prefab devant `owner`, tournée vers `direction`
    static Entity spawn(Registry& registry, Entity owner, const std::string& prefab, sf::Vector2f direction) {
        if (prefab.empty() || !registry.hasComponent<Transform2D>(owner)) return NULL_ENTITY;
        const float len = std::hypot(direction.x, direction.y);
        const sf::Vector2f dir = len > 0.f ? direction / len : sf::Vector2f{ 0.f, 1.f };
        const std::string path = !s_game || s_game->assetDir().empty() ? prefab : s_game->assetDir() + "/" + prefab;
        const SceneLoadResult r = instantiatePrefabFile(registry, path);
        if (!r.ok || r.entities.empty()) { std::cerr << "[Combat] prefab illisible : " << prefab << "\n"; return NULL_ENTITY; }
        const Entity e = r.entities.front();
        if (!registry.hasComponent<Damage>(e)) registry.addComponent<Damage>(e);
        Damage& d = registry.getComponent<Damage>(e);
        d.owner = owner;
        d.direction = dir;
        if (registry.hasComponent<Transform2D>(e)) {
            Transform2D& t = registry.getComponent<Transform2D>(e);
            t.setPosition(registry.getComponent<Transform2D>(owner).getPosition() + dir * d.spawnDistance);
            t.setRotation(sf::radians(std::atan2(dir.y, dir.x)));
        }
        return e;
    }

    void onUpdate(Registry& registry, float dt) override {
        if (!m_collision && m_game)
            for (ISystem* s : m_game->systems().list())
                if ((m_collision = dynamic_cast<CollisionSystem*>(s))) break;
        if (m_collision)
            for (const CollisionInfo& c : m_collision->contacts()) {
                touch(registry, c.entityA, c.entityB);
                touch(registry, c.entityB, c.entityA);
            }

        registry.view<Damage, Transform2D>([&](Entity e, Damage& d, Transform2D& t) {
            d.age += dt;
            if (d.age >= d.lifetime) { registry.destroyEntity(e); return; }
            if (d.followOwner && registry.isValid(d.owner) && registry.hasComponent<Transform2D>(d.owner))
                t.setPosition(registry.getComponent<Transform2D>(d.owner).getPosition() + d.direction * (d.spawnDistance + d.speed * d.age));
            else if (d.speed != 0.f) t.setPosition(t.getPosition() + d.direction * d.speed * dt);
        });
    }

private:
    // camp : ennemi ou non (joueur, pnj amicaux)
    static bool isEnemy(Registry& registry, Entity e) {
        return registry.hasComponent<Npc>(e) && registry.getComponent<Npc>(e).ennemies;
    }

    void touch(Registry& registry, Entity attack, Entity target) {
        if (!registry.isValid(attack) || !registry.isValid(target)) return;
        if (!registry.hasComponent<Damage>(attack) || !registry.hasComponent<Life>(target)) return;
        Damage& d = registry.getComponent<Damage>(attack);
        if (target == d.owner || d.age >= d.lifetime) return;
        if (registry.isValid(d.owner) && isEnemy(registry, d.owner) == isEnemy(registry, target)) return;
        if (std::find(d.hit.begin(), d.hit.end(), target) != d.hit.end()) return;
        Life& life = registry.getComponent<Life>(target);
        if (life.actualLife <= 0.f) return;

        d.hit.push_back(target);
        life.actualLife -= d.amount;
        if (d.shake > 0.f) Camera::shake(registry, d.shake);
        if (life.actualLife <= 0.f) registry.destroyEntity(target);
        else if (registry.hasComponent<RigidBody2D>(target) && registry.hasComponent<Transform2D>(target)) {
            sf::Vector2f push = registry.getComponent<Transform2D>(target).getPosition() - registry.getComponent<Transform2D>(attack).getPosition();
            const float len = std::hypot(push.x, push.y);
            push = len > 0.f ? push / len : d.direction;
            registry.getComponent<RigidBody2D>(target).velocity += push * d.knockback;
        }
        if (!d.pierce) d.age = d.lifetime;   // disparaît à la prochaine image
    }

    Game* m_game = nullptr;
    CollisionSystem* m_collision = nullptr;
    inline static Game* s_game = nullptr;
};

REGISTER_SYSTEM(CombatSystem)
