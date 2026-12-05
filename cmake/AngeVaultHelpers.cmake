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
