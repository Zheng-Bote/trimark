/**
 * SPDX-License-Identifier: Apache-2.0
 * @file BuildInfo.hpp
 * @brief Versions shown in the About dialog.
 */
#pragma once

#include <QString>

namespace trimark::core {

/** @brief TriMark version from the generated build configuration. */
[[nodiscard]] QString applicationVersion();

/** @brief Qt version the application runs against (`qVersion()`). */
[[nodiscard]] QString qtRuntimeVersion();

/** @brief cmark-gfm version linked into the renderer. */
[[nodiscard]] QString cmarkGfmVersion();

} // namespace trimark::core
