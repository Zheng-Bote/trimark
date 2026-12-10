/**
 * SPDX-License-Identifier: Apache-2.0
 * @file GithubThemeAssets.hpp
 * @brief Built-in preview asset provider for the GitHub Markdown CSS themes.
 */
#pragma once

#include "core/Theme.hpp"
#include "core/extensions/IPreviewAssetProvider.hpp"

#include <QString>

#include <vector>

namespace trimark::extensions {

/**
 * @brief Contributes the vendored github-markdown-css light and dark sheets.
 *
 * Each theme binds the vendored github-markdown-css sheet and a TriMark page
 * sheet that colours the area around .markdown-body and sets the scrollbar
 * colour scheme. All four files are served from the trimark://app resource
 * allowlist. Registering this provider in the ExtensionRegistry is enough for
 * the preview to apply the pair that matches the effective theme.
 */
class GithubThemeAssets final : public ext::IPreviewAssetProvider {
public:
    GithubThemeAssets() = default;
    ~GithubThemeAssets() override = default;

    [[nodiscard]] QString id() const override;
    [[nodiscard]] std::vector<ext::PreviewAsset> assets() const override;
};

} // namespace trimark::extensions
