# SPDX-License-Identifier: Apache-2.0
#
# Qt Test suites, one executable per test file (tst_<name>.cpp), registered
# with CTest. Every test names its acceptance criterion in the line above it:
#   // <feature-slug> AC-<n>: <what the test checks>
find_package(Qt6 REQUIRED COMPONENTS Test)

# Example once trimark_core exists:
#   qt_add_executable(tst_markdownrenderer tst_markdownrenderer.cpp)
#   target_link_libraries(tst_markdownrenderer PRIVATE trimark_core Qt6::Test)
#   trimark_set_warnings(tst_markdownrenderer)
#   add_test(NAME tst_markdownrenderer COMMAND tst_markdownrenderer)
# Test slots use Q_SLOTS (QT_NO_KEYWORDS is set by trimark_set_warnings).
