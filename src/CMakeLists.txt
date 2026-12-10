# SPDX-License-Identifier: Apache-2.0
#
# Targets (constitution, Architecture rules 1-2; Tech Spec mvp-reader):
#   trimark_core       - static library, src/core; no Qt Widgets/WebEngine,
#                        unit-testable. Added with the first core sources.
#   trimark_extensions - static library, src/extensions; uses only the
#                        extension interfaces in src/core/extensions.
#   TriMark            - the application: src/app, src/ui, src/widgets, main.cpp.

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
          trimark::cmark_gfm)
trimark_set_warnings(${PROJECT_NAME})

set_target_properties(
  ${PROJECT_NAME}
  PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "${PROG_LONGNAME}"
             MACOSX_BUNDLE_GUI_IDENTIFIER "${PROG_ORGANIZATION_DOMAIN}.trimark"
             MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
             MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")

# Once trimark_core / trimark_extensions exist, add: SOURCE_TARGETS ${PROJECT_NAME} trimark_core trimark_extensions

qt_add_translations(${PROJECT_NAME} TS_FILE_DIR ${PROJECT_SOURCE_DIR}/i18n
                    TS_FILE_BASE trimark)
