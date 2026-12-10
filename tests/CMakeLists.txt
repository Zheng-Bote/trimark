# SPDX-License-Identifier: Apache-2.0
#
# Qt Test suites, one executable per test file (tst_<name>.cpp), registered
# with CTest. Every test names its acceptance criterion in the line above it:
#   // <feature-slug> AC-<n>: <what the test checks>
find_package(Qt6 REQUIRED COMPONENTS Test)

function(trimark_add_test test_name)
  qt_add_executable(${test_name} ${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE trimark_core Qt6::Test)
  trimark_set_warnings(${test_name})
  set_target_properties(${test_name} PROPERTIES MACOSX_BUNDLE OFF)
  add_test(NAME ${test_name} COMMAND ${test_name})
  set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endfunction()

trimark_add_test(tst_textcodec)
trimark_add_test(tst_documentmanager)
trimark_add_test(tst_markdownrenderer)
trimark_add_test(tst_localurlrewriter)
trimark_add_test(tst_resourcepolicy)
trimark_add_test(tst_linkpolicy)
trimark_add_test(tst_renderscheduler)
trimark_add_test(tst_extensionregistry)
