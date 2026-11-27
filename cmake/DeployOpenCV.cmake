# Copia las DLLs de OpenCV junto a un ejecutable de Windows.
# Se usa tanto para VisionLab como para selftest, de modo que un build
# limpio con `--target selftest` también arranque sin tocar el PATH.
function(vl_deploy_opencv target)
  if(NOT WIN32)
    return()
  endif()

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "$<TARGET_FILE:opencv_world>"
      "$<TARGET_FILE_DIR:${target}>"
    COMMENT "Copiando opencv_world para ${target}"
  )

  get_target_property(_vl_opencv_dll opencv_world IMPORTED_LOCATION_RELEASE)
  if(_vl_opencv_dll)
    get_filename_component(_vl_opencv_bin "${_vl_opencv_dll}" DIRECTORY)
    file(GLOB _vl_opencv_video_dlls "${_vl_opencv_bin}/opencv_videoio_*.dll")
    foreach(_vl_dll IN LISTS _vl_opencv_video_dlls)
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${_vl_dll}"
          "$<TARGET_FILE_DIR:${target}>"
        COMMENT "Copiando ${_vl_dll} para ${target}"
      )
    endforeach()
  endif()
endfunction()
