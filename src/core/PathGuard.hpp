/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PathGuard.hpp
 * @brief Shared lexical rejection of unsafe path strings before file access.
 */
#pragma once

#include <QString>

namespace trimark::core {

/**
 * @brief Lexical path validation shared by ResourcePolicy, LinkPolicy and LocalUrlRewriter.
 *
 * Every check runs before any QFileInfo/QDir call, so UNC, device,
 * extended-length and drive-relative paths never reach the file system.
 */
class PathGuard {
public:
    PathGuard() = delete;

    /**
     * @brief Returns true if @p path must be rejected without touching the file system.
     *
     * Rejected are empty strings, any path whose first two characters are both
     * '/' or '\' in any mix (UNC, \\?\, \\.\), drive-relative paths such as
     * C:foo, and on Windows a single leading '/' or '\' (drive-root-relative).
     */
    [[nodiscard]] static bool isLexicallyRejected(const QString& path);
};

} // namespace trimark::core
