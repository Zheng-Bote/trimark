/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewSchemeHandler.cpp
 * @brief Implementation of the trimark URL scheme handler.
 */
#include "widgets/PreviewSchemeHandler.hpp"

#include "core/PreviewUrl.hpp"
#include "core/ResourcePolicy.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QStringList>
#include <QWebEngineUrlRequestJob>

namespace {

[[nodiscard]] QByteArray mimeTypeForSuffix(const QString& path)
{
    if (path.endsWith(QStringLiteral(".html"), Qt::CaseInsensitive)) {
        return QByteArrayLiteral("text/html");
    }
    if (path.endsWith(QStringLiteral(".js"), Qt::CaseInsensitive)) {
        return QByteArrayLiteral("application/javascript");
    }
    if (path.endsWith(QStringLiteral(".css"), Qt::CaseInsensitive)) {
        return QByteArrayLiteral("text/css");
    }
    return QByteArrayLiteral("application/octet-stream");
}

[[nodiscard]] bool isSafePath(const QString& path)
{
    return !path.isEmpty() && !path.contains(QStringLiteral(".."))
           && !path.contains(QLatin1Char('\\'));
}

} // namespace

namespace trimark::widgets {

PreviewSchemeHandler::PreviewSchemeHandler(QObject* parent)
    : QWebEngineUrlSchemeHandler(parent)
{
}

PreviewSchemeHandler::~PreviewSchemeHandler() = default;

void PreviewSchemeHandler::setDocumentDirectory(const QString& directory)
{
    documentDirectory_ = directory;
}

QString PreviewSchemeHandler::documentDirectory() const
{
    return documentDirectory_;
}

void PreviewSchemeHandler::setAssetPaths(const QStringList& paths)
{
    assetPaths_ = paths;
}

QStringList PreviewSchemeHandler::assetPaths() const
{
    return assetPaths_;
}

PreviewSchemeHandler::Resolution PreviewSchemeHandler::resolve(const QUrl& url,
                                                               const QString& documentDir,
                                                               const QStringList& assetPaths)
{
    Resolution result;

    if (!url.isValid() || url.scheme() != QStringLiteral("trimark")) {
        return result;
    }

    const QString host = url.host();
    const QString path = url.path(QUrl::FullyDecoded);
    if (!isSafePath(path)) {
        return result;
    }

    if (host == QStringLiteral("app")) {
        if (url.port() != -1 || !url.userInfo().isEmpty()) {
            return result; // trimark://app never carries credentials or a port
        }
        static const QStringList fixedPaths{
            QStringLiteral("/preview/shell.html"),
            QStringLiteral("/preview/preview.js"),
            QStringLiteral("/preview/preview.css"),
            QStringLiteral("/qtwebchannel/qwebchannel.js"),
        };
        if (!fixedPaths.contains(path) && !assetPaths.contains(path)) {
            return result;
        }
        result.status = Resolution::Status::Serve;
        result.isResource = true;
        result.target = path;
        result.mimeType = mimeTypeForSuffix(path);
        return result;
    }

    if (host == QStringLiteral("doc")) {
        const core::PreviewUrl::Parsed parsed =
            core::PreviewUrl::parse(url.toString(QUrl::FullyEncoded));
        if (parsed.type != core::PreviewUrl::Parsed::Type::Image) {
            return result;
        }
        // Only an absolute local path is accepted: no file: URL and no path
        // that ResourcePolicy would resolve against the document directory.
        if (!QDir::isAbsolutePath(parsed.path)
            || parsed.path.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
            return result;
        }
        if (!core::ResourcePolicy::isAllowed(documentDir, parsed.path)) {
            return result;
        }
        // Serve exactly the canonical path that the policy checked.
        const QString canonical = QFileInfo(parsed.path).canonicalFilePath();
        if (canonical.isEmpty()) {
            return result;
        }
        const QMimeDatabase database;
        const QMimeType mimeType =
            database.mimeTypeForFile(canonical, QMimeDatabase::MatchContent);
        result.status = Resolution::Status::Serve;
        result.isResource = false;
        result.target = canonical;
        result.mimeType = mimeType.name().toLatin1();
        return result;
    }

    return result;
}

void PreviewSchemeHandler::requestStarted(QWebEngineUrlRequestJob* job)
{
    const Resolution resolution = resolve(job->requestUrl(), documentDirectory_, assetPaths_);
    if (resolution.status != Resolution::Status::Serve) {
        job->fail(QWebEngineUrlRequestJob::RequestDenied);
        return;
    }

    const QString target = resolution.isResource ? QLatin1Char(':') + resolution.target
                                                 : resolution.target;
    auto* file = new QFile(target, job);
    if (!file->open(QIODevice::ReadOnly)) {
        job->fail(QWebEngineUrlRequestJob::RequestFailed);
        return;
    }
    job->reply(resolution.mimeType, file);
}

} // namespace trimark::widgets
