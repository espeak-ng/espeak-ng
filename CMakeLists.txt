cmake_minimum_required(VERSION 3.8...3.10)

project(espeak-ng
  VERSION 1.53.0
  DESCRIPTION "open source speech synthesizer that supports more than hundred languages and accents"
  HOMEPAGE_URL "https://github.com/espeak-ng/espeak-ng"
)

option(BUILD_NVDA_ADDON "Build the eSpeak NG Development add-on for NVDA" OFF)
option(BUILD_SHARED_LIBS "Build shared libraries" ${BUILD_NVDA_ADDON})
option(COMPILE_INTONATIONS "Intonation compilation" ON)
option(ENABLE_TESTS "Enable tests" ON)
option(WITH_COVERAGE "Enable clang source-based coverage instrumentation" OFF)
option(WITH_FUZZER "Build libFuzzer targets (requires Clang)" OFF)

include(CTest)

if (WITH_COVERAGE OR WITH_FUZZER)
  if (NOT CMAKE_C_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "WITH_COVERAGE and WITH_FUZZER require Clang")
  endif()
endif()

if (WITH_COVERAGE)
  add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fprofile-instr-generate -fcoverage-mapping")
  set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -fprofile-instr-generate -fcoverage-mapping")
endif()

include(GNUInstallDirs)
if(BUILD_NVDA_ADDON)
  if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT BUILD_SHARED_LIBS
      OR CMAKE_GENERATOR_PLATFORM MATCHES "[Aa][Rr][Mm]"
      OR (CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$" AND NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64"))
    message(FATAL_ERROR "The NVDA add-on requires an x64 Windows DLL build")
  endif()
  include(cmake/sonic.cmake)
endif()
include(cmake/deps.cmake)
include(cmake/config.cmake)
if(BUILD_NVDA_ADDON)
  # NVDA provides audio playback and queues synchronous synthesis itself.
  set(USE_ASYNC OFF)
  set(USE_LIBPCAUDIO OFF)
  set(USE_MBROLA OFF)
  set(USE_LIBSONIC ON)
endif()
add_subdirectory(src)

if (COMPILE_INTONATIONS)
  if (CMAKE_CROSSCOMPILING)
    find_program(NATIVEBUILD NAMES espeak-ng PATHS ${NativeBuild_DIR} NO_DEFAULT_PATH)
    if(NATIVEBUILD)
      message(STATUS "Native build of espeak-ng is located at: ${NATIVEBUILD}")
      include(cmake/data.cmake)
    else()
      message(STATUS "Not building intonations as the build is a cross compile.")
      message(STATUS "Call CMake with the location of the native build of espeak-ng")
      message(STATUS "  e.g. -DNativeBuild=~/src/build-native")
      message(STATUS "to build the intonations.")
    endif()
  else()
    include(cmake/data.cmake)
  endif()
endif()
include(cmake/docs.cmake)

include(cmake/package.cmake)
include(CPack)

if(ENABLE_TESTS AND NOT CMAKE_CROSSCOMPILING)
  add_subdirectory(tests)
endif()

if(BUILD_NVDA_ADDON)
  add_subdirectory(nvda-addon)
endif()

message(STATUS "Configuration:")
message(STATUS "  shared: ${BUILD_SHARED_LIBS}")
message(STATUS "  mbrola: ${USE_MBROLA} (${MBROLA_BIN})")
message(STATUS "  libsonic: ${USE_LIBSONIC} (${SONIC_LIB} ${SONIC_INC})")
message(STATUS "  libsndfile: ${USE_LIBSNDFILE} (${SNDFILE_LIB} ${SAMPLERATE_LIB})")
message(STATUS "  libpcaudio: ${USE_LIBPCAUDIO} (${PCAUDIO_LIB} ${PCAUDIO_INC})")
message(STATUS "  klatt: ${USE_KLATT}")
message(STATUS "  speech-player: ${USE_SPEECHPLAYER}")
message(STATUS "  async: ${USE_ASYNC}")
message(STATUS "  excess floating point precision: ${ESPEAK_EXCESS_FP_PRECISION} (1 skips the WAV hash tests)")

install(
  DIRECTORY vim/ftdetect vim/syntax DESTINATION share/vim/vimfiles
)
