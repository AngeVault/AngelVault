#pragma once

#include "components/transform2d.h"
#include "ecs/behavior.h"
#include "ecs/behavior_factory.h"
#include "ecs/registry.h"
#include <cmath>

class PulseBehavior : public IBehavior {
public:
    PROPERTY(float, speed, 4.f)
    PROPERTY(float, amplitude, 0.2f)
    PROPERTY(float, rotation, 0.2f)

    void onStart(Entity self, Registry& registry) override {
        if (registry.hasComponent<Transform2D>(self)) m_base = registry.getComponent<Transform2D>(self).getScale();
    }

    void onUpdate(Entity self, Registry& registry, float dt) override {
        if (!registry.hasComponent<Transform2D>(self)) return;
        m_time += dt;
        Transform2D& t = registry.getComponent<Transform2D>(self);
        t.setScale(m_base * (1.f + amplitude * std::sin(m_time * speed)));
        t.rotate(sf::degrees(rotation * dt));
    }

private:
    sf::Vector2f m_base{ 1.f, 1.f };
    float m_time = 0.f;
};
REGISTER_BEHAVIOR(PulseBehavior)
