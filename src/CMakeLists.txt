# SPDX-License-Identifier: Apache-2.0
#
# Targets (constitution, Architecture rules 1-2; docs/notes/mvp-reader-architecture.md):
#   trimark_core       - static library, src/core; no Qt Widgets/WebEngine,
#                        unit-testable. Links cmark-gfm.
#   trimark_extensions - static library, src/extensions; uses only the
#                        extension interfaces in src/core/extensions.
#   trimark_widgets    - static library, src/widgets; depends on core only.
#   trimark_ui         - static library, src/ui; depends on widgets and core.
#   trimark_app        - static library, src/app; composition root.
#   TriMark            - the executable: main.cpp plus the libraries above.
# The layered static libraries keep the one-way dependencies visible to the
# linker and let the Qt Test suites link the GUI code without an executable.

# --- trimark_core -----------------------------------------------------------
qt_add_library(
  trimark_core STATIC
  core/TextCodec.cpp
  core/DocumentManager.cpp
  core/FileCreation.cpp
  core/FileIdentity.cpp
  core/FileTrash.cpp
  core/AutoSaveController.cpp
  core/ColourScheme.cpp
  core/PreviewUrl.cpp
  core/PathGuard.cpp
  core/ResourcePolicy.cpp
  core/LinkPolicy.cpp
  core/LocalUrlRewriter.cpp
  core/MarkdownRenderer.cpp
  core/RenderPipeline.cpp
  core/RenderScheduler.cpp
  core/ThemeManager.cpp
  core/LayoutState.cpp
  core/Outline.cpp
  core/SettingsManager.cpp
  core/BuildInfo.cpp
  core/UpdateInfo.cpp
  core/extensions/ExtensionRegistry.cpp)
target_include_directories(trimark_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
                           PRIVATE ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(
  trimark_core
  PUBLIC Qt6::Core Qt6::Gui Qt6::Concurrent
  PRIVATE trimark::cmark_gfm)
trimark_set_warnings(trimark_core)
set_target_properties(trimark_core PROPERTIES AUTOMOC ON)

# --- trimark_extensions -----------------------------------------------------
qt_add_library(trimark_extensions STATIC extensions/GithubThemeAssets.cpp
                                          extensions/FrontmatterExtension.cpp)
target_link_libraries(trimark_extensions PUBLIC trimark_core Qt6::Core Qt6::Gui)
trimark_set_warnings(trimark_extensions)
set_target_properties(trimark_extensions PROPERTIES AUTOMOC ON)

# The vendored GitHub Markdown CSS belongs to the extension that announces it.
qt_add_resources(
  trimark_extensions "trimark_extension_resources"
  PREFIX "/"
  BASE "${PROJECT_SOURCE_DIR}/resources"
  FILES "${PROJECT_SOURCE_DIR}/resources/css/github-markdown-light.css"
        "${PROJECT_SOURCE_DIR}/resources/css/github-markdown-dark.css"
        "${PROJECT_SOURCE_DIR}/resources/css/trimark-page-light.css"
        "${PROJECT_SOURCE_DIR}/resources/css/trimark-page-dark.css")

# --- trimark_widgets --------------------------------------------------------
qt_add_library(
  trimark_widgets STATIC
  widgets/ExplorerWidget.cpp
  widgets/MarkdownFileFilterProxy.cpp
  widgets/OutlineWidget.cpp
  widgets/PreviewBridge.cpp
  widgets/PreviewPage.cpp
  widgets/PreviewSchemeHandler.cpp
  widgets/PreviewWidget.cpp
  widgets/SidePanelWidget.cpp
  widgets/SourceEditorWidget.cpp)
target_include_directories(trimark_widgets PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Public headers expose QWidget/QTreeView/QPlainTextEdit, so Widgets is PUBLIC.
target_link_libraries(
  trimark_widgets
  PUBLIC trimark_core Qt6::Core Qt6::Gui Qt6::Widgets Qt6::WebEngineWidgets
  PRIVATE Qt6::WebChannel)
trimark_set_warnings(trimark_widgets)
set_target_properties(trimark_widgets PROPERTIES AUTOMOC ON)

# Preview shell, script and stylesheet, served by PreviewSchemeHandler.
qt_add_resources(
  trimark_widgets "trimark_resources"
  PREFIX "/"
  BASE "${PROJECT_SOURCE_DIR}/resources"
  FILES "${PROJECT_SOURCE_DIR}/resources/preview/shell.html"
        "${PROJECT_SOURCE_DIR}/resources/preview/preview.js"
        "${PROJECT_SOURCE_DIR}/resources/preview/preview.css")

# --- trimark_ui -------------------------------------------------------------
qt_add_library(
  trimark_ui STATIC
  ui/ApplicationAppearance.cpp
  ui/MainWindow.cpp
  ui/LayoutManager.cpp
  ui/PreferencesDialog.cpp
  ui/AboutDialog.cpp
  ui/IconProvider.cpp
  ui/UiResources.cpp)
target_include_directories(trimark_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# MainWindow.hpp uses QMainWindow and core types in its public interface. Svg is
# used only by IconProvider.cpp, so it stays PRIVATE.
target_link_libraries(trimark_ui PUBLIC trimark_widgets trimark_core
                                    Qt6::Core Qt6::Gui Qt6::Widgets
                                    PRIVATE Qt6::Svg)
trimark_set_warnings(trimark_ui)
set_target_properties(trimark_ui PROPERTIES AUTOMOC ON)

# Own toolbar icons, the application icon sizes and the third-party notices
# shown in the About dialog.
qt_add_resources(
  trimark_ui "trimark_ui_resources"
  PREFIX "/"
  BASE "${PROJECT_SOURCE_DIR}/resources"
  FILES "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-16.png"
        "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-32.png"
        "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-48.png"
        "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-64.png"
        "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-128.png"
        "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-256.png"
        "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark-512.png"
        "${PROJECT_SOURCE_DIR}/resources/icons/new-file.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/open-folder.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/panel-explorer.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/panel-preview.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/panel-source.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/layout-two.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/toggle-explorer.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/full-width.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/layout-three.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/swap.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/reload.svg"
        "${PROJECT_SOURCE_DIR}/resources/icons/settings.svg"
        "${PROJECT_SOURCE_DIR}/resources/licenses/THIRD_PARTY_NOTICES.md")

# --- trimark_app ------------------------------------------------------------
qt_add_library(trimark_app STATIC app/Application.cpp app/OpenRequest.cpp
                                   app/SingleInstance.cpp
                                   app/UpdateChecker.cpp)
target_include_directories(trimark_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(trimark_app
                      PUBLIC trimark_ui trimark_widgets trimark_extensions trimark_core
                             Qt6::Core Qt6::Gui
                      PRIVATE Qt6::Widgets Qt6::Network)
trimark_set_warnings(trimark_app)
set_target_properties(trimark_app PROPERTIES AUTOMOC ON)

# --- TriMark executable -----------------------------------------------------
# Application icon (feature app-icon): the committed files under
# resources/app-icon are generated by tools/render-app-icon.sh. macOS copies the
# .icns into Contents/Resources and names it in Info.plist; Windows compiles the
# .rc, which embeds the .ico into the executable.
set(trimark_app_icon_sources)
if(APPLE)
  set(trimark_app_icon_sources "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark.icns")
  set_source_files_properties(
    "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark.icns"
    PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
endif()
if(WIN32)
  list(APPEND trimark_app_icon_sources
       "${PROJECT_SOURCE_DIR}/resources/app-icon/trimark.rc")
endif()

qt_add_executable(${PROJECT_NAME} MACOSX_BUNDLE WIN32 main.cpp
                  ${trimark_app_icon_sources})

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
                                                   ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(
  ${PROJECT_NAME}
  PRIVATE Qt6::Widgets
          Qt6::WebEngineCore
          trimark_app)
trimark_set_warnings(${PROJECT_NAME})

set_target_properties(
  ${PROJECT_NAME}
  PROPERTIES MACOSX_BUNDLE_BUNDLE_NAME "${PROG_LONGNAME}"
             MACOSX_BUNDLE_GUI_IDENTIFIER "${PROG_ORGANIZATION_DOMAIN}.trimark"
             MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
             MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
if(APPLE)
  # Own Info.plist template (feature open-with): Qt's default keys plus the
  # Markdown document type, so Finder offers TriMark under "Open With".
  set_target_properties(
    ${PROJECT_NAME}
    PROPERTIES MACOSX_BUNDLE_ICON_FILE trimark.icns
               MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/resources/macos/Info.plist.in")
endif()

# lupdate sees every tr() in the executable and all libraries. The .qm files
# are embedded into trimark_app so tests that link the composition root can
# install the same translators as the application.
qt_add_translations(trimark_app TS_FILE_DIR ${PROJECT_SOURCE_DIR}/i18n
                    TS_FILE_BASE trimark SOURCE_TARGETS ${PROJECT_NAME} trimark_core
                    trimark_extensions trimark_widgets trimark_ui trimark_app)
