function(av_module name)
  cmake_parse_arguments(AV "" "" "DEPS" ${ARGN})
  file(GLOB_RECURSE srcs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
  target_sources(av_engine PRIVATE ${srcs})
  target_include_directories(av_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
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
  # l'éditeur compile la cible <dossier>_game (Exécuter > Compiler)
  get_filename_component(folder ${dir} NAME)
  if(NOT name STREQUAL folder)
    message(WARNING "av_game_module(${name}) : le nom doit être celui du dossier (${folder}) pour compiler depuis l'éditeur")
  endif()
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
  # dans le projet (<dossier>/.build/game.so) : l'éditeur et le player l'y cherchent, genex = pas de sous-dossier Debug/
  set_target_properties(${name}_game PROPERTIES PREFIX "" OUTPUT_NAME game LIBRARY_OUTPUT_DIRECTORY $<1:${dir}/.build>)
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
