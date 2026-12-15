#pragma once
#include "ecs/reflect.h"

// on entend depuis cette entité, sinon depuis le centre de la caméra
struct AudioListener {
    float height = 0.f;   // au-dessus du sol : un son qui passe tout près ne saute plus d'une oreille à l'autre
};

template<>
inline ReflectedComponent reflectComponent<AudioListener>(AudioListener& l) {
    return { "AudioListener", { { "height", PropertyInfo::Type::Float, &l.height } } };
}
