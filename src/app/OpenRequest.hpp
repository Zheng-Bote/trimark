/**
 * SPDX-License-Identifier: Apache-2.0
 * @file OpenRequest.hpp
 * @brief Files to open from the command line and the single-instance message.
 */
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace trimark::app {

/** @brief Largest single-instance message that is read (ADR 0005). */
inline constexpr qsizetype kMaxOpenMessageBytes = 64 * 1024;

/**
 * @brief File paths from the command line, as absolute, cleaned paths in order.
 *
 * Skips the program name (`arguments[0]`) and every argument that starts with
 * `-` (Qt and platform options). Relative paths are resolved against
 * @p workingDirectory. The file system is not accessed: the caller validates
 * the paths before it opens anything.
 */
[[nodiscard]] QStringList filePathsFromArguments(const QStringList& arguments,
                                                 const QString& workingDirectory);

/**
 * @brief The message that asks a running instance to open @p paths.
 *
 * std::nullopt when the instance would drop it: a path contains a newline or a
 * NUL character, or the message would exceed kMaxOpenMessageBytes.
 */
[[nodiscard]] std::optional<QByteArray> encodeOpenMessage(const QStringList& paths);

/**
 * @brief The paths of a single-instance message, or std::nullopt if it is invalid.
 *
 * A message is invalid when it is larger than kMaxOpenMessageBytes, does not
 * end with a newline (cut short), is not valid UTF-8, does not start with the
 * protocol line or contains a NUL character. Empty lines are skipped; the
 * paths are untrusted input.
 */
[[nodiscard]] std::optional<QStringList> decodeOpenMessage(const QByteArray& message);

} // namespace trimark::app
