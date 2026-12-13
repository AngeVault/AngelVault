include(FetchContent)

# Libs statiques : rien à livrer à part Qt (voir windeployqt dans editor/CMakeLists.txt)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SFML_BUILD_AUDIO   OFF CACHE BOOL "" FORCE)   # passer à ON quand le module audio existera
set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.1.0 GIT_SHALLOW ON SYSTEM EXCLUDE_FROM_ALL)
FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1 GIT_SHALLOW ON SYSTEM EXCLUDE_FROM_ALL)
# JSON (.scene, .angproj, .map, .tileset) : bibliothèque en-têtes seulement
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
    DOWNLOAD_EXTRACT_TIMESTAMP ON SYSTEM EXCLUDE_FROM_ALL)
# audio : un seul header, compilé par engine/audio (SOURCE_SUBDIR absent : on ne lance pas leur cmake)
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26 GIT_SHALLOW ON SOURCE_SUBDIR none)

set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(SFML glm nlohmann_json miniaudio)