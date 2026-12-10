/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LinkPolicy.cpp
 * @brief Implementation of preview link classification.
 */
#include "core/LinkPolicy.hpp"

#include "core/PathGuard.hpp"
#include "core/PreviewUrl.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>

namespace {

[[nodiscard]] bool isMarkdownPath(const QString& path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QStringLiteral("md") || suffix == QStringLiteral("markdown")
           || suffix == QStringLiteral("mdown");
}

[[nodiscard]] bool isContained(const QString& canonicalRoot, const QString& canonicalTarget)
{
    const QString relative = QDir(canonicalRoot).relativeFilePath(canonicalTarget);
    const auto inside = [](const QString& path) {
        return !path.isEmpty() && !QDir::isAbsolutePath(path) && path != QStringLiteral("..")
               && !path.startsWith(QStringLiteral("../"));
    };
    if (inside(relative)) {
        return true;
    }
#ifdef Q_OS_WIN
    return inside(QDir(canonicalRoot.toLower()).relativeFilePath(canonicalTarget.toLower()));
#else
    return false;
#endif
}

} // namespace

namespace trimark::core {

LinkPolicy::Result LinkPolicy::classify(const QString& url, const QString& rootPath)
{
    Result result;
    if (url.isEmpty()) {
        return result;
    }
    if (url.startsWith(QLatin1Char('#'))) {
        result.kind = Kind::InPage;
        return result;
    }

    const PreviewUrl::Parsed parsed = PreviewUrl::parse(url);
    if (parsed.type == PreviewUrl::Parsed::Type::Link) {
        return classifyLocalPath(parsed.path, rootPath); // already decoded by PreviewUrl
    }
    if (parsed.type == PreviewUrl::Parsed::Type::Image) {
        return result;
    }

    static const QRegularExpression driveAbsolute(QStringLiteral("^[A-Za-z]:[\\\\/]"));
    const QUrl parsedUrl(url);
    const QString scheme = parsedUrl.scheme().toLower();
    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")
        || scheme == QStringLiteral("mailto")) {
        result.kind = Kind::External;
        return result;
    }
    if (scheme == QStringLiteral("file")) {
        if (!parsedUrl.host().isEmpty()) {
            return result;
        }
        return classifyLocalPath(parsedUrl.toLocalFile(), rootPath);
    }
    if (scheme.isEmpty() || driveAbsolute.match(url).hasMatch()) {
        const qsizetype fragmentIndex = url.indexOf(QLatin1Char('#'));
        const QString pathPart = fragmentIndex >= 0 ? url.left(fragmentIndex) : url;
        return classifyLocalPath(QUrl::fromPercentEncoding(pathPart.toUtf8()), rootPath);
    }
    return result;
}

LinkPolicy::Result LinkPolicy::classifyLocalPath(const QString& localPath,
                                                 const QString& rootPath)
{
    Result result;
    if (PathGuard::isLexicallyRejected(localPath) || PathGuard::isLexicallyRejected(rootPath)) {
        return result;
    }

    const QFileInfo rootInfo(rootPath);
    if (!rootInfo.exists() || !rootInfo.isDir()) {
        return result;
    }
    const QString canonicalRoot = rootInfo.canonicalFilePath();
    if (canonicalRoot.isEmpty()) {
        return result;
    }

    QString absolute = localPath;
    if (!QDir::isAbsolutePath(absolute)) {
        absolute = QDir(canonicalRoot).absoluteFilePath(absolute);
    }

    const QFileInfo targetInfo(absolute);
    if (!targetInfo.exists() || !targetInfo.isFile()) {
        return result;
    }
    const QString canonicalTarget = targetInfo.canonicalFilePath();
    if (canonicalTarget.isEmpty() || !isMarkdownPath(canonicalTarget)
        || !isContained(canonicalRoot, canonicalTarget)) {
        return result;
    }

    result.kind = Kind::LocalMarkdown;
    result.path = canonicalTarget;
    return result;
}

} // namespace trimark::core
