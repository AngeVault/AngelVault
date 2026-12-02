#include "systems/combat/combat_system.h"

#include "components/collider2d.h"
#include "components/rigid_body2d.h"
#include "components/transform2d.h"

#include <cstdio>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #cond); ++g_failures; } } while (0)

static const std::string kSlash = std::string(AV_RPG_DIR) + "/prefab/attacks/slash.prefab";
static const std::string kFireball = std::string(AV_RPG_DIR) + "/prefab/attacks/fireball.prefab";

enum class Body { None, Static, Dynamic };

static Entity actor(Registry& r, sf::Vector2f pos, float life, Body body = Body::Dynamic) {
    Entity e = r.createEntity();
    r.addComponent<Transform2D>(e).setPosition(pos);
    r.addComponent<Collider2D>(e, Collider2D::makeBox({ 16.f, 16.f }));
    if (body != Body::None) {
        RigidBody2D& rb = r.addComponent<RigidBody2D>(e);
        rb.useGravity = false;
        rb.isStatic = body == Body::Static;
    }
    if (life > 0.f) r.addComponent<Life>(e, Life{ life, life, 0.f });
    return e;
}

static Entity enemy(Registry& r, sf::Vector2f pos, float life) {
    Entity e = actor(r, pos, life);
    r.addComponent<Npc>(e).ennemies = true;
    return e;
}

static void frame(Registry& r, CollisionSystem& col, CombatSystem& combat) {
    col.onUpdate(r, 0.016f);
    combat.onUpdate(r, 0.016f);
    r.flushPendingDestroys();
}

static float life(Registry& r, Entity e) { return r.getComponent<Life>(e).actualLife; }

int main() {
    // coup d'épée : touche l'ennemi une seule fois, le repousse, ignore le lanceur
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 0.f, 0.f }, 100.f);
        Entity foe = enemy(r, { 40.f, 0.f }, 100.f);
        Entity slash = CombatSystem::spawn(r, player, kSlash, { 1.f, 0.f });
        CHECK(r.isValid(slash) && r.hasComponent<Damage>(slash));
        frame(r, col, combat);
        CHECK(life(r, foe) == 75.f);
        CHECK(r.getComponent<RigidBody2D>(foe).velocity.x > 0.f);
        CHECK(life(r, player) == 100.f);
        frame(r, col, combat);
        CHECK(life(r, foe) == 75.f);
        for (int i = 0; i < 12; ++i) frame(r, col, combat);
        CHECK(!r.isValid(slash));   // durée de vie écoulée
    }
    // ennemi tué : supprimé
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 0.f, 0.f }, 100.f);
        Entity foe = enemy(r, { 40.f, 0.f }, 20.f);
        CombatSystem::spawn(r, player, kSlash, { 1.f, 0.f });
        frame(r, col, combat);
        CHECK(!r.isValid(foe));
    }
    // pnj amical : jamais touché par le joueur
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 0.f, 0.f }, 100.f);
        Entity friendNpc = actor(r, { 40.f, 0.f }, 100.f);
        r.addComponent<Npc>(friendNpc).ennemies = false;
        CombatSystem::spawn(r, player, kSlash, { 1.f, 0.f });
        frame(r, col, combat);
        CHECK(life(r, friendNpc) == 100.f);
    }
    // attaque d'un ennemi : touche le joueur
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 40.f, 0.f }, 100.f);
        Entity foe = enemy(r, { 0.f, 0.f }, 100.f);
        CombatSystem::spawn(r, foe, kSlash, { 1.f, 0.f });
        frame(r, col, combat);
        CHECK(life(r, player) == 75.f);
        CHECK(life(r, foe) == 100.f);
    }
    // boule de feu : avance, touche le premier ennemi puis disparaît
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 0.f, 0.f }, 100.f);
        Entity first = enemy(r, { 100.f, 0.f }, 100.f);
        Entity second = enemy(r, { 140.f, 0.f }, 100.f);
        Entity ball = CombatSystem::spawn(r, player, kFireball, { 1.f, 0.f });
        CHECK(r.isValid(ball));
        frame(r, col, combat);
        CHECK(life(r, first) == 100.f);   // pas encore arrivée
        for (int i = 0; i < 40; ++i) frame(r, col, combat);
        CHECK(life(r, first) == 80.f);
        CHECK(life(r, second) == 100.f);
        CHECK(!r.isValid(ball));
    }
    // arbre (Life, sans Npc) avec collision statique : doit pouvoir être frappé
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 0.f, 0.f }, 100.f);
        Entity tree = actor(r, { 40.f, 0.f }, 50.f, Body::Static);
        CombatSystem::spawn(r, player, kSlash, { 1.f, 0.f });
        frame(r, col, combat);
        CHECK(life(r, tree) == 25.f);
    }
    // arbre sans RigidBody2D : doit pouvoir être frappé
    {
        Registry r; CollisionSystem col; CombatSystem combat(col);
        Entity player = actor(r, { 0.f, 0.f }, 100.f);
        Entity tree = actor(r, { 40.f, 0.f }, 50.f, Body::None);
        CombatSystem::spawn(r, player, kSlash, { 1.f, 0.f });
        frame(r, col, combat);
        CHECK(life(r, tree) == 25.f);
    }

    if (g_failures == 0) std::printf("test_combat : OK\n");
    return g_failures == 0 ? 0 : 1;
}
