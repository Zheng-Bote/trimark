/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Theme.hpp
 * @brief Effective preview theme used by the preview asset interfaces.
 */
#pragma once

#include <QMetaType>

namespace trimark::core {

/** @brief Effective preview colour theme. */
enum class Theme {
    Light,
    Dark,
};

/** @brief User preference for the preview theme. */
enum class ThemePreference {
    System, ///< Follow the system colour scheme; unknown counts as light.
    Light,
    Dark,
};

} // namespace trimark::core

Q_DECLARE_METATYPE(trimark::core::Theme)
Q_DECLARE_METATYPE(trimark::core::ThemePreference)
