#include "game_loop.h"
#include "game_module.h"
#include "game_systems.h"
#include "input/input_manager.h"
#include "scene/project.h"
#include "scene/scene_io.h"
#include "scene/tilemaps.h"

#include <iostream>

// AngeVaultPlayer <projet.angproj> [scène]
//   sans scène : celle de départ du projet ; l'éditeur (Ctrl+F5) passe la scène ouverte, enregistrée juste avant
int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "usage : AngeVaultPlayer <projet.angproj> [scène]\n";
        return 1;
    }
    Project project;
    std::string error;
    if (!project.load(argv[1], &error)) {
        std::cerr << "[Player] " << error << "\n";
        return 1;
    }
    // avant la scène : ses composants et behaviors viennent du module
    if (!GameModule::load(project.directory(), &error)) {
        std::cerr << "[Player] " << error << "\n";
        return 1;
    }

    GameSettings settings;   // plein écran, vsync, antialiasing... (assets/settings.cfg)
    settings.loadFromFile(project.resolve(project.settingsPath));
    const ProjectWindow& w = project.window;
    Game game(sf::Vector2u{ w.width, w.height }, w.title, settings);
    GameSystemRegistry::registerSystems(game);
    game.applySystemSettings(project.systems);   // systèmes activés / désactivés dans le .angproj

    game.setAssetDir(project.directory());
    InputManager::loadInput(game.input(), project.resolve(project.inputPath));
    SceneMeta meta;
    const std::string scenePath = argc > 2 ? std::string(argv[2]) : project.resolve(project.startScene);
    const SceneLoadResult scene = loadScene(game.registry(), meta, scenePath);
    if (!scene.ok) {
        std::cerr << "[Player] " << scene.error << "\n";
        return 1;
    }
    std::vector<std::string> warnings = scene.warnings;
    loadTilemaps(game.registry(), project.directory(), &warnings);   // fichiers .map des entités Tilemap
    for (const std::string& warning : warnings) std::cerr << "[Player] " << warning << "\n";

    game.run();
    return 0;
}
