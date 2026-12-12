cmake_minimum_required(VERSION 3.28)
project(rpg CXX)
# compilé seul (éditeur, ide) : le sdk, chemin donné par CMakeUserPresets.json ; dans le dépôt : le moteur déjà là
if(NOT TARGET AngeVault::Engine)
  find_package(AngeVault REQUIRED)
endif()

# code de jeu du projet, inclus automatiquement (av_game_module, cmake/AngeVaultHelpers.cmake) :
#   behaviors/*.h   comportements (REGISTER_BEHAVIOR)
#   components/*.h  composants de jeu (REGISTER_COMPONENT)
#   systems/*.h     systèmes de jeu (REGISTER_SYSTEM)
# sous-dossiers acceptés (ex : systems/combat/)
# rpg_project : en-têtes (test_combat), rpg_game : module .build/game.so
av_game_module(rpg)

