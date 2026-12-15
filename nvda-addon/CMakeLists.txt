if(NOT TARGET data)
  message(FATAL_ERROR "The NVDA add-on needs compiled data. For cross builds set NativeBuild_DIR.")
endif()

# Stage at build time so an edit to the driver or a new Git revision is
# reflected even when the DLL does not need rebuilding.
add_custom_target(nvda-addon ALL
  COMMAND ${CMAKE_COMMAND}
    "-DDLL=$<TARGET_FILE:espeak-ng>"
    "-DDATA=${DATA_DIST_DIR}"
    "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>"
    "-DVERSION=${PROJECT_VERSION}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/package.cmake"
  VERBATIM
)
add_dependencies(nvda-addon espeak-ng data)
