/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FileTrash.cpp
 * @brief Implementation of the validated move to the system trash.
 */
#include "core/FileTrash.hpp"

#include "core/PathGuard.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace trimark::core {

namespace {

/**
 * @brief The path of the entry itself, with only its folder canonicalised.
 *
 * A symlink must be judged (and moved) by its own location, so the final path
 * component is never resolved to the target.
 */
[[nodiscard]] QString entryPathInCanonicalFolder(const QFileInfo& info)
{
    const QString folder = QFileInfo(info.absolutePath()).canonicalFilePath();
    if (folder.isEmpty()) {
        return {};
    }
    return QDir::cleanPath(folder + QLatin1Char('/') + info.fileName());
}

} // namespace

std::expected<void, QString> moveFileToTrash(const QString& rootFolder, const QString& path)
{
    // The shared lexical rejection runs before any file-system access.
    if (rootFolder.isEmpty() || PathGuard::isLexicallyRejected(rootFolder) || path.isEmpty()
        || PathGuard::isLexicallyRejected(path)) {
        return std::unexpected(
            QCoreApplication::translate("trimark::core::FileTrash", "Not a valid file path."));
    }
    // A relative path would be resolved against the working directory, never
    // against the opened folder, so it is refused like one outside the root.
    if (!QDir::isAbsolutePath(rootFolder) || !QDir::isAbsolutePath(path)) {
        return std::unexpected(
            QCoreApplication::translate("trimark::core::FileTrash", "Not a valid file path."));
    }

    const QFileInfo rootInfo(rootFolder);
    const QString root = rootInfo.canonicalFilePath();
    if (root.isEmpty() || !QFileInfo(root).isDir()) {
        return std::unexpected(
            QCoreApplication::translate("trimark::core::FileTrash",
                                        "The folder is not available."));
    }

    const QFileInfo info(path);
    // Only a regular file or a symlink can be trashed; folders, devices and
    // missing entries are refused, so the caller never loses more than one file.
    if (!info.isFile() && !info.isSymLink()) {
        return std::unexpected(
            QCoreApplication::translate("trimark::core::FileTrash",
                                        "Only a file can be moved to the trash."));
    }
    const QString entry = entryPathInCanonicalFolder(info);
    if (entry.isEmpty()) {
        return std::unexpected(
            QCoreApplication::translate("trimark::core::FileTrash", "Not a valid file path."));
    }

    // Containment is compared component-wise on canonical paths, never by a
    // prefix check ("/docs" must not accept "/docs-secret").
    const QString relative = QDir(root).relativeFilePath(entry);
    if (relative.isEmpty() || !QDir::isRelativePath(relative)
        || relative == QStringLiteral("..") || relative.startsWith(QStringLiteral("../"))) {
        return std::unexpected(
            QCoreApplication::translate("trimark::core::FileTrash",
                                        "The file is outside the opened folder."));
    }

    // The link's own location was validated above; a symlink is moved itself.
    QFile file(entry);
    if (!file.moveToTrash()) {
        const QString message = file.errorString();
        return std::unexpected(
            message.isEmpty()
                ? QCoreApplication::translate("trimark::core::FileTrash",
                                              "The file could not be moved to the trash.")
                : message);
    }
    return {};
}

} // namespace trimark::core
