/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LocalUrlRewriter.cpp
 * @brief Implementation of the mandatory image and link URL rewrite pass.
 */
#include "core/LocalUrlRewriter.hpp"

#include "core/LinkPolicy.hpp"
#include "core/PreviewUrl.hpp"
#include "core/ResourcePolicy.hpp"

#include <QDir>
#include <QRegularExpression>
#include <QUrl>

#include <cmark-gfm.h>

#include <memory>

namespace {

struct IterDeleter {
    void operator()(cmark_iter* iter) const noexcept
    {
        if (iter != nullptr) {
            cmark_iter_free(iter);
        }
    }
};

using IterPtr = std::unique_ptr<cmark_iter, IterDeleter>;

enum class UrlClass {
    Fragment,
    Local,
    External,
    Blocked,
};

struct ClassifiedUrl {
    UrlClass kind{UrlClass::Blocked};
    QString localPath;
    QString fragment;
};

[[nodiscard]] ClassifiedUrl classifyUrl(const QString& url)
{
    ClassifiedUrl result;
    if (url.isEmpty()) {
        return result;
    }
    if (url.startsWith(QLatin1Char('#'))) {
        result.kind = UrlClass::Fragment;
        result.fragment = url.mid(1);
        return result;
    }
    if (url.startsWith(QStringLiteral("//")) || url.startsWith(QStringLiteral("\\\\"))) {
        return result; // UNC, \\?\ , \\.\ and network paths are blocked lexically
    }

    static const QRegularExpression driveAbsolute(QStringLiteral("^[A-Za-z]:[\\\\/]"));
    static const QRegularExpression driveRelative(QStringLiteral("^[A-Za-z]:(?![\\\\/])"));
    if (driveRelative.match(url).hasMatch()) {
        return result;
    }

    const QUrl parsed(url);
    const QString scheme = parsed.scheme().toLower();
    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")
        || scheme == QStringLiteral("mailto")) {
        result.kind = UrlClass::External;
        return result;
    }
    if (scheme == QStringLiteral("file")) {
        if (!parsed.host().isEmpty()) {
            return result;
        }
        result.kind = UrlClass::Local;
        result.localPath = parsed.toLocalFile();
        result.fragment = parsed.fragment(QUrl::FullyDecoded);
        return result;
    }
    if (scheme.isEmpty() || driveAbsolute.match(url).hasMatch()) {
        const qsizetype fragmentIndex = url.indexOf(QLatin1Char('#'));
        const QString pathPart = fragmentIndex >= 0 ? url.left(fragmentIndex) : url;
        result.kind = UrlClass::Local;
        result.localPath = QUrl::fromPercentEncoding(pathPart.toUtf8());
        result.fragment = fragmentIndex >= 0 ? url.mid(fragmentIndex + 1) : QString();
        return result;
    }
    return result;
}

[[nodiscard]] QString resolveLocalPath(const QString& localPath, const QString& documentDir)
{
    if (QDir::isAbsolutePath(localPath)) {
        return QDir::cleanPath(localPath);
    }
    return QDir::cleanPath(QDir(documentDir).absoluteFilePath(localPath));
}

} // namespace

namespace trimark::core {

void LocalUrlRewriter::rewrite(cmark_node* document, const Context& context)
{
    if (document == nullptr) {
        return;
    }

    IterPtr iter(cmark_iter_new(document));
    if (!iter) {
        return;
    }

    while (true) {
        const cmark_event_type event = cmark_iter_next(iter.get());
        if (event == CMARK_EVENT_DONE) {
            break;
        }
        if (event != CMARK_EVENT_ENTER) {
            continue;
        }

        cmark_node* node = cmark_iter_get_node(iter.get());
        const cmark_node_type type = cmark_node_get_type(node);
        if (type != CMARK_NODE_IMAGE && type != CMARK_NODE_LINK) {
            continue;
        }

        const char* rawUrl = cmark_node_get_url(node);
        const QString url = QString::fromUtf8(rawUrl != nullptr ? rawUrl : "");
        const QString rewritten = type == CMARK_NODE_IMAGE ? rewriteImageUrl(url, context)
                                                           : rewriteLinkUrl(url, context);
        const QByteArray encoded = rewritten.toUtf8();
        cmark_node_set_url(node, encoded.constData());
    }
}

QString LocalUrlRewriter::rewriteImageUrl(const QString& url, const Context& context)
{
    const ClassifiedUrl classified = classifyUrl(url);
    switch (classified.kind) {
    case UrlClass::Fragment:
        return {}; // an image cannot target an in-page fragment
    case UrlClass::External:
        return {}; // remote images are never loaded
    case UrlClass::Blocked:
        return {};
    case UrlClass::Local: {
        const QString absolute = resolveLocalPath(classified.localPath, context.documentDir);
        if (!ResourcePolicy::isAllowed(context.documentDir, absolute)) {
            return {};
        }
        return PreviewUrl::image(absolute);
    }
    }
    return {};
}

QString LocalUrlRewriter::rewriteLinkUrl(const QString& url, const Context& context)
{
    const ClassifiedUrl classified = classifyUrl(url);
    switch (classified.kind) {
    case UrlClass::Fragment:
        return url; // in-page navigation stays unchanged
    case UrlClass::External:
        return url; // opened in the system browser
    case UrlClass::Blocked:
        return {};
    case UrlClass::Local: {
        const QString absolute = resolveLocalPath(classified.localPath, context.documentDir);
        const LinkPolicy::Result result = LinkPolicy::classify(absolute, context.rootPath);
        if (result.kind != LinkPolicy::Kind::LocalMarkdown) {
            return {};
        }
        return PreviewUrl::link(result.path, classified.fragment);
    }
    }
    return {};
}

} // namespace trimark::core
