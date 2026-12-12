# SPDX-License-Identifier: Apache-2.0
#
# Steps of the target `windows-installer` (ADR 0006), run with `cmake -P`:
#   1. refuse any configuration but Release (windeployqt deploys release DLLs),
#   2. refuse a missing windeployqt or ISCC.exe with a message,
#   3. install TriMark.exe into a fresh staging folder,
#   4. deploy the Qt runtime next to it with windeployqt --release,
#   5. compile the installer with ISCC into the output folder.
#
# Variables (all required): CONFIG, BUILD_DIR, STAGE_DIR, EXE, WINDEPLOYQT,
# ISCC, SCRIPT, OUTPUT_DIR.

foreach(_var CONFIG BUILD_DIR STAGE_DIR EXE SCRIPT OUTPUT_DIR)
  if(NOT DEFINED ${_var} OR "${${_var}}" STREQUAL "")
    message(FATAL_ERROR "BuildInstaller.cmake: ${_var} is not set")
  endif()
endforeach()

if(NOT CONFIG STREQUAL "Release")
  message(FATAL_ERROR
    "The Windows installer is built from the Release configuration only, not '${CONFIG}'. "
    "Run: cmake --build <build> --config Release --target windows-installer")
endif()
if(NOT WINDEPLOYQT OR NOT EXISTS "${WINDEPLOYQT}")
  message(FATAL_ERROR
    "windeployqt not found: configure with -DCMAKE_PREFIX_PATH=<Qt>/msvc2022_64 "
    "or pass -DTRIMARK_WINDEPLOYQT=<path>.")
endif()
if(NOT ISCC OR NOT EXISTS "${ISCC}")
  message(FATAL_ERROR
    "Inno Setup 6.3 or later (ISCC.exe) not found: install it or pass -DTRIMARK_ISCC=<path>. "
    "The generated script is ${SCRIPT}.")
endif()

function(run_step)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE _result)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "Step failed (${_result}): ${ARGN}")
  endif()
endfunction()

file(REMOVE_RECURSE "${STAGE_DIR}")
run_step("${CMAKE_COMMAND}" --install "${BUILD_DIR}" --config Release --prefix "${STAGE_DIR}")
if(NOT EXISTS "${EXE}")
  message(FATAL_ERROR "The install step did not produce ${EXE}")
endif()
run_step("${WINDEPLOYQT}" --release "${EXE}")
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
run_step("${ISCC}" /Q "${SCRIPT}")
message(STATUS "Installer written to ${OUTPUT_DIR}")
