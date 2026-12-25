# SPDX-License-Identifier: Apache-2.0
#
# TriMark — root build file.
#
# Configure & build (Qt from the Qt installer or the system, see ADR 0002):
#   conan install . --output-folder=build --build=missing -s compiler.cppstd=23   # optional, once Conan deps exist
#   cmake -S . -B build -DCMAKE_PREFIX_PATH=~/Qt/6.12.1/macos \
#         [-DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake]
#   cmake --build build -j
#   ctest --test-dir build            # with -DBUILD_TESTING=ON

cmake_minimum_required(VERSION 3.28)

project(
  TriMark
  VERSION 0.5.1
  DESCRIPTION "Markdown reader and editor: Explorer | Preview | Source"
  HOMEPAGE_URL "https://github.com/Zheng-Bote/trimark"
  LANGUAGES C CXX) # C: cmark-gfm is written in C

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(TRIMARK_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
include(CTest) # provides BUILD_TESTING (default ON)

# --- Qt (never via Conan, ADR 0002; minimum version: ADR 0008) ---
find_package(
  Qt6 6.12 REQUIRED
  COMPONENTS Core
             Gui
             Widgets
             Svg
             Concurrent
             Network
             WebEngineWidgets
             WebChannel
             LinguistTools)
qt_standard_project_setup(REQUIRES 6.12 I18N_TRANSLATED_LANGUAGES de en)
set(CMAKE_AUTORCC ON)

# --- Third-party: Conan first, FetchContent fallback (constitution, rule 6) ---
include(cmake/Dependencies.cmake)

# --- Project metadata for the generated config header ---
set(EXECUTABLE_NAME "${PROJECT_NAME}")
set(PROG_LONGNAME "TriMark")
set(PROG_CREATED "2026")
set(PROG_AUTHOR "ZHENG Bote")
set(PROG_ORGANIZATION_NAME "ZHENG Robert")
set(PROG_ORGANIZATION_DOMAIN "net.hase-zheng")
set(CMAKE_QTV "${Qt6_VERSION}")
add_subdirectory(configure)

# --- Common compile options, applied per target via trimark_set_warnings() ---
function(trimark_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
    if(TRIMARK_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic
                                             -Wconversion -Wshadow)
    if(TRIMARK_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
  target_compile_definitions(${target} PRIVATE QT_NO_KEYWORDS
                                               QT_NO_CAST_FROM_ASCII)
endfunction()

add_subdirectory(src)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

# --- Installation & packaging ---
include(GNUInstallDirs)
install(
  TARGETS ${PROJECT_NAME}
  BUNDLE DESTINATION .
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(APPLE)
  set(CPACK_GENERATOR "DragNDrop")
  set(CPACK_DMG_FORMAT "UDBZ")
  set(CPACK_DMG_VOLUME_NAME "${PROG_LONGNAME}")
endif()
set(CPACK_PACKAGE_VENDOR "${PROG_ORGANIZATION_NAME}")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
include(CPack)

# Windows installer script and target (ADR 0006).
add_subdirectory(packaging/windows)

message(STATUS "TriMark ${PROJECT_VERSION}: Qt ${Qt6_VERSION}, C++${CMAKE_CXX_STANDARD}")
