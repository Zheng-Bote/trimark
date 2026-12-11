/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ApplicationAppearance.hpp
 * @brief Applies the theme preference to the whole application.
 */
#pragma once

#include "core/Theme.hpp"

#include <QPalette>

namespace trimark::ui {

/**
 * @brief Applies @p preference to the application-wide colour scheme.
 *
 * Light and Dark are requested through QStyleHints::setColorScheme, which the
 * platform may ignore. If the request does not take effect, an explicit
 * application palette from fallbackPalette() is installed instead. A fallback
 * palette installed here is removed again on System and whenever the platform
 * honours a request; a palette set by anyone else is left untouched.
 */
void applyColourScheme(core::ThemePreference preference);

/**
 * @brief A complete light or dark QPalette for platforms without scheme support.
 *
 * Every colour role is set for the Active, Inactive and Disabled groups. Dark
 * uses the GitHub dark canvas `#0d1117` with the foreground `#f0f6fc`, light
 * uses `#ffffff` with `#1f2328`.
 */
[[nodiscard]] QPalette fallbackPalette(core::Theme theme);

} // namespace trimark::ui
