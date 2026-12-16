function(av_module name)
  cmake_parse_arguments(AV "" "" "DEPS" ${ARGN})
  file(GLOB_RECURSE srcs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
  target_sources(av_engine PRIVATE ${srcs})
  # sources pendant le build, include/ du sdk une fois installé
  target_include_directories(av_engine PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
  install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/ DESTINATION include COMPONENT sdk)
  # les modules internes sont déjà dans av_engine, on ne lie que l'externe
  foreach(dep IN LISTS AV_DEPS)
    if(NOT dep MATCHES "^AngeVault::")
      target_link_libraries(av_engine PUBLIC ${dep})
    endif()
  endforeach()
  add_library(AngeVault::${name} ALIAS av_engine)
endfunction()

# à changer si la façon de charger un module change : l'éditeur refusera les anciens
set(AV_GAME_MODULE_API 1)

# av_game_module(nom) : code de jeu du dossier courant (components/, behaviors/, systems/, sous-dossiers acceptés)
#   <nom>_project : en-têtes + <nom>_game_code.h généré qui inclut tout
#   <nom>_game    : module game.so / game.dll, les REGISTER_* s'enregistrent au chargement
function(av_game_module name)
  set(dir ${CMAKE_CURRENT_SOURCE_DIR})
  set(gen ${CMAKE_CURRENT_BINARY_DIR}/generated)
  file(GLOB_RECURSE files CONFIGURE_DEPENDS
       ${dir}/components/*.h ${dir}/components/*.hpp
       ${dir}/behaviors/*.h ${dir}/behaviors/*.hpp
       ${dir}/systems/*.h ${dir}/systems/*.hpp)
  set(header "// généré par cmake depuis ${dir} : ne pas modifier\n#pragma once\n")
  foreach(f ${files})
    string(APPEND header "#include \"${f}\"\n")
  endforeach()
  file(CONFIGURE OUTPUT ${gen}/${name}_game_code.h CONTENT "${header}")
  set(AV_NAME ${name})
  configure_file(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/game_module.cpp.in ${gen}/${name}_game_module.cpp @ONLY)

  add_library(${name}_project INTERFACE)
  target_include_directories(${name}_project INTERFACE ${dir} ${gen})
  target_link_libraries(${name}_project INTERFACE AngeVault::Engine)

  # les .h dans les sources : l'ide les rattache à une cible
  add_library(${name}_game MODULE ${gen}/${name}_game_module.cpp ${files})
  target_link_libraries(${name}_game PRIVATE ${name}_project)
  # gcc : sans symboles « unique », sinon dlclose ne décharge rien et le module rechargé réutiliserait les variables de l'ancien
  target_compile_options(${name}_game PRIVATE $<$<CXX_COMPILER_ID:GNU>:-fno-gnu-unique>)
  # projet compilé seul : mêmes réglages que le moteur (sources en utf-8 pour msvc, pas de scan des modules c++20)
  target_compile_options(${name}_game PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
  set_target_properties(${name}_game PROPERTIES CXX_SCAN_FOR_MODULES OFF)
  set_target_properties(${name}_game PROPERTIES PREFIX "" OUTPUT_NAME game)
  # game.id : empreinte du moteur au moment du lien, comparée au chargement
  add_custom_command(TARGET ${name}_game POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE_DIR:AngeVault::Engine>/AngeVault.id $<TARGET_FILE_DIR:${name}_game>/game.id VERBATIM)
  # projet compilé seul (éditeur, ide) : <dossier>/.build/game.so, là où l'éditeur et le player le cherchent
  # dans le dépôt du moteur il reste dans le build, pour ne pas écraser celui du projet
  if(CMAKE_SOURCE_DIR STREQUAL dir)
    set_target_properties(${name}_game PROPERTIES LIBRARY_OUTPUT_DIRECTORY $<1:${dir}/.build>)   # genex : pas de sous-dossier Debug/
  endif()
endfunction()

# Copie le dossier assets/ à côté de l'exécutable après chaque build
function(av_copy_assets target dir)
  # cible toujours lancée : un asset modifié seul est copié même sans recompiler l'exe
  string(MD5 hash "${dir}")
  string(SUBSTRING ${hash} 0 8 hash)
  set(copy ${target}_assets_${hash})
  add_custom_target(${copy} ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${dir} $<TARGET_FILE_DIR:${target}>/assets)
  add_dependencies(${target} ${copy})
endfunction()
