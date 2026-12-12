#include "ecs/game_components.h"

GameComponentRegistry& GameComponentRegistry::get() {
        static GameComponentRegistry instance;
        return instance;
    }

void GameComponentRegistry::removeModule() {
    std::erase_if(m_components, [](const GameComponentInfo& c) { return c.fromModule; });
    ++m_revision;
}
