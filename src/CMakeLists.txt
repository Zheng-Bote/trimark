# SPDX-License-Identifier: Apache-2.0
#
# Targets (constitution, Architecture rules 1-2; docs/notes/mvp-reader-architecture.md):
#   trimark_core       - static library, src/core; no Qt Widgets/WebEngine,
#                        unit-testable. Links cmark-gfm.
#   trimark_extensions - static library, src/extensions; uses only the
#                        extension interfaces in src/core/extensions.
#   TriMark            - the application: src/app, src/ui, src/widgets, main.cpp.

# --- trimark_core -----------------------------------------------------------
qt_add_library(
  trimark_core STATIC
  core/TextCodec.cpp
  core/DocumentManager.cpp
  core/PreviewUrl.cpp
  core/PathGuard.cpp
  core/ResourcePolicy.cpp
  core/LinkPolicy.cpp
  core/LocalUrlRewriter.cpp
  core/MarkdownRenderer.cpp
  core/RenderPipeline.cpp
  core/RenderScheduler.cpp
  core/extensions/ExtensionRegistry.cpp)
target_include_directories(trimark_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(
  trimark_core
  PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent
  PRIVATE trimark::cmark_gfm)
trimark_set_warnings(trimark_core)
set_target_properties(trimark_core PROPERTIES AUTOMOC ON)

# --- trimark_extensions -----------------------------------------------------
qt_add_library(trimark_extensions STATIC extensions/Placeholder.cpp)
target_link_libraries(trimark_extensions PUBLIC trimark_core Qt6::Core Qt6::Gui)
trimark_set_warnings(trimark_extensions)
set_target_properties(trimark_extensions PROPERTIES AUTOMOC ON)

# --- TriMark executable -----------------------------------------------------
qt_add_executable(${PROJECT_NAME} MACOSX_BUNDLE WIN32 main.cpp)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
                                                   ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(
  ${PROJECT_NAME}
  PRIVATE Qt6::Widgets
          Qt6::Svg
          Qt6::Concurrent
          Qt6::WebEngineWidgets
          Qt6::WebChannel
          trimark::cmark_gfm
          trimark_core
          trimark_extensions)
trimark_set_warnings(${PROJECT_NAME})

set_target_properties(
  ${PROJECT_NAME}
  PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "${PROG_LONGNAME}"
             MACOSX_BUNDLE_GUI_IDENTIFIER "${PROG_ORGANIZATION_DOMAIN}.trimark"
             MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
             MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")

# lupdate sees every tr() in the executable and both libraries.
qt_add_translations(${PROJECT_NAME} TS_FILE_DIR ${PROJECT_SOURCE_DIR}/i18n
                    TS_FILE_BASE trimark SOURCE_TARGETS ${PROJECT_NAME} trimark_core
                    trimark_extensions)
