#include "game_loop.h"
#include "game_systems.h"
#include "input/input_manager.h"
#include "rpg_game_code.h"
#include "scene/project.h"
#include "scene/scene_io.h"
#include "scene/tilemaps.h"

#include <iostream>

// rpg.exe [chemin/vers/rpg.angproj] [chemin/vers/scene.scene]
//   Sans argument : rpg.angproj à côté de l'exe (copié par CMake avec scenes/), et sa scène de départ.
//   L'éditeur (Ctrl+F5) passe le .angproj du projet source et la scène ouverte (enregistrée juste avant).
int main(int argc, char** argv)
{
    const std::string projectPath = argc > 1 ? argv[1] : "rpg.angproj";
    Project project;
    std::string error;
    const bool hasProject = project.load(projectPath, &error);
    if (!hasProject) {
        std::cerr << "[RPG] " << error << "\n";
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
        std::cerr << "[RPG] " << scene.error << "\n";
        return 1;
    }
    std::vector<std::string> warnings = scene.warnings;
    loadTilemaps(game.registry(), project.directory(), &warnings);   // fichiers .map des entités Tilemap
    for (const std::string& warning : warnings) std::cerr << "[RPG] " << warning << "\n";

    game.run();
    return 0;
}
