#pragma once

#include "ecs/game_components.h"

struct Spin {
    float degreesPerSecond = 90.f;   // vitesse de rotation
    bool clockwise = true;
};
REGISTER_COMPONENT(Spin, FIELD(degreesPerSecond), FIELD(clockwise))
