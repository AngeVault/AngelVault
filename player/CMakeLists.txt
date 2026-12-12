# AngeVaultPlayer <projet.angproj> [scène] : charge le module du projet puis joue la scène
add_executable(AngeVaultPlayer main.cpp)
target_link_libraries(AngeVaultPlayer PRIVATE AngeVault::Engine)
