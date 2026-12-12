/**
 * SPDX-License-Identifier: Apache-2.0
 * @file IMarkdownPreprocessor.hpp
 * @brief Extension interface for transforming Markdown before rendering.
 */
#pragma once

#include <QString>

namespace trimark::ext {

/** @brief Immutable input passed to every render pipeline stage. */
struct RenderInput {
    QString markdown;
    QString documentPath;
    QString rootPath;
};

/**
 * @brief Transforms Markdown before it reaches the renderer.
 *
 * Implementations must be stateless and thread-safe: the render pipeline runs
 * them on worker threads and may call them concurrently for different inputs.
 *
 * Implementations must keep every line of the input in place: content they
 * remove is replaced by the same number of empty lines, so source line numbers
 * (outline entries, editor reveal) stay correct after pre-processing.
 */
class IMarkdownPreprocessor {
public:
    virtual ~IMarkdownPreprocessor() = default;

    /** @brief Stable identifier used for diagnostics and ordering. */
    [[nodiscard]] virtual QString id() const = 0;

    /** @brief Returns the transformed Markdown for @p input. */
    [[nodiscard]] virtual QString process(QString markdown, const RenderInput& input) const = 0;
};

} // namespace trimark::ext
