#pragma once
#include "ecs/reflect.h"
#include <SFML/System/Vector2.hpp>
#include <string>

// acoustique d'un lieu (grotte, salle, sous l'eau) : réverb et étouffement d'un bus quand l'écouteur est dedans
struct AudioZone {
    std::string bus = "sfx";                // la musique passe par un autre bus et reste intacte
    bool global = false;                    // toute la scène, sinon le rectangle autour du Transform2D
    sf::Vector2f halfSize{ 256.f, 256.f };
    float reverb = 0.5f;                    // part de réverb, de 0 à 1
    float roomSize = 0.8f;                  // de 0 à 1 : plus grand, plus la queue dure
    float damping = 0.5f;                   // de 0 à 1 : aigus absorbés par les parois
    float lowPass = 0.f;                    // hz, 0 = pas d'étouffement
    float fade = 1.f;                       // secondes pour entrer ou sortir
};

template<>
inline ReflectedComponent reflectComponent<AudioZone>(AudioZone& z) {
    return { "AudioZone", {
        { "bus", PropertyInfo::Type::String, &z.bus },
        { "global", PropertyInfo::Type::Bool, &z.global },
        { "halfSize", PropertyInfo::Type::Vec2f, &z.halfSize },
        { "reverb", PropertyInfo::Type::Float, &z.reverb },
        { "roomSize", PropertyInfo::Type::Float, &z.roomSize },
        { "damping", PropertyInfo::Type::Float, &z.damping },
        { "lowPass", PropertyInfo::Type::Float, &z.lowPass },
        { "fade", PropertyInfo::Type::Float, &z.fade },
    } };
}
