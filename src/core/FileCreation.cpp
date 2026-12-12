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
#include <QSet>

namespace trimark::core {

namespace {

/** @brief Part of @p name before its Markdown suffix, or @p name itself. */
[[nodiscard]] QString markdownStem(const QString& name)
{
    if (name.endsWith(QStringLiteral(".markdown"), Qt::CaseInsensitive)) {
        return name.chopped(9);
    }
    if (name.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)) {
        return name.chopped(3);
    }
    return name;
}

/**
 * @brief True when @p stem is a Windows reserved device name.
 *
 * Such a name cannot be created on Windows even with a Markdown suffix, so it
 * is refused on every platform to keep documentation folders portable.
 */
[[nodiscard]] bool isWindowsReservedName(const QString& stem)
{
    static const QSet<QString> reserved = [] {
        QSet<QString> names{QStringLiteral("CON"), QStringLiteral("PRN"),
                            QStringLiteral("AUX"), QStringLiteral("NUL")};
        for (int number = 1; number <= 9; ++number) {
            names.insert(QStringLiteral("COM%1").arg(number));
            names.insert(QStringLiteral("LPT%1").arg(number));
        }
        return names;
    }();
    // Windows takes the part before the first dot as the device name and
    // ignores trailing spaces, so "COM1.txt" and "CON " name a device too.
    QString device = stem.section(QLatin1Char('.'), 0, 0);
    while (device.endsWith(QLatin1Char(' '))) {
        device.chop(1);
    }
    return reserved.contains(device.toUpper());
}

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
    // An empty stem (".md") and a Windows device name ("con", "Nul.md",
    // "COM1.txt.md", "CON .md") are rejected on every platform so the folder
    // stays usable on Windows.
    const QString stem = markdownStem(name);
    if (stem.isEmpty() || isWindowsReservedName(stem)) {
        return std::unexpected(NewFileError::InvalidName);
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
