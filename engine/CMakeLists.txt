add_library(av_engine SHARED) # creer a lib en .so 
set_target_properties(av_engine PROPERTIES OUTPUT_NAME AngeVault WINDOWS_EXPORT_ALL_SYMBOLS ON) # nom de la lib AngeVault et on a accet avec la lib au fonction 
add_library(AngeVault::Engine ALIAS av_engine)
# AngeVault.id : l'éditeur ne charge un module que s'il a été lié contre ce moteur-là (sinon abi différente, crash)
add_custom_command(TARGET av_engine POST_BUILD COMMAND ${CMAKE_COMMAND} -DLIB=$<TARGET_FILE:av_engine> -DOUT=$<TARGET_FILE_DIR:av_engine>/AngeVault.id -P ${PROJECT_SOURCE_DIR}/cmake/AngeVaultId.cmake VERBATIM)


# Un module = un dossier = une cible AngeVault::<Nom>. Les dépendances sont dans chaque CMakeLists.
add_subdirectory(core)        # ECS, composants de base, scripts
add_subdirectory(physics2d)   # collisions, corps rigides
add_subdirectory(particles)   # particules
add_subdirectory(tilemap)     # carte de tiles
add_subdirectory(input)       # entrées : actions nommées (clavier, souris, manette)
add_subdirectory(gameplay)    # interactions, plus tard dialogues et quêtes
add_subdirectory(render2d)    # rendu SFML : seul module qui dessine
add_subdirectory(scene)       # sauvegarde : scènes .scene, projet .angproj (JSON)
add_subdirectory(ai)          # systèmes d'IA
add_subdirectory(runtime)     # boucle de jeu (Game)
add_subdirectory(ui)          # ui de nat
add_subdirectory(audio)       # son : miniaudio, bus, effets, spatial 2d/3d

# Modules prévus, pas encore créés (un README par dossier) :
#   assets  animation

# target_link_libraries(av_engine INTERFACE
#    AngeVault::Core AngeVault::Physics2D AngeVault::Particles AngeVault::Tilemap
#     AngeVault::Render2D AngeVault::Runtime AngeVault::Input AngeVault::Scene AngeVault::Gameplay AngeVault::Ui AngeVault::Ai)

