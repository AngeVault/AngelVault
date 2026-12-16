# sdk : ce qu'un projet de jeu trouve avec find_package(AngeVault)
#   dev     : <build>/sdk, pointe vers les sources et le build du moteur, rien à installer
#   release : cmake --install <build> --component sdk --prefix <dossier>  ->  lib/, include/, lib/cmake/AngeVault/
include(CMakePackageConfigHelpers)

# liées en public par le moteur : le module du jeu les appelle aussi
set(_av_sfml sfml-graphics sfml-window sfml-system)

# ---- dev
set(AV_ROOT "")
set(AV_ENGINE_FILE "$<TARGET_FILE:av_engine>")
set(AV_ENGINE_IMPLIB "$<TARGET_LINKER_FILE:av_engine>")
# include du moteur, de sfml, glm et json (transitif)
set(AV_INCLUDES "$<TARGET_PROPERTY:av_engine,INTERFACE_INCLUDE_DIRECTORIES>")
set(AV_SFML "")
foreach(t ${_av_sfml})
  list(APPEND AV_SFML "$<TARGET_LINKER_FILE:${t}>")
endforeach()
set(AV_HELPERS "${CMAKE_SOURCE_DIR}/cmake/AngeVaultHelpers.cmake")
configure_file(${CMAKE_CURRENT_LIST_DIR}/AngeVaultConfig.cmake.in ${CMAKE_BINARY_DIR}/sdk-in/dev.cmake @ONLY)
file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/sdk/AngeVaultConfig.cmake INPUT ${CMAKE_BINARY_DIR}/sdk-in/dev.cmake)
# version exacte : un module doit être compilé contre ce moteur-là (abi c++)
write_basic_package_version_file(${CMAKE_BINARY_DIR}/sdk/AngeVaultConfigVersion.cmake VERSION ${AngeVault_VERSION} COMPATIBILITY ExactVersion)

# ---- release : chemins relatifs au fichier, le dossier peut être déplacé
if(WIN32)
  set(_av_bin bin)
else()
  set(_av_bin lib)
endif()
set(AV_ROOT "get_filename_component(_av_root \"\${CMAKE_CURRENT_LIST_DIR}/../../..\" ABSOLUTE)")
set(AV_ENGINE_FILE "\${_av_root}/${_av_bin}/$<TARGET_FILE_NAME:av_engine>")
set(AV_ENGINE_IMPLIB "\${_av_root}/lib/$<TARGET_LINKER_FILE_NAME:av_engine>")
set(AV_INCLUDES "\${_av_root}/include")
set(AV_SFML "")
foreach(t ${_av_sfml})
  list(APPEND AV_SFML "\${_av_root}/lib/$<TARGET_LINKER_FILE_NAME:${t}>")
endforeach()
set(AV_HELPERS "\${CMAKE_CURRENT_LIST_DIR}/AngeVaultHelpers.cmake")
configure_file(${CMAKE_CURRENT_LIST_DIR}/AngeVaultConfig.cmake.in ${CMAKE_BINARY_DIR}/sdk-in/install.cmake @ONLY)
file(GENERATE OUTPUT ${CMAKE_BINARY_DIR}/sdk-install/AngeVaultConfig.cmake INPUT ${CMAKE_BINARY_DIR}/sdk-in/install.cmake)

# libs : le moteur trouve sfml à côté de lui
set_target_properties(av_engine PROPERTIES INSTALL_RPATH "$ORIGIN")
install(TARGETS av_engine ${_av_sfml} RUNTIME DESTINATION bin COMPONENT sdk LIBRARY DESTINATION lib COMPONENT sdk ARCHIVE DESTINATION lib COMPONENT sdk)
install(FILES $<TARGET_FILE_DIR:av_engine>/AngeVault.id DESTINATION ${_av_bin} COMPONENT sdk)
# en-têtes : ceux des modules (av_module) + sfml, glm, json, tous fusionnés dans include/
install(DIRECTORY ${sfml_SOURCE_DIR}/include/ DESTINATION include COMPONENT sdk)
install(DIRECTORY ${glm_SOURCE_DIR}/glm DESTINATION include COMPONENT sdk FILES_MATCHING PATTERN "*.hpp" PATTERN "*.inl" PATTERN "*.h")
install(DIRECTORY ${nlohmann_json_SOURCE_DIR}/include/ DESTINATION include COMPONENT sdk)
install(FILES ${CMAKE_BINARY_DIR}/sdk-install/AngeVaultConfig.cmake ${CMAKE_BINARY_DIR}/sdk/AngeVaultConfigVersion.cmake
              ${CMAKE_CURRENT_LIST_DIR}/AngeVaultHelpers.cmake ${CMAKE_CURRENT_LIST_DIR}/game_module.cpp.in
        DESTINATION lib/cmake/AngeVault COMPONENT sdk)
