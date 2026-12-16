#include "game_systems.h"
#include "systems/physics_system.h"
#include "systems/collision_system.h"
#include "systems/tile_collision_system.h"
#include "systems/script_system.h"
#include "systems/interaction_system.h"
#include "systems/pickup_system.h"
#include "systems/chest_system.h"
#include "systems/quest_system.h"
#include "systems/inventory_log_system.h"
#include "systems/scene_transition_system.h"
#include "systems/camera_systems.h"
#include "system/dialog_system.h"
#include "systems/audio_system.h"
#include "systems/camera_system.h"

GameSystemRegistry& GameSystemRegistry::get()
{
    static GameSystemRegistry instance;
    return instance;
}

void GameSystemRegistry::removeModule() {
    std::erase_if(m_systems, [](const GameSystemInfo& s) { return s.fromModule; });
}

void GameSystemRegistry::registerSystems(Game& game) {
    game.systems().addSystem<TileCollisionSystem>();
    game.systems().addSystem<PhysicsSystem>();
    auto& collision = game.systems().addSystem<CollisionSystem>();
    auto& interaction = game.systems().addSystem<InteractionSystem>(collision);
    game.systems().addSystem<PickupSystem>(collision, interaction);
    game.systems().addSystem<ChestSystem>(interaction);
    game.systems().addSystem<QuestSystem>(interaction);
    game.systems().addSystem<InventoryLogSystem>();
    game.systems().addSystem<SceneTransitionSystem>(game, collision, interaction);
    game.systems().addSystem<DialogSystem>(game, interaction);   //
    game.systems().addSystem<ScriptSystem>();
    registerCameraSystems(game.systems(), game.target());
    // sans AudioListener on entend depuis le centre de la caméra
    game.systems().addSystem<AudioSystem>(game.sounds(), [] {
        const sf::Vector2f c = CameraSystem::currentView().getCenter();
        return glm::vec3(c.x, c.y, 0.f);
    });
}