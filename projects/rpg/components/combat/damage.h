#pragma once
#include "ecs/game_components.h"
#include "ecs/entity.h"
#include <SFML/System/Vector2.hpp>
#include <string>
#include <vector>

// une attaque : entité avec un Collider2D déclencheur, créée depuis un prefab (prefab/attacks/)
// touche les entités avec Life du camp adverse (Npc.ennemies), jamais celle qui l'a lancée
struct Damage {
    float amount = 10.f;
    float knockback = 200.f;
    float lifetime = 0.2f;        // secondes avant de disparaître
    float speed = 0.f;            // vers la direction visée, 0 = reste sur place
    float spawnDistance = 40.f;   // apparaît devant le lanceur
    bool followOwner = false;     // colle au lanceur (coup d'épée)
    bool pierce = true;           // false = disparaît au premier coup
    float shake = 0.f;            // tremblement caméra quand ça touche

    // état du jeu, pas sauvegardé
    Entity owner = NULL_ENTITY;
    sf::Vector2f direction{ 0.f, 1.f };
    float age = 0.f;
    std::vector<Entity> hit;
};

REGISTER_COMPONENT(Damage, FIELD(amount), FIELD(knockback), FIELD(lifetime), FIELD(speed), FIELD(spawnDistance), FIELD(followOwner), FIELD(pierce), FIELD(shake))
