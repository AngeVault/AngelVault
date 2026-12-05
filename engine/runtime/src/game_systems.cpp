#include "game_systems.h"

GameSystemRegistry& GameSystemRegistry::get() {
        static GameSystemRegistry instance;
        return instance;
    }