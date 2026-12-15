# Son : moteur audio sur miniaudio, aucun type miniaudio dans les en-têtes publics
av_module(Audio DEPS AngeVault::Core nlohmann_json::nlohmann_json)

# miniaudio reste privé : le sdk et les jeux ne voient que audio_engine.h
target_include_directories(av_engine SYSTEM PRIVATE ${miniaudio_SOURCE_DIR})
find_package(Threads REQUIRED)
target_link_libraries(av_engine PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
if(UNIX AND NOT APPLE)
  target_link_libraries(av_engine PRIVATE m)
endif()
