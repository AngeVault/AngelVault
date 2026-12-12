#pragma once
// code de jeu d'un projet (game.so / game.dll, cible <nom>_game de av_game_module)
// une fois chargé, ses REGISTER_* remplissent les registres du moteur : à faire avant d'ouvrir une scène
#include <string>

namespace GameModule {

// <dossier du projet>/.build/game.so
std::string path(const std::string& projectDir);

// un projet avec un CMakeLists.txt a du code de jeu : sans son module, ses composants restent manquants (MissingComponents)
bool required(const std::string& projectDir);

// compilé contre ce moteur-là (.build/game.id = AngeVault.id) : sinon abi différente, le charger planterait
bool upToDate(const std::string& projectDir);

// true si le projet n'a pas de code ou si son module est chargé
// charge une copie dans .build/loaded/ : game.so peut être recompilé pendant que l'éditeur tourne
bool load(const std::string& projectDir, std::string* error = nullptr);

// hot reload : décharge le module puis charge le game.so recompilé
// avant : plus rien ne doit venir de son code (entités avec ses composants ou behaviors, pools du registry, Game lancé,
// copies des infos des registres), sinon ça pointe dans du code déchargé
bool reload(const std::string& projectDir, std::string* error = nullptr);

bool loaded();

}
