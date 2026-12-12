# SPDX-License-Identifier: Apache-2.0
#
# Windows installer (ADR 0006): writes <build>/packaging/trimark.iss from the
# template on every platform (so the tests can check it), and on Windows adds
# the target `windows-installer`:
#
#   cmake --build <build> --config Release --target windows-installer
#
# It installs TriMark.exe into <build>/installer-stage/bin, runs windeployqt on
# it and compiles the installer with Inno Setup 6 (ISCC.exe) into <build>/dist.

set(TRIMARK_INSTALLER_APP_NAME
    "TriMark Markdown Viewer and Editor"
    CACHE STRING "Application name shown by the Windows installer")
set(TRIMARK_INSTALLER_PUBLISHER
    "${PROG_ORGANIZATION_NAME}"
    CACHE STRING "Publisher shown by the Windows installer")
set(TRIMARK_INSTALLER_URL
    "${PROJECT_HOMEPAGE_URL}"
    CACHE STRING "Project URL shown by the Windows installer")

set(TRIMARK_INSTALLER_STAGE_DIR "${PROJECT_BINARY_DIR}/installer-stage")
set(TRIMARK_INSTALLER_OUTPUT_DIR "${PROJECT_BINARY_DIR}/dist")
set(TRIMARK_INSTALLER_SCRIPT "${PROJECT_BINARY_DIR}/packaging/trimark.iss")

# The install rule puts the executable into <prefix>/bin.
cmake_path(NATIVE_PATH TRIMARK_INSTALLER_STAGE_DIR NORMALIZE _stage)
if(WIN32)
  set(TRIMARK_INSTALLER_STAGE_DIR_NATIVE "${_stage}\\${CMAKE_INSTALL_BINDIR}")
else()
  set(TRIMARK_INSTALLER_STAGE_DIR_NATIVE "${_stage}/${CMAKE_INSTALL_BINDIR}")
endif()
cmake_path(NATIVE_PATH PROJECT_SOURCE_DIR NORMALIZE TRIMARK_INSTALLER_SOURCE_DIR_NATIVE)
cmake_path(NATIVE_PATH TRIMARK_INSTALLER_OUTPUT_DIR NORMALIZE
           TRIMARK_INSTALLER_OUTPUT_DIR_NATIVE)
# NORMALIZE keeps a trailing separator of a folder; Inno joins with "\".
foreach(_var TRIMARK_INSTALLER_SOURCE_DIR_NATIVE TRIMARK_INSTALLER_OUTPUT_DIR_NATIVE)
  string(REGEX REPLACE "[/\\\\]$" "" ${_var} "${${_var}}")
endforeach()

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/trimark.iss.in" "${TRIMARK_INSTALLER_SCRIPT}"
               @ONLY NEWLINE_STYLE CRLF)

if(NOT WIN32)
  return()
endif()

find_program(
  TRIMARK_ISCC
  NAMES ISCC iscc
  PATHS "$ENV{ProgramFiles\(x86\)}/Inno Setup 6" "$ENV{ProgramFiles}/Inno Setup 6"
        "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6"
  DOC "Inno Setup 6 command-line compiler (ISCC.exe)")

if(TARGET Qt6::windeployqt)
  set(_windeployqt "$<TARGET_FILE:Qt6::windeployqt>")
else()
  find_program(
    TRIMARK_WINDEPLOYQT
    NAMES windeployqt windeployqt6
    HINTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" "${Qt6_DIR}/../../../bin"
    DOC "Qt deployment tool for Windows")
  set(_windeployqt "${TRIMARK_WINDEPLOYQT}")
endif()

if(TRIMARK_ISCC)
  set(_compile_installer
      COMMAND "${TRIMARK_ISCC}" /Q "${TRIMARK_INSTALLER_SCRIPT}"
      COMMAND "${CMAKE_COMMAND}" -E echo
              "Installer written to ${TRIMARK_INSTALLER_OUTPUT_DIR}")
else()
  set(_compile_installer
      COMMAND "${CMAKE_COMMAND}" -E echo
              "Inno Setup 6 (ISCC.exe) not found: install it or pass -DTRIMARK_ISCC=<path>. The script is ${TRIMARK_INSTALLER_SCRIPT}."
      COMMAND "${CMAKE_COMMAND}" -E false)
endif()

add_custom_target(
  windows-installer
  COMMAND "${CMAKE_COMMAND}" -E rm -rf "${TRIMARK_INSTALLER_STAGE_DIR}"
  COMMAND "${CMAKE_COMMAND}" --install "${PROJECT_BINARY_DIR}" --config $<CONFIG>
          --prefix "${TRIMARK_INSTALLER_STAGE_DIR}"
  COMMAND "${_windeployqt}" --release
          "${TRIMARK_INSTALLER_STAGE_DIR}/${CMAKE_INSTALL_BINDIR}/${PROJECT_NAME}.exe"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${TRIMARK_INSTALLER_OUTPUT_DIR}"
  ${_compile_installer}
  DEPENDS ${PROJECT_NAME}
  COMMENT "Building the Windows installer of ${PROJECT_NAME} ${PROJECT_VERSION}"
  VERBATIM)
