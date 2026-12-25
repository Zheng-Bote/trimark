/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FileIdentity.hpp
 * @brief Decides whether two paths name the same file or directory entry.
 */
#pragma once

#include <QString>

namespace trimark::core {

/**
 * @brief True when the two paths name the same file; symlinks are followed.
 *
 * Paths that differ only in letter case are the same file when the file system
 * says so. Hard links with different names are different files. Empty paths and
 * errors of the file system count as "not the same file".
 */
[[nodiscard]] bool samePath(const QString& first, const QString& second);

/**
 * @brief The path of the entry itself, with only its folder canonicalised.
 *
 * A symlink keeps its own name: the final component is never resolved to the
 * target, matching moveFileToTrash(), which moves the link itself. Empty when
 * the folder does not exist.
 */
[[nodiscard]] QString entryPath(const QString& path);

/**
 * @brief True when the two paths name the same directory entry.
 *
 * A symlink is never resolved: a link and its target are different entries. A
 * spelling that differs only in letter case names the same entry when the file
 * system ignores case.
 */
[[nodiscard]] bool sameEntry(const QString& first, const QString& second);

} // namespace trimark::core
