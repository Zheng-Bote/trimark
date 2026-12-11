/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FileTrash.hpp
 * @brief Moving one file of the opened folder to the system trash.
 */
#pragma once

#include <QString>

#include <expected>

namespace trimark::core {

/**
 * @brief Moves @p path to the system trash after validating it against @p rootFolder.
 *
 * The path is validated before anything is touched: empty, lexically unsafe
 * (PathGuard) and relative paths are refused, and the canonical containment
 * check requires an existing regular file or symlink inside @p rootFolder. For
 * a symlink the link's own location counts: the link is moved, never its
 * target. The move itself uses QFile::moveToTrash, so the file is never deleted
 * permanently and there is no fallback to remove(); a platform without a trash
 * therefore reports a failure instead of losing data.
 *
 * @return Nothing on success, the system's error message when the move failed,
 *         or the reason a refused path produced no move at all.
 */
[[nodiscard]] std::expected<void, QString> moveFileToTrash(const QString& rootFolder,
                                                           const QString& path);

} // namespace trimark::core
