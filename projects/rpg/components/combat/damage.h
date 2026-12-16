#pragma once
#include "ecs/game_components.h"
#include "ecs/entity.h"
#include <SFML/System/Vector2.hpp>
#include <string>
#include <vector>

struct Damage {
    float amount = 10.f;
    float knockback = 200.f;
    float lifetime = 0.2f;
    float speed = 0.f;
    float spawnDistance = 40.f;
    bool followOwner = false;
    bool pierce = true;
    float shake = 0.f;

    Entity owner = NULL_ENTITY;
    sf::Vector2f direction{ 0.f, 1.f };
    float age = 0.f;
    std::vector<Entity> hit;
};

REGISTER_COMPONENT(Damage, FIELD(amount), FIELD(knockback), FIELD(lifetime), FIELD(speed), FIELD(spawnDistance), FIELD(followOwner), FIELD(pierce), FIELD(shake))
