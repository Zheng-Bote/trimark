/**
 * SPDX-License-Identifier: Apache-2.0
 * @file OpenRequest.cpp
 * @brief Implementation of the command-line paths and the single-instance message.
 */
#include "app/OpenRequest.hpp"

#include <QDir>
#include <QStringDecoder>

namespace trimark::app {

namespace {

/** @brief First line of every message; the number is the protocol version. */
constexpr QByteArrayView kProtocolLine{"trimark-open/1"};

} // namespace

QStringList filePathsFromArguments(const QStringList& arguments, const QString& workingDirectory)
{
    QStringList paths;
    const QDir base(workingDirectory);
    for (qsizetype index = 1; index < arguments.size(); ++index) {
        const QString& argument = arguments.at(index);
        if (argument.isEmpty() || argument.startsWith(QLatin1Char('-'))) {
            continue;
        }
        paths.append(QDir::cleanPath(base.absoluteFilePath(argument)));
    }
    return paths;
}

std::optional<QByteArray> encodeOpenMessage(const QStringList& paths)
{
    QByteArray message(kProtocolLine.data(), kProtocolLine.size());
    message.append('\n');
    for (const QString& path : paths) {
        if (path.contains(QLatin1Char('\n')) || path.contains(QChar(u'\0'))) {
            return std::nullopt;
        }
        message.append(path.toUtf8());
        message.append('\n');
    }
    if (message.size() > kMaxOpenMessageBytes) {
        return std::nullopt;
    }
    return message;
}

std::optional<QStringList> decodeOpenMessage(const QByteArray& message)
{
    // Every encoded message ends with a newline; one without it was cut short.
    if (message.size() > kMaxOpenMessageBytes || !message.endsWith('\n')
        || message.contains('\0')) {
        return std::nullopt;
    }

    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString text = decoder.decode(message);
    if (decoder.hasError()) {
        return std::nullopt;
    }

    const QStringList lines = text.split(QLatin1Char('\n'));
    if (lines.isEmpty() || lines.first() != QLatin1StringView(kProtocolLine)) {
        return std::nullopt;
    }

    QStringList paths;
    for (qsizetype index = 1; index < lines.size(); ++index) {
        if (!lines.at(index).isEmpty()) {
            paths.append(lines.at(index));
        }
    }
    return paths;
}

} // namespace trimark::app
