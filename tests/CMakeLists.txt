include(CTest)

list(APPEND _binary_tests)

macro(compiled_test _test_name)
  add_executable(test_${_test_name}
    $<TARGET_OBJECTS:espeak-ng>
    ${_test_name}.c
  )
  target_link_libraries(test_${_test_name} PRIVATE
    $<TARGET_PROPERTY:espeak-ng,LINK_LIBRARIES>
  )
  target_compile_definitions(test_${_test_name} PRIVATE LIBESPEAK_NG_EXPORT=1)
  target_include_directories(
    test_${_test_name} PRIVATE
    $<TARGET_PROPERTY:espeak-ng,SOURCE_DIR>
    $<TARGET_PROPERTY:espeak-ng,SOURCE_DIR>/include/compat
    $<TARGET_PROPERTY:espeak-ng,INTERFACE_INCLUDE_DIRECTORIES>
    $<TARGET_PROPERTY:espeak-ng-config,INTERFACE_INCLUDE_DIRECTORIES>
  )
  if (MINGW)
    target_link_options(test_${_test_name} PUBLIC "-static" "-static-libstdc++")
  endif()
  add_dependencies(test_${_test_name} data)
  add_test(
    NAME ${_test_name}
    COMMAND ${ESPEAK_RUN_ENV} $<TARGET_FILE:test_${_test_name}>
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/..
  )
  list(APPEND _binary_tests test_${_test_name})
endmacro(compiled_test)

find_program(SHELL bash)

macro(shell_test _test_name)
  add_test(
    NAME ${_test_name}
    COMMAND ${ESPEAK_RUN_ENV} ESPEAK_BIN=$<TARGET_FILE:espeak-ng-bin> ESPEAK_EXCESS_FP_PRECISION=${ESPEAK_EXCESS_FP_PRECISION} ${SHELL} ${CMAKE_CURRENT_SOURCE_DIR}/${_test_name}.test
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/..
  )
  # tests/common exits with 77 when a check cannot run on this target.
  set_tests_properties(${_test_name} PROPERTIES SKIP_RETURN_CODE 77)
endmacro(shell_test)

compiled_test(api)
compiled_test(belarusian_vowels)
compiled_test(common_bounds)
compiled_test(core_bounds)
compiled_test(decode_phonemes_bounds)
compiled_test(dictionary_bounds)
compiled_test(encoding)
if (USE_ASYNC)
  compiled_test(espeak_command_bounds)
endif()
compiled_test(ieee80)
compiled_test(langopts_numbers_hang)
compiled_test(lookup_bounds)
compiled_test(mongolian_audio_validation)
compiled_test(mongolian_consonant_audio)
compiled_test(mongolian_deterministic_output)
compiled_test(mongolian_prosody_audio)
compiled_test(mongolian_vowel_audio)
if (UNIX)
  # fork, clock_gettime and getrusage
  compiled_test(mongolian_fuzz)
  compiled_test(mongolian_performance)
endif()
compiled_test(output_pho_symbol)
compiled_test(readclause)
compiled_test(soundicon_bounds)
compiled_test(voice_by_file)
compiled_test(voice_variant_only)
compiled_test(voice_params_bounds)
compiled_test(voices_bounds)
compiled_test(wavegen_peaks_bounds)

if (SHELL AND UNIX)

shell_test(bom)
shell_test(non-executable-files-with-executable-bit)

shell_test(cmd_options)
shell_test(truncated-data)
shell_test(cli-exit-codes)
shell_test(dictionary)
shell_test(dictionary-compile)
shell_test(language-numbers-cardinal)
shell_test(language-numbers-ordinal)
shell_test(language-phonemes)
shell_test(language-pronunciation)
shell_test(language-replace)
shell_test(ssml)
shell_test(translate)
set_tests_properties(translate PROPERTIES ENVIRONMENT "ESPEAK_USE_EMOJI=$<BOOL:${USE_EMOJI}>")
shell_test(variants)
shell_test(voices)
shell_test(crash)
shell_test(mongolian-dictionary-regression)
shell_test(mongolian-g2p-regression)
shell_test(mongolian-integration)
shell_test(mongolian-minimal-pairs)
shell_test(mongolian-morphology)
shell_test(mongolian-phoneme-context)
shell_test(mongolian-phoneme-inventory)
shell_test(mongolian-prosody)
shell_test(mongolian-text-normalization)
shell_test(mongolian-vowel-harmony)
shell_test(mongolian-wav-container)

# shell_test(windows-data)
# shell_test(windows-installer)

if (USE_KLATT)
  shell_test(klatt)
endif()
if (USE_MBROLA)
  shell_test(mbrola)
endif()

endif()

add_custom_target(tests DEPENDS ${_binary_tests})

if (WITH_FUZZER AND UNIX)
  add_executable(synth_fuzzer fuzzing/synth_fuzzer.c)
  target_link_libraries(synth_fuzzer PRIVATE
    espeak-ng
    espeak-ng-config
    espeak-include
  )
  target_include_directories(
    synth_fuzzer PRIVATE
    $<TARGET_PROPERTY:espeak-ng,SOURCE_DIR>
    $<TARGET_PROPERTY:espeak-ng,SOURCE_DIR>/include/compat
    $<TARGET_PROPERTY:espeak-ng,INTERFACE_INCLUDE_DIRECTORIES>
    $<TARGET_PROPERTY:espeak-ng-config,INTERFACE_INCLUDE_DIRECTORIES>
  )
  target_compile_definitions(synth_fuzzer PRIVATE LIBESPEAK_NG_EXPORT=1)
  target_compile_definitions(synth_fuzzer PRIVATE PATH_ESPEAK_DATA="${CMAKE_BINARY_DIR}/espeak-ng-data")
  target_compile_options(synth_fuzzer PRIVATE "-fsanitize=fuzzer" "-fno-omit-frame-pointer")
  set_property(TARGET synth_fuzzer APPEND_STRING PROPERTY LINK_FLAGS " -fsanitize=fuzzer")
  add_dependencies(synth_fuzzer data)

  add_executable(dict_fuzzer dict-fuzzer.c)
  target_link_libraries(dict_fuzzer PRIVATE
    espeak-ng
    espeak-ng-config
    espeak-include
  )
  target_include_directories(
    dict_fuzzer PRIVATE
    $<TARGET_PROPERTY:espeak-ng,SOURCE_DIR>
    $<TARGET_PROPERTY:espeak-ng,SOURCE_DIR>/include/compat
    $<TARGET_PROPERTY:espeak-ng,INTERFACE_INCLUDE_DIRECTORIES>
    $<TARGET_PROPERTY:espeak-ng-config,INTERFACE_INCLUDE_DIRECTORIES>
  )
  target_compile_definitions(dict_fuzzer PRIVATE LIBESPEAK_NG_EXPORT=1)
  target_compile_options(dict_fuzzer PRIVATE "-fsanitize=fuzzer" "-fno-omit-frame-pointer")
  set_property(TARGET dict_fuzzer APPEND_STRING PROPERTY LINK_FLAGS " -fsanitize=fuzzer")
  add_dependencies(dict_fuzzer data)
endif()
