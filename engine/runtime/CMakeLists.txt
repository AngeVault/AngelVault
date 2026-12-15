av_module(Runtime DEPS AngeVault::Render2D AngeVault::Input AngeVault::Scene AngeVault::Ai SFML::Window AngeVault::Ui AngeVault::Audio)

# chargement de game.so (game_module.cpp) : dlopen sous linux, version attendue des modules
target_link_libraries(av_engine PRIVATE ${CMAKE_DL_LIBS})
target_compile_definitions(av_engine PRIVATE AV_GAME_MODULE_API=${AV_GAME_MODULE_API})
