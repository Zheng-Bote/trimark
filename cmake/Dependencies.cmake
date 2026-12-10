# SPDX-License-Identifier: Apache-2.0
#
# Third-party dependencies (ADR 0002, constitution strict rule 6):
#   1. Conan 2 first: packages arrive through conan_toolchain.cmake / CMakeDeps
#      and are found with find_package(... CONFIG).
#   2. Only if a library is not in ConanCenter: FetchContent at a pinned tag.
# Every new dependency needs an ADR.

include(FetchContent)

# --- cmark-gfm (BSD-2-Clause) ------------------------------------------------
# Not available in ConanCenter (checked 2026-12-10) -> FetchContent fallback.
# Exposes the alias target trimark::cmark_gfm (core + GFM extensions).
find_package(cmark-gfm CONFIG QUIET)
if(TARGET cmark-gfm::cmark-gfm AND TARGET cmark-gfm::cmark-gfm-extensions)
  message(STATUS "cmark-gfm: using installed package")
  add_library(trimark_cmark_gfm INTERFACE)
  target_link_libraries(trimark_cmark_gfm INTERFACE cmark-gfm::cmark-gfm-extensions
                                                    cmark-gfm::cmark-gfm)
else()
  message(STATUS "cmark-gfm: fetching 0.29.0.gfm.13 via FetchContent")
  set(CMARK_TESTS OFF CACHE BOOL "" FORCE)
  set(CMARK_SHARED OFF CACHE BOOL "" FORCE)
  set(CMARK_STATIC ON CACHE BOOL "" FORCE)
  # cmark-gfm still declares cmake_minimum_required(VERSION 3.0); CMake >= 4
  # refuses that without a policy floor.
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
  FetchContent_Declare(
    cmark_gfm
    GIT_REPOSITORY https://github.com/github/cmark-gfm.git
    GIT_TAG 0.29.0.gfm.13
    GIT_SHALLOW TRUE
    EXCLUDE_FROM_ALL SYSTEM)
  FetchContent_MakeAvailable(cmark_gfm)
  unset(CMAKE_POLICY_VERSION_MINIMUM)

  add_library(trimark_cmark_gfm INTERFACE)
  target_link_libraries(trimark_cmark_gfm INTERFACE libcmark-gfm-extensions_static
                                                    libcmark-gfm_static)
  target_compile_definitions(trimark_cmark_gfm INTERFACE CMARK_GFM_STATIC_DEFINE
                                                         CMARK_GFM_EXTENSIONS_STATIC_DEFINE)
  # Generated export/version headers live in the build tree.
  target_include_directories(
    trimark_cmark_gfm SYSTEM
    INTERFACE ${cmark_gfm_SOURCE_DIR}/src ${cmark_gfm_SOURCE_DIR}/extensions
              ${cmark_gfm_BINARY_DIR}/src ${cmark_gfm_BINARY_DIR}/extensions)
endif()
add_library(trimark::cmark_gfm ALIAS trimark_cmark_gfm)
