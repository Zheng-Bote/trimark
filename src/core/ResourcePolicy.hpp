/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ResourcePolicy.hpp
 * @brief Decides which local images the preview may load (ADR 0003).
 */
#pragma once

#include <QString>

namespace trimark::core {

/**
 * @brief Pure policy for preview image resources.
 *
 * A local image is allowed only if its canonical path lies inside the
 * document's directory or one of its sub-directories, it is a regular file,
 * and its content is an allowed image type. UNC and other suspicious inputs
 * are rejected lexically before any file-system call.
 */
class ResourcePolicy {
public:
    ResourcePolicy() = delete;

    /**
     * @brief Returns true if @p requestedPath may be shown for @p documentDir.
     * @param documentDir Directory of the Markdown document being displayed.
     * @param requestedPath Requested path or file: URL.
     */
    [[nodiscard]] static bool isAllowed(const QString& documentDir, const QString& requestedPath);
};

} // namespace trimark::core
