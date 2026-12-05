#include "ecs/game_components.h"

GameComponentRegistry& GameComponentRegistry::get() {
        static GameComponentRegistry instance;
        return instance;
    }