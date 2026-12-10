/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MarkdownRenderer.hpp
 * @brief Reentrant GitHub-Flavored Markdown renderer built on cmark-gfm.
 */
#pragma once

#include <QString>

namespace trimark::core {

/**
 * @brief Renders Markdown to HTML with cmark-gfm.
 *
 * The renderer is reentrant and safe to call from worker threads. It always
 * uses safe mode with UTF-8 validation, never CMARK_OPT_UNSAFE, and applies
 * the mandatory LocalUrlRewriter pass before rendering.
 */
class MarkdownRenderer {
public:
    MarkdownRenderer() = default;

    /**
     * @brief Renders @p markdown to HTML.
     * @param markdown Markdown source.
     * @param documentPath Path of the document, used to resolve relative URLs.
     * @param rootPath Opened root directory, used for local link rewriting.
     */
    [[nodiscard]] QString render(const QString& markdown,
                                 const QString& documentPath,
                                 const QString& rootPath) const;
};

} // namespace trimark::core
