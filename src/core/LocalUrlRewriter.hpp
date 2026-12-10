/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LocalUrlRewriter.hpp
 * @brief Mandatory AST pass that rewrites image and link URLs.
 */
#pragma once

#include <QString>

struct cmark_node;

namespace trimark::core {

/**
 * @brief Rewrites image and link URLs on the cmark-gfm AST before rendering.
 *
 * This pass is part of MarkdownRenderer and is not an extension, so no
 * extension can disable it. Images outside the document directory and links
 * outside the opened root are removed.
 */
class LocalUrlRewriter {
public:
    /** @brief Context needed to resolve and validate URLs. */
    struct Context {
        QString documentDir;
        QString rootPath;
    };

    LocalUrlRewriter() = delete;

    /** @brief Rewrites every image and link URL in @p document in place. */
    static void rewrite(cmark_node* document, const Context& context);

    /** @brief Returns the rewritten image URL, or an empty string to remove it. */
    [[nodiscard]] static QString rewriteImageUrl(const QString& url, const Context& context);

    /** @brief Returns the rewritten link URL, or an empty string to remove it. */
    [[nodiscard]] static QString rewriteLinkUrl(const QString& url, const Context& context);
};

} // namespace trimark::core
