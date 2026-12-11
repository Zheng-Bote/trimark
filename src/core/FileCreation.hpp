/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FileCreation.hpp
 * @brief Name rules and empty-file creation for File -> New Markdown File.
 */
#pragma once

#include <QString>

#include <expected>

namespace trimark::core {

/** @brief Why a new Markdown file could not be named or created. */
enum class NewFileError {
    EmptyName,     ///< The name is empty or only whitespace.
    InvalidName,   ///< The name is `.`, `..` or contains a forbidden character.
    OutsideRoot,   ///< The resulting path would leave the opened folder.
    AlreadyExists, ///< A file of that name already exists; it is never overwritten.
    IoError,       ///< The file system refused the creation.
};

/** @brief An I/O failure with the file system's own message. */
struct CreateFailure {
    NewFileError error;      ///< Kind of failure.
    QString systemMessage;   ///< QFile::errorString() of the failed operation.
};

/**
 * @brief Validates @p name and returns the absolute path of the new Markdown file.
 *
 * The name is used as typed; only an all-whitespace name counts as empty. The
 * suffix `.md` is appended unless the name already ends in `.md` or
 * `.markdown` (case-insensitive). Path separators, `: * ? " < > |` and control
 * characters are rejected, as are `.` and `..`. The result must lie inside
 * @p rootFolder (canonical comparison with the PathGuard rules).
 */
[[nodiscard]] std::expected<QString, NewFileError>
newMarkdownFilePath(const QString& rootFolder, const QString& targetFolder, const QString& name);

/**
 * @brief Creates an empty file at @p path without ever truncating an existing one.
 *
 * Opens with QIODevice::NewOnly, so a file that appears between the existence
 * check and the open is refused as well. An empty file needs no atomic save;
 * content written afterwards goes through the regular save path.
 */
[[nodiscard]] std::expected<void, CreateFailure> createEmptyFile(const QString& path);

} // namespace trimark::core
