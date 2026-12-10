/**
 * SPDX-License-Identifier: Apache-2.0
 * @file UiResources.hpp
 * @brief Registers the Qt resources that the UI library serves.
 */
#pragma once

namespace trimark::ui {

/**
 * @brief Makes `:/icons/…` and `:/licenses/…` available.
 *
 * The resources belong to the `trimark_ui` static library; linking the
 * initialiser explicitly keeps them registered even when only a few objects of
 * the archive are pulled in.
 */
void ensureUiResources();

} // namespace trimark::ui
