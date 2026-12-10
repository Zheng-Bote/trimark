/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LinkPolicy.hpp
 * @brief Classifies preview link URLs for navigation.
 */
#pragma once

#include <QString>

namespace trimark::core {

/**
 * @brief Classifies a link target so the preview knows how to handle it.
 */
class LinkPolicy {
public:
    /** @brief Navigation classes for a link target. */
    enum class Kind {
        External,      ///< http, https or mailto; opened in the system browser.
        LocalMarkdown, ///< Markdown file inside the opened root; opened in TriMark.
        InPage,        ///< #fragment inside the current document.
        Blocked,       ///< Everything else.
    };

    /** @brief Classification result; @c path is set for LocalMarkdown. */
    struct Result {
        Kind kind{Kind::Blocked};
        QString path;
    };

    LinkPolicy() = delete;

    /**
     * @brief Classifies @p url relative to the opened @p rootPath.
     * @param url Absolute path, file: URL, trimark://doc/link URL, or #fragment.
     * @param rootPath Opened root directory; must exist for local links.
     */
    [[nodiscard]] static Result classify(const QString& url, const QString& rootPath);
};

} // namespace trimark::core
