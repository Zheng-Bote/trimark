/**
 * SPDX-License-Identifier: Apache-2.0
 * @file IPreviewAssetProvider.hpp
 * @brief Extension interface for preview CSS and script assets.
 */
#pragma once

#include "core/Theme.hpp"

#include <QString>

#include <optional>
#include <vector>

namespace trimark::ext {

/** @brief One CSS or JavaScript asset contributed to the preview page. */
struct PreviewAsset {
    /** @brief Asset type; selects the page element that loads it. */
    enum class Kind {
        Css,
        Script,
    };

    Kind kind{Kind::Css};
    QString url;
    std::optional<core::Theme> theme; ///< Empty means the asset applies to every theme.
};

/**
 * @brief Contributes preview assets in registration order.
 *
 * Implementations must be stateless and thread-safe.
 */
class IPreviewAssetProvider {
public:
    virtual ~IPreviewAssetProvider() = default;

    /** @brief Stable identifier used for diagnostics and ordering. */
    [[nodiscard]] virtual QString id() const = 0;

    /** @brief Returns the assets this provider contributes. */
    [[nodiscard]] virtual std::vector<PreviewAsset> assets() const = 0;
};

} // namespace trimark::ext
