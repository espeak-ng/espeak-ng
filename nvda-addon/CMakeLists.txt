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

if(ENABLE_TESTS)
  find_package(Python3 3.10 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
    set(test_driver "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_driver.py" "${output}/stage")
    add_test(NAME nvda-package COMMAND "${Python3_EXECUTABLE}" -B
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_package.py" "${output}")
    add_test(NAME nvda-driver COMMAND ${test_driver} DriverTests)
    if(NOT CMAKE_CROSSCOMPILING)
      add_test(NAME nvda-engine COMMAND ${test_driver} EngineTests)
      set_tests_properties(nvda-engine PROPERTIES TIMEOUT 30)
    endif()
  else()
    message(STATUS "Python 3.10+ not found, skipping NVDA tests")
  endif()
endif()
