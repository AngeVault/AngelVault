# AngeVaultPlayer <projet.angproj> [scène] : charge le module du projet puis joue la scène
add_executable(AngeVaultPlayer main.cpp)
target_link_libraries(AngeVaultPlayer PRIVATE AngeVault::Engine)
set_target_properties(AngeVaultPlayer PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
install(TARGETS AngeVaultPlayer RUNTIME DESTINATION bin COMPONENT editor)
