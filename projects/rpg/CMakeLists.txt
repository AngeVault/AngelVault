# code de jeu du projet, inclus automatiquement (av_game_module, cmake/AngeVaultHelpers.cmake) :
#   behaviors/*.h   comportements (REGISTER_BEHAVIOR)
#   components/*.h  composants de jeu (REGISTER_COMPONENT)
#   systems/*.h     systèmes de jeu (REGISTER_SYSTEM)
# sous-dossiers acceptés (ex : systems/combat/)
# rpg_project : en-têtes (rpg, éditeur, test_combat), rpg_game : module game.so
av_game_module(rpg)

if(AV_BUILD_RPG)
  add_executable(rpg main.cpp)
  target_link_libraries(rpg PRIVATE rpg_project)
  av_copy_assets(rpg ${CMAKE_CURRENT_SOURCE_DIR}/assets)
  # Le projet (rpg.angproj) et ses scènes, pour lancer rpg.exe tout seul
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/rpg.angproj)
    add_custom_command(TARGET rpg POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/rpg.angproj $<TARGET_FILE_DIR:rpg>/rpg.angproj)
  endif()
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/prefab)
    add_custom_command(TARGET rpg POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/prefab $<TARGET_FILE_DIR:rpg>/prefab)
  endif()
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/scenes)
    add_custom_command(TARGET rpg POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/scenes $<TARGET_FILE_DIR:rpg>/scenes)
  endif()
endif()
