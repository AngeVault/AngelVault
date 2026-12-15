add_executable(AngeVaultEditor WIN32
    src/main.cpp
    src/sfml_widget.h
    src/sfml_widget.cpp
    src/customWindow.h
    src/customWindow.cpp
    src/titleBar.h
    src/titleBar.cpp
    src/tilemap_view.h
    src/tilemap_view.cpp
    src/game_view.h
    src/game_view.cpp
    src/input_settings_dialog.h
    src/tileset_dialog.h
    src/tileset_dialog.cpp
    src/tileset_view.h
    src/tileset_view.cpp
    src/tileset_import.h
    src/tileset_import.cpp
    src/brush_footprint.h
    src/systems_dialog.h
    src/systems_dialog.cpp
    src/game_settings_dialog.h
    src/game_settings_dialog.cpp
    src/input_settings_dialog.cpp
    src/qt_sfml_input.h
    src/qt_sfml_input.cpp
    src/theme_manager.h
    src/theme_manager.cpp
    src/editor_context.h
    src/editor_context.cpp
    src/component_descriptors.h
    src/external_tools.h
    src/external_tools.cpp
    src/project_build.h
    src/project_build.cpp
    src/compile_button.h
    src/compile_button.cpp
    src/component_descriptors.cpp
    src/component_visuals.h
    src/component_visuals.cpp
    src/panels/hierarchy_panel.h
    src/panels/hierarchy_panel.cpp
    src/panels/inspector_panel.h
    src/panels/inspector_panel.cpp
    src/panels/project_panel.h
    src/panels/project_panel.cpp
    src/panels/console_panel.h
    src/panels/console_panel.cpp
    src/panels/component_library_panel.h
    src/panels/component_library_panel.cpp
    src/scene_toolbar.h
    src/scene_toolbar.cpp
    src/panels/tile_palette_panel.h
    src/panels/tile_palette_panel.cpp
    assets/resources.qrc
        # icônes + QSS (accessibles via ":/resources/...")
)

if(WIN32)  # Cible Windows 10 pour exposer les déclarations des API DPI utilisées par l’éditeur.
  target_compile_definitions(AngeVaultEditor PRIVATE
          WINVER=0x0A00
          _WIN32_WINNT=0x0A00
  )
endif()

# Icônes des fichiers du panneau Project : toutes les images de assets/icons/files/
# sont ajoutées automatiquement (":/resources/icons/files/<nom>.png"), sans toucher resources.qrc.
file(GLOB AV_FILE_ICONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/files/*.png")
set(_av_qrc "<RCC>\n  <qresource prefix=\"/resources/icons/files\">\n")
foreach(_icon IN LISTS AV_FILE_ICONS)
  get_filename_component(_name "${_icon}" NAME)
  string(APPEND _av_qrc "    <file alias=\"${_name}\">${_icon}</file>\n")
endforeach()
string(APPEND _av_qrc "  </qresource>\n</RCC>\n")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/file_icons.qrc" CONTENT "${_av_qrc}")
target_sources(AngeVaultEditor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/file_icons.qrc")

set_target_properties(AngeVaultEditor PROPERTIES AUTORCC ON)

# Panneaux façon Visual Studio / Unity : Qt Advanced Docking System (LGPL 2.1, compilée en statique)
# repères de dépôt, onglets glissables, panneaux flottants et masqués sur le côté, disposition mémorisée.
include(FetchContent)
# ADS cherche Qt sous le nom « QT » (Qt5 ou Qt6) : on lui donne le kit déjà trouvé pour l'éditeur
set(QT_VERSION_MAJOR 6)
set(QT_DIR "${Qt6_DIR}")
get_filename_component(_av_qt_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
list(APPEND CMAKE_PREFIX_PATH "${_av_qt_prefix}")
# ADS se lie à Qt6::GuiPrivate (en-têtes privés utiles seulement sous Linux). Depuis Qt 6.9 ce module
# se charge à part ; s'il manque au kit, une cible vide suffit (Windows n'en a pas besoin).
set(QT_NO_PRIVATE_MODULE_WARNING ON)   # avertissement « module privé » : ADS n'en utilise rien sous Windows
find_package(Qt6 COMPONENTS GuiPrivate QUIET)
if(NOT TARGET Qt6::GuiPrivate)
  add_library(Qt6::GuiPrivate INTERFACE IMPORTED)
endif()
set(BUILD_STATIC ON CACHE BOOL "ADS : bibliothèque statique" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "ADS : pas d'exemples" FORCE)
set(ADS_VERSION 4.4.1 CACHE STRING "ADS : version (pas de dépôt git dans l'archive)" FORCE)
FetchContent_Declare(qtads
    URL https://github.com/githubuser0xFFFF/Qt-Advanced-Docking-System/archive/refs/tags/4.4.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(qtads)

target_link_libraries(AngeVaultEditor PRIVATE Qt6::Widgets AngeVault::Engine)
target_link_libraries(AngeVaultEditor PRIVATE ads::qtadvanceddocking-qt6)
target_include_directories(AngeVaultEditor PRIVATE src)

# Dossier montré par le panneau Project : le projet source (assets + scripts), pas la copie dans bin/
target_compile_definitions(AngeVaultEditor PRIVATE AV_PROJECT_DIR="${CMAKE_SOURCE_DIR}/projects/rpg")
# Exécuter > Compiler : le projet est configuré avec le sdk du moteur, et la même chaîne que lui (abi c++)
# release : les outils de tools/ et le sdk de lib/ passent avant ces chemins de la machine de build
target_compile_definitions(AngeVaultEditor PRIVATE AV_SDK_DIR="${CMAKE_BINARY_DIR}/sdk" AV_CMAKE="${CMAKE_COMMAND}"
  AV_MAKE_PROGRAM="${CMAKE_MAKE_PROGRAM}" AV_CXX_COMPILER="${CMAKE_CXX_COMPILER}" AV_BUILD_TYPE="${CMAKE_BUILD_TYPE}")

# Textures -> bin/assets, à côté de l'exécutable : les tilesets (rangés dans projects/sandbox/assets)
# puis les assets du RPG
av_copy_assets(AngeVaultEditor ${CMAKE_SOURCE_DIR}/projects/sandbox/assets)
if(EXISTS ${CMAKE_SOURCE_DIR}/projects/rpg/assets)
  av_copy_assets(AngeVaultEditor ${CMAKE_SOURCE_DIR}/projects/rpg/assets)
endif()

# le player (Ctrl+F5) est compilé avec l'éditeur, le code des projets par Exécuter > Compiler
add_dependencies(AngeVaultEditor AngeVaultPlayer)

if(WIN32)
  # dwmapi : ombre / coins arrondis / Snap ; shell32 : barre des tâches auto-masquée
  target_link_libraries(AngeVaultEditor PRIVATE dwmapi shell32 user32)

  find_program(WINDEPLOYQT windeployqt HINTS "${Qt6_DIR}/../../../bin")
  if(WINDEPLOYQT)
    add_custom_command(TARGET AngeVaultEditor POST_BUILD
      COMMAND ${WINDEPLOYQT} --no-compiler-runtime $<TARGET_FILE:AngeVaultEditor>)
  endif()
endif()

# ---- release : éditeur dans bin/, Qt déployé à côté (libs dans lib/, plugins dans plugins/), assets copiés au build
set_target_properties(AngeVaultEditor PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
install(TARGETS AngeVaultEditor RUNTIME DESTINATION bin COMPONENT editor)
install(DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets DESTINATION bin COMPONENT editor)
# sans le moteur ni sfml (le composant sdk les installe, avec le bon rpath) ni les libs système
# donner POST_EXCLUDE_REGEXES remplace l'exclusion des dossiers système de qt : on la remet (\$ : évalué au déploiement)
qt_generate_deploy_script(TARGET AngeVaultEditor OUTPUT_SCRIPT av_qt_deploy CONTENT [=[
# l'exe installé ne connaît que $ORIGIN/../lib : le qt du système (/usr/lib64) passerait avant celui du build
# le temps du déploiement, son rpath montre aussi le qt du build
set(av_exe "\${QT_DEPLOY_PREFIX}/bin/$<TARGET_FILE_NAME:AngeVaultEditor>")
if(CMAKE_HOST_UNIX)
  file(RPATH_SET FILE "\${av_exe}" NEW_RPATH "\$ORIGIN/../lib:\${__QT_DEPLOY_QT_INSTALL_PREFIX}/lib")
endif()
set(av_exclude "libAngeVault" "libsfml-" "AngeVault\\.dll" "sfml-.*\\.dll")
foreach(dir IN LISTS QT_DEPLOY_IGNORED_LIB_DIRS)
  list(APPEND av_exclude "^\${dir}/")
endforeach()
qt_deploy_runtime_dependencies(EXECUTABLE "bin/$<TARGET_FILE_NAME:AngeVaultEditor>" GENERATE_QT_CONF NO_TRANSLATIONS POST_EXCLUDE_REGEXES \${av_exclude})
if(CMAKE_HOST_UNIX)
  file(RPATH_SET FILE "\${av_exe}" NEW_RPATH "\$ORIGIN/../lib")
endif()
]=])
install(SCRIPT ${av_qt_deploy} COMPONENT editor)
