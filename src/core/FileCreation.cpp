/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FileCreation.cpp
 * @brief Implementation of the new-file name rules and empty-file creation.
 */
#include "core/FileCreation.hpp"

#include "core/PathGuard.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace trimark::core {

namespace {

/** @brief True when @p name already ends in .md or .markdown. */
[[nodiscard]] bool hasMarkdownSuffix(const QString& name)
{
    return name.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)
           || name.endsWith(QStringLiteral(".markdown"), Qt::CaseInsensitive);
}

/** @brief True when @p character may not appear in a new file name. */
[[nodiscard]] bool isForbiddenCharacter(QChar character)
{
    static const QString forbidden = QStringLiteral("/\\:*?\"<>|");
    const char16_t code = character.unicode();
    return forbidden.contains(character) || code < 0x20 || code == 0x7f;
}

/** @brief Canonical path, falling back to the absolute one for missing entries. */
[[nodiscard]] QString canonicalOrAbsolute(const QString& path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

} // namespace

std::expected<QString, NewFileError> newMarkdownFilePath(const QString& rootFolder,
                                                         const QString& targetFolder,
                                                         const QString& name)
{
    // The shared lexical rejection runs before any file-system access.
    if (rootFolder.isEmpty() || PathGuard::isLexicallyRejected(rootFolder)
        || targetFolder.isEmpty() || PathGuard::isLexicallyRejected(targetFolder)) {
        return std::unexpected(NewFileError::OutsideRoot);
    }
    // A relative path would be resolved against the working directory, never
    // against the opened folder, so it is refused like one outside the root.
    if (!QDir::isAbsolutePath(rootFolder) || !QDir::isAbsolutePath(targetFolder)) {
        return std::unexpected(NewFileError::OutsideRoot);
    }

    if (name.trimmed().isEmpty()) {
        return std::unexpected(NewFileError::EmptyName);
    }
    if (name == QStringLiteral(".") || name == QStringLiteral("..")) {
        return std::unexpected(NewFileError::InvalidName);
    }
    for (const QChar character : name) {
        if (isForbiddenCharacter(character)) {
            return std::unexpected(NewFileError::InvalidName);
        }
    }

    const QString fileName = hasMarkdownSuffix(name) ? name : name + QStringLiteral(".md");

    const QString root = QDir::cleanPath(canonicalOrAbsolute(rootFolder));
    if (!QFileInfo(root).isDir()) {
        return std::unexpected(NewFileError::OutsideRoot);
    }
    const QString folder = QDir::cleanPath(canonicalOrAbsolute(targetFolder));
    QString path = QDir::cleanPath(folder + QLatin1Char('/') + fileName);

    // Containment is compared component-wise on canonical paths, never by a
    // prefix check ("/docs" must not accept "/docs-secret").
    const QDir rootDirectory(root);
    const QString relative = rootDirectory.relativeFilePath(path);
    if (relative.isEmpty() || !QDir::isRelativePath(relative) || relative == QStringLiteral("..")
        || relative.startsWith(QStringLiteral("../"))) {
        return std::unexpected(NewFileError::OutsideRoot);
    }
    return path;
}

std::expected<void, CreateFailure> createEmptyFile(const QString& path)
{
    if (path.isEmpty() || PathGuard::isLexicallyRejected(path)
        || !QDir::isAbsolutePath(path)) {
        return std::unexpected(CreateFailure{NewFileError::InvalidName, QString()});
    }

    QFile file(path);
    // NewOnly fails instead of truncating, even when the file appears after
    // the name validation and before this open().
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        const QString message = file.errorString();
        const NewFileError error =
            QFileInfo::exists(path) ? NewFileError::AlreadyExists : NewFileError::IoError;
        return std::unexpected(CreateFailure{error, message});
    }
    file.close();
    if (file.error() != QFileDevice::NoError) {
        return std::unexpected(
            CreateFailure{NewFileError::IoError, file.errorString()});
    }
    return {};
}

} // namespace trimark::core
