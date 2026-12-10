/**
 * SPDX-License-Identifier: Apache-2.0
 * @file GithubThemeAssets.cpp
 * @brief Implementation of the GitHub Markdown CSS preview assets.
 */
#include "extensions/GithubThemeAssets.hpp"

namespace trimark::extensions {

QString GithubThemeAssets::id() const
{
    return QStringLiteral("builtin.github-markdown-css");
}

std::vector<ext::PreviewAsset> GithubThemeAssets::assets() const
{
    return {
        ext::PreviewAsset{ext::PreviewAsset::Kind::Css,
                          QStringLiteral("trimark://app/css/github-markdown-light.css"),
                          core::Theme::Light},
        // Loaded after the theme sheet: it colours the page around .markdown-body.
        ext::PreviewAsset{ext::PreviewAsset::Kind::Css,
                          QStringLiteral("trimark://app/css/trimark-page-light.css"),
                          core::Theme::Light},
        ext::PreviewAsset{ext::PreviewAsset::Kind::Css,
                          QStringLiteral("trimark://app/css/github-markdown-dark.css"),
                          core::Theme::Dark},
        ext::PreviewAsset{ext::PreviewAsset::Kind::Css,
                          QStringLiteral("trimark://app/css/trimark-page-dark.css"),
                          core::Theme::Dark},
    };
}

} // namespace trimark::extensions
