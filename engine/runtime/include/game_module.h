#pragma once
// code de jeu d'un projet (game.so / game.dll, cible <nom>_game de av_game_module)
// une fois chargé, ses REGISTER_* remplissent les registres du moteur : à faire avant d'ouvrir une scène
#include <string>

namespace GameModule {

// <dossier du projet>/.build/game.so
std::string path(const std::string& projectDir);

// un projet avec un CMakeLists.txt a du code de jeu : sans son module, ses composants restent manquants (MissingComponents)
bool required(const std::string& projectDir);

// true si le projet n'a pas de code ou si son module est chargé ; jamais déchargé (les entités pointent dessus)
// charge une copie dans .build/loaded/ : game.so peut être recompilé pendant que l'éditeur tourne
bool load(const std::string& projectDir, std::string* error = nullptr);

}
