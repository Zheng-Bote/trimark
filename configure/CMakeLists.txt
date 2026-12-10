# SPDX-License-Identifier: Apache-2.0
# Generates rz_config.hpp into the build tree (never edit the generated file).
configure_file(rz_config.hpp.in
               "${PROJECT_BINARY_DIR}/generated/rz_config.hpp" @ONLY)
