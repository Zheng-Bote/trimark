/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewUrl.cpp
 * @brief Implementation of the trimark://doc URL format.
 */
#include "core/PreviewUrl.hpp"

#include <QDir>
#include <QUrl>
#include <QUrlQuery>

namespace trimark::core {

QString PreviewUrl::encodePath(const QString& absolutePath)
{
    const QString normalized = QDir::fromNativeSeparators(absolutePath);
    return QString::fromLatin1(QUrl::toPercentEncoding(normalized));
}

QString PreviewUrl::decodePath(const QString& encoded)
{
    return QUrl::fromPercentEncoding(encoded.toUtf8());
}

QString PreviewUrl::image(const QString& absolutePath)
{
    return QStringLiteral("trimark://doc/img?path=") + encodePath(absolutePath);
}

QString PreviewUrl::link(const QString& absolutePath, const QString& fragment)
{
    QString url = QStringLiteral("trimark://doc/link?path=") + encodePath(absolutePath);
    if (!fragment.isEmpty()) {
        // Fragments stay percent-encoded in the URL and are decoded again by parse().
        url += QLatin1Char('#') + QString::fromLatin1(QUrl::toPercentEncoding(fragment));
    }
    return url;
}

PreviewUrl::Parsed PreviewUrl::parse(const QString& url)
{
    Parsed result;
    const QUrl parsed(url);
    if (!parsed.isValid() || parsed.scheme() != QStringLiteral("trimark")
        || parsed.host() != QStringLiteral("doc")) {
        return result;
    }

    Parsed::Type type = Parsed::Type::Invalid;
    const QString path = parsed.path();
    if (path == QStringLiteral("/img")) {
        type = Parsed::Type::Image;
    } else if (path == QStringLiteral("/link")) {
        type = Parsed::Type::Link;
    } else {
        return result;
    }

    if (parsed.port() != -1 || !parsed.userInfo().isEmpty()) {
        return result; // a trimark://doc URL never carries credentials or a port
    }

    const QUrlQuery query(parsed);
    if (!query.hasQueryItem(QStringLiteral("path"))) {
        return result;
    }
    const QString decodedPath =
        query.queryItemValue(QStringLiteral("path"), QUrl::FullyDecoded);
    if (decodedPath.isEmpty()) {
        return result;
    }

    result.type = type;
    result.path = decodedPath;
    result.fragment = parsed.fragment(QUrl::FullyDecoded);
    return result;
}

} // namespace trimark::core
