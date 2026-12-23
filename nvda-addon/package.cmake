if(NOT OUTPUT OR NOT DLL OR NOT DATA OR NOT VERSION)
  message(FATAL_ERROR "Build the nvda-addon target to supply the package inputs")
endif()
set(source "${CMAKE_CURRENT_LIST_DIR}")
set(stage "${OUTPUT}/stage")
set(driver "${stage}/synthDrivers/espeakNGDev")
set(revision local)
if(EXISTS "${source}/../.git")
  execute_process(COMMAND git describe --always --dirty --exclude=* --abbrev=8
    WORKING_DIRECTORY "${source}" OUTPUT_VARIABLE git_version
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(git_version)
    set(revision "${git_version}")
  endif()
endif()
set(addon_version "${VERSION}-dev.${revision}")
set(bundle "${OUTPUT}/espeakNGDev-${addon_version}.nvda-addon")

file(REMOVE_RECURSE "${stage}")
configure_file("${source}/manifest.ini.in" "${stage}/manifest.ini" @ONLY)
file(COPY "${source}/addon/doc" "${source}/../COPYING" "${source}/../COPYING.APACHE"
  "${source}/../COPYING.BSD2" "${source}/../COPYING.UCD" DESTINATION "${stage}")
  file(COPY "${source}/addon/locale" DESTINATION "${stage}")
file(COPY "${source}/addon/synthDrivers" DESTINATION "${stage}"
  FILES_MATCHING PATTERN "*.py" PATTERN "__pycache__" EXCLUDE)
configure_file("${DLL}" "${driver}/espeak-ng-dev.dll" COPYONLY)
# Only include runtime files. Read the uncompiled trees from the checkout
# so deleted variants cannot linger in a package from an incremental build.
file(GLOB dictionaries "${DATA}/*_dict")
set(runtime "${driver}/espeak-ng-data")
file(COPY ${dictionaries} "${DATA}/phondata" "${DATA}/phonindex" "${DATA}/phontab"
  "${DATA}/intonations" "${source}/../espeak-ng-data/lang" DESTINATION "${runtime}")
file(COPY "${source}/../espeak-ng-data/voices/!v" DESTINATION "${runtime}/voices")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cf "${bundle}" --format=zip
    manifest.ini doc locale synthDrivers COPYING COPYING.APACHE COPYING.BSD2 COPYING.UCD
  WORKING_DIRECTORY "${stage}" RESULT_VARIABLE status)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "Failed to create ${bundle}")
endif()
message(STATUS "Created ${bundle}")
