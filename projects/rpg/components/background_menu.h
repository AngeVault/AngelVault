#pragma once
#include "ecs/game_components.h"
#include <SFML/System/Vector2.hpp>
#include <string>


struct background_menu {
    std::string path = "assets/backgrounds/";
    int min = 1;
    int current = 1;
    int max = 100;
    float frameRate = 1.0f;
    float transitionSpeed = 0.3f;
    float time = 0.0f;
};

REGISTER_COMPONENT(background_menu, FIELD(path), FIELD(min), FIELD(current), FIELD(max), FIELD(frameRate), FIELD(transitionSpeed))
