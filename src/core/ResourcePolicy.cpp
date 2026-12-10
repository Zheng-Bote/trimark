/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ResourcePolicy.cpp
 * @brief Implementation of the preview image resource policy.
 */
#include "core/ResourcePolicy.hpp"

#include "core/PathGuard.hpp"

#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QStringList>
#include <QUrl>

namespace {

[[nodiscard]] bool isContained(const QString& canonicalDir, const QString& canonicalTarget)
{
    const QString relative = QDir(canonicalDir).relativeFilePath(canonicalTarget);
    const auto inside = [](const QString& path) {
        return !path.isEmpty() && !QDir::isAbsolutePath(path) && path != QStringLiteral("..")
               && !path.startsWith(QStringLiteral("../"));
    };
    if (inside(relative)) {
        return true;
    }
#ifdef Q_OS_WIN
    // Canonical paths may differ in casing on Windows-only file systems.
    return inside(QDir(canonicalDir.toLower()).relativeFilePath(canonicalTarget.toLower()));
#else
    return false;
#endif
}

} // namespace

namespace trimark::core {

bool ResourcePolicy::isAllowed(const QString& documentDir, const QString& requestedPath)
{
    if (PathGuard::isLexicallyRejected(documentDir)
        || PathGuard::isLexicallyRejected(requestedPath)) {
        return false;
    }

    QString target = requestedPath;
    if (target.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        const QUrl url(target);
        if (!url.host().isEmpty()) {
            return false;
        }
        target = url.toLocalFile();
        if (PathGuard::isLexicallyRejected(target)) {
            return false;
        }
    }

    const QFileInfo documentInfo(documentDir);
    if (!documentInfo.exists() || !documentInfo.isDir()) {
        return false;
    }
    const QString canonicalDir = documentInfo.canonicalFilePath();
    if (canonicalDir.isEmpty()) {
        return false;
    }

    // Relative requests resolve against the document directory, never the CWD.
    QString resolved = target;
    if (!QDir::isAbsolutePath(resolved)) {
        resolved = QDir(canonicalDir).filePath(resolved);
    }

    const QFileInfo targetInfo(resolved);
    if (!targetInfo.exists() || !targetInfo.isFile()) {
        return false; // rejects directories, FIFOs, sockets and devices before MIME probing
    }
    const QString canonicalTarget = targetInfo.canonicalFilePath();
    if (canonicalTarget.isEmpty() || !isContained(canonicalDir, canonicalTarget)) {
        return false;
    }

    static const QStringList allowedMimeTypes{
        QStringLiteral("image/png"),     QStringLiteral("image/jpeg"),
        QStringLiteral("image/gif"),     QStringLiteral("image/webp"),
        QStringLiteral("image/avif"),    QStringLiteral("image/bmp"),
        QStringLiteral("image/svg+xml"),
    };
    const QMimeDatabase database;
    const QMimeType mimeType = database.mimeTypeForFile(canonicalTarget, QMimeDatabase::MatchContent);
    return allowedMimeTypes.contains(mimeType.name());
}

} // namespace trimark::core
