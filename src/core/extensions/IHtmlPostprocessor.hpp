/**
 * SPDX-License-Identifier: Apache-2.0
 * @file IHtmlPostprocessor.hpp
 * @brief Extension interface for transforming rendered HTML.
 */
#pragma once

#include "core/extensions/IMarkdownPreprocessor.hpp"

#include <QString>

namespace trimark::ext {

/**
 * @brief Transforms rendered HTML after the Markdown renderer.
 *
 * Implementations must be stateless and thread-safe. Whatever they emit is
 * still constrained by the preview's content security policy and URL scheme
 * handler checks.
 */
class IHtmlPostprocessor {
public:
    virtual ~IHtmlPostprocessor() = default;

    /** @brief Stable identifier used for diagnostics and ordering. */
    [[nodiscard]] virtual QString id() const = 0;

    /** @brief Returns the transformed HTML for @p input. */
    [[nodiscard]] virtual QString process(QString html, const RenderInput& input) const = 0;
};

} // namespace trimark::ext
