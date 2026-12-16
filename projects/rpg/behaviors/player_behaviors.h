//
// Created by p.pagliazzo on 27/10/2026.
//
#include "ecs/behavior.h"
#include "ecs/registry.h"
#include "components/rigid_body2d.h"
#include "components/collider2d.h"
#include "input/input.h"
#include "audio/sound.h"
#include "ecs/behavior_factory.h"
#include "../components/life.h"
#include "../systems/combat/combat_system.h"
#include "components/geometry.h"
#include "components/sprite_animator.h"
#include "utils/camera_utils.h"
#include <algorithm>
#include <cmath>
#pragma once

class PlayerBehavior : public IBehavior {
public:
    PROPERTY(float, speed, 250.f)
    PROPERTY(float, shakeOnJump, 0.4f)
    PROPERTY(std::string, idleClip, "Idle")
    PROPERTY(std::string, moveClip, "Run")
    // attaque de base (action « attaque ») : plus tard, l'arme équipée donnera son prefab
    PROPERTY(std::string, attackPrefab, "prefab/attacks/slash.prefab")
    PROPERTY(std::string, attackClip, "Attack1")
    PROPERTY(std::string, attackSound, "punch")
    PROPERTY(float, attackDuration, 0.5f)
    PROPERTY(float, attackHitTime, 0.2f)
    // magie (action « magie »)
    PROPERTY(std::string, magicPrefab, "prefab/attacks/fireball.prefab")
    PROPERTY(std::string, magicClip, "Special1")
    PROPERTY(float, magicDuration, 0.6f)
    PROPERTY(float, magicHitTime, 0.35f)
    // pas : un son de la banque tous les stepInterval secondes en marchant
    PROPERTY(std::string, stepSound, "step")
    PROPERTY(float, stepInterval, 0.32f)

        void onUpdate(Entity self, Registry& registry, float dt) override
    {

        keyTimer += dt;

        auto& rb = registry.getComponent<RigidBody2D>(self);
        const bool alive = !registry.hasComponent<Life>(self) || registry.getComponent<Life>(self).actualLife > 0.f;
        if (alive)
        {
            // Input Manager (assets/input.cfg) : flèches, ZQSD/WASD et stick gauche par défaut  
            float moveX = Input::getAxis("Horizontal");
            float moveY = Input::getAxis("Vertical");
            const float len = std::hypot(moveX, moveY);
            if (len > 1.f) { moveX /= len; moveY /= len; }
            if (moveX != 0.f || moveY != 0.f) facing = { moveX, moveY };

            if (!action.active()) {
                if (Input::getButtonDown("attaque")) start(self, registry, { attackPrefab, attackClip, attackSound, attackDuration, attackHitTime });
                else if (Input::getButtonDown("magie")) start(self, registry, { magicPrefab, magicClip, "", magicDuration, magicHitTime });
            }
            if (action.active()) {
                const float before = action.timer;
                action.timer -= dt;
                // l'attaque part une seule fois, au bon moment du geste
                const float hitAt = action.duration - action.hitTime;
                if (before >= hitAt && action.timer <= hitAt) {
                    CombatSystem::spawn(registry, self, action.prefab, facing);
                    if (!action.sound.empty()) sound::play(action.sound);
                }
                rb.velocity = { 0.f, 0.f };   // immobile pendant le geste
                if (action.active()) return;
                if (registry.hasComponent<SpriteAnimator>(self)) registry.getComponent<SpriteAnimator>(self).fps = savedFps;
            }

            rb.velocity.x = moveX * speed;
            rb.velocity.y = moveY * speed;

            // premier pas dès qu'on repart, puis au rythme de la marche
            if (moveX != 0.f || moveY != 0.f) {
                stepTimer -= dt;
                if (stepTimer <= 0.f) {
                    sound::play(stepSound);
                    stepTimer = stepInterval;
                }
            } else {
                stepTimer = 0.f;
            }

            // garde la dernière direction à l'arrêt
            if (registry.hasComponent<SpriteAnimator>(self)) {
                auto& anim = registry.getComponent<SpriteAnimator>(self);
                const bool moving = moveX != 0.f || moveY != 0.f;
                anim.clip = moving ? moveClip : idleClip;
                if (moving) anim.facing = { moveX, moveY };
            }

            if (Input::getButtonDown("saute")) Camera::shake(registry, shakeOnJump);   // démo CameraShake

            if(Input::getButtonDown("noclip")) {
                if (!isNoclip) {
                    registry.removeComponent<Collider2D>(self);
                    speed = 1000;
                    isNoclip = true;
                }
                else {
                    registry.addComponent<Collider2D>(self)
                    speed = lastSpeed;
                    isNoclip = false;

                }
            }

        }
    }

private:
    struct Action {
        std::string prefab, clip, sound;
        float duration = 0.f, hitTime = 0.f, timer = 0.f;
        bool active() const { return timer > 0.f; }
    };

    void start(Entity self, Registry& registry, Action a) {
        a.duration = std::max(a.duration, 0.05f);
        a.timer = a.duration;
        action = a;
        if (!registry.hasComponent<SpriteAnimator>(self)) return;
        auto& anim = registry.getComponent<SpriteAnimator>(self);
        anim.clip = a.clip;
        anim.playing.clear();   // relance le clip même s'il jouait déjà
        savedFps = anim.fps;
        anim.fps = std::max(1, anim.frames) / a.duration;   // tout le clip pendant le geste
        anim.facing = facing;
    }

    float keyTimer = 0;
    float stepTimer = 0.f;
    Action action;
    float savedFps = 12.f;
    sf::Vector2f facing{ 0.f, 1.f };
    sf
    bool isNoclip = false;
    float lastSpeed = speed;
};

// Nom utilisé dans les fichiers .scene ("behavior": "PlayerBehavior")
REGISTER_BEHAVIOR(PlayerBehavior)
