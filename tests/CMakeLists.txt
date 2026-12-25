# SPDX-License-Identifier: Apache-2.0
#
# Qt Test suites, one executable per test file (tst_<name>.cpp), registered
# with CTest. Every test names its acceptance criterion in the line above it:
#   // <feature-slug> AC-<n>: <what the test checks>
find_package(Qt6 REQUIRED COMPONENTS Test)

# Every suite reports to the console and to a file: on the Windows CI runner the
# console output of Qt Test does not reach CTest. CI prints and uploads the files.
set(TRIMARK_TEST_LOG_DIR "${PROJECT_BINARY_DIR}/Testing/Temporary/qt")
file(MAKE_DIRECTORY "${TRIMARK_TEST_LOG_DIR}")

function(trimark_register_qt_test test_name)
  add_test(NAME ${test_name}
           COMMAND ${test_name} -o "${TRIMARK_TEST_LOG_DIR}/${test_name}.txt,txt" -o "-,txt")
endfunction()

function(trimark_add_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_core Qt6::Test)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  trimark_register_qt_test(${test_name})
  set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

function(trimark_add_extension_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_extensions Qt6::Test)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  trimark_register_qt_test(${test_name})
  set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

function(trimark_add_widget_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_widgets Qt6::Test Qt6::Widgets)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  trimark_register_qt_test(${test_name})
  set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

function(trimark_add_ui_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_ui Qt6::Test Qt6::Widgets)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  trimark_register_qt_test(${test_name})
  set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

# WebEngine tests run headless: offscreen platform plus Chromium headless flags.
function(trimark_add_webengine_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_app trimark_ui trimark_widgets
                                            Qt6::Test Qt6::Widgets Qt6::WebEngineWidgets)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  trimark_register_qt_test(${test_name})
  set_tests_properties(
    ${test_name}
    PROPERTIES ENVIRONMENT
               "QT_QPA_PLATFORM=offscreen;QTWEBENGINE_CHROMIUM_FLAGS=--headless --disable-gpu --no-sandbox")
endfunction()

# Tests of the composition root: link trimark_app for the embedded translators
# (and with it the widgets/WebEngine libraries).
function(trimark_add_app_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_app Qt6::Test Qt6::Widgets)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  trimark_register_qt_test(${test_name})
  set_tests_properties(
    ${test_name}
    PROPERTIES ENVIRONMENT
               "QT_QPA_PLATFORM=offscreen;QTWEBENGINE_CHROMIUM_FLAGS=--headless --disable-gpu --no-sandbox")
endfunction()

trimark_add_test(tst_colourscheme)
trimark_add_test(tst_textcodec)
trimark_add_test(tst_documentmanager)
trimark_add_test(tst_filecreation)
trimark_add_test(tst_fileidentity)
trimark_add_test(tst_filetrash)
trimark_add_test(tst_autosavecontroller)
trimark_add_test(tst_markdownrenderer)
trimark_add_test(tst_localurlrewriter)
trimark_add_test(tst_resourcepolicy)
trimark_add_test(tst_linkpolicy)
trimark_add_test(tst_renderscheduler)
trimark_add_test(tst_extensionregistry)
trimark_add_test(tst_thememanager)
trimark_add_test(tst_layoutstate)
trimark_add_test(tst_settingsmanager)
trimark_add_test(tst_updateinfo)

trimark_add_extension_test(tst_frontmatter)
trimark_add_extension_test(tst_outline)

trimark_add_widget_test(tst_markdownfilefilterproxy)
trimark_add_widget_test(tst_explorerwidget)
trimark_add_widget_test(tst_sourceeditorwidget)
trimark_add_widget_test(tst_outlinewidget)
trimark_add_widget_test(tst_previewschemehandler)

trimark_add_ui_test(tst_layoutmanager)
trimark_add_ui_test(tst_applicationappearance)
trimark_add_ui_test(tst_preferencesdialog)
trimark_add_ui_test(tst_iconprovider)
# The app-icon tests read the committed master and .ico from the source tree
# (the PNG sizes come from the resources) and, on macOS, the built bundle.
target_compile_definitions(
  tst_iconprovider
  PRIVATE TRIMARK_APP_ICON_DIR="${PROJECT_SOURCE_DIR}/resources/app-icon")
if(APPLE)
  target_compile_definitions(
    tst_iconprovider
    PRIVATE TRIMARK_BUNDLE_CONTENT_DIR="$<TARGET_BUNDLE_CONTENT_DIR:TriMark>")
endif()

trimark_add_webengine_test(tst_previewpage)
trimark_add_webengine_test(tst_previewwidget)
trimark_add_webengine_test(tst_mainwindow)

trimark_add_app_test(tst_translations)

# Feature open-with: command-line paths, the message and the single-instance
# channel (Qt Network, ADR 0005).
trimark_add_app_test(tst_openrequest)
trimark_add_app_test(tst_singleinstance)
trimark_add_app_test(tst_updatechecker)
target_link_libraries(tst_updatechecker PRIVATE Qt6::Network)
target_link_libraries(tst_singleinstance PRIVATE Qt6::Network)
target_compile_definitions(tst_translations
                           PRIVATE TRIMARK_I18N_DIR="${PROJECT_SOURCE_DIR}/i18n")

# Shell tests of the release tooling (feature macos-dmg). They need neither Qt
# nor a build, but the tools of packaging/macos/package-macos-dmg.sh exist only
# on macOS.
if(APPLE)
  add_test(NAME test_package_macos_dmg
           COMMAND /bin/bash
                   "${PROJECT_SOURCE_DIR}/tests/tools/test_package_macos_dmg.sh")
  set_tests_properties(test_package_macos_dmg
                       PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

# Bill of materials (feature macos-sbom). The test uses a small made-up bundle,
# so it runs on every platform with Python.
find_package(Python3 3.9 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME test_generate_sbom
           COMMAND Python3::Interpreter
                   "${PROJECT_SOURCE_DIR}/tests/tools/test_generate_sbom.py")
endif()

# Registrations of "Open with TriMark" (feature open-with): the desktop entry on
# Linux and macOS, the Info.plist of the built bundle on macOS.
find_program(TRIMARK_BASH bash)
if(UNIX AND TRIMARK_BASH)
  if(APPLE)
    add_test(NAME test_open_with_registration
             COMMAND "${TRIMARK_BASH}"
                     "${PROJECT_SOURCE_DIR}/tests/tools/test_open_with_registration.sh"
                     "$<TARGET_BUNDLE_CONTENT_DIR:TriMark>/Info.plist")
  else()
    add_test(NAME test_open_with_registration
             COMMAND "${TRIMARK_BASH}"
                     "${PROJECT_SOURCE_DIR}/tests/tools/test_open_with_registration.sh")
  endif()
  set_tests_properties(test_open_with_registration
                       PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

# Packaging layout and the Windows installer script (feature windows-installer,
# ADR 0006). The script is generated on every platform; the installer itself is
# built on Windows only.
if(TRIMARK_BASH AND NOT WIN32)
  add_test(NAME test_packaging_layout
           COMMAND "${TRIMARK_BASH}"
                   "${PROJECT_SOURCE_DIR}/tests/tools/test_packaging_layout.sh")
  add_test(NAME test_windows_installer_script
           COMMAND "${TRIMARK_BASH}"
                   "${PROJECT_SOURCE_DIR}/tests/tools/test_windows_installer_script.sh"
                   "${PROJECT_BINARY_DIR}/packaging/trimark.iss" "${PROJECT_VERSION}")
  set_tests_properties(test_packaging_layout test_windows_installer_script
                       PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
  # The macOS script looks for Qt in the default installer path unless told
  # where the Qt of this build is.
  get_filename_component(TRIMARK_QT_PREFIX "${Qt6_DIR}/../../.." ABSOLUTE)
  set_tests_properties(test_packaging_layout
                       PROPERTIES ENVIRONMENT "QT_PREFIX=${TRIMARK_QT_PREFIX}")
endif()

# Documentation of the release check (feature update-check, ADR 0007).
if(TRIMARK_BASH AND NOT WIN32)
  add_test(NAME test_update_check_docs
           COMMAND "${TRIMARK_BASH}"
                   "${PROJECT_SOURCE_DIR}/tests/tools/test_update_check_docs.sh")
endif()
