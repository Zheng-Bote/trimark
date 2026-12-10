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

    /**
     * @brief Classifies an already decoded file-system @p localPath.
     *
     * The path is neither percent-decoded nor split at '#'; use this for paths
     * that came from the file system instead of from a URL.
     * @param localPath Decoded absolute or root-relative path.
     * @param rootPath Opened root directory; must exist for local links.
     */
    [[nodiscard]] static Result classifyLocalPath(const QString& localPath,
                                                  const QString& rootPath);
};

} // namespace trimark::core
