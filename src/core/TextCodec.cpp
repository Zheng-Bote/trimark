/**
 * SPDX-License-Identifier: Apache-2.0
 * @file TextCodec.cpp
 * @brief Implementation of UTF-8 decoding and encoding with format preservation.
 */
#include "core/TextCodec.hpp"

#include <QStringDecoder>

namespace {

constexpr unsigned char kUtf8Bom0 = 0xEF;
constexpr unsigned char kUtf8Bom1 = 0xBB;
constexpr unsigned char kUtf8Bom2 = 0xBF;

[[nodiscard]] bool startsWithUtf8Bom(const QByteArray& data)
{
    if (data.size() < 3) {
        return false;
    }
    return static_cast<unsigned char>(data.at(0)) == kUtf8Bom0
           && static_cast<unsigned char>(data.at(1)) == kUtf8Bom1
           && static_cast<unsigned char>(data.at(2)) == kUtf8Bom2;
}

[[nodiscard]] trimark::core::LineEnding detectLineEnding(const QByteArray& data)
{
    qsizetype crlfCount = 0;
    qsizetype lfCount = 0;
    for (qsizetype index = 0; index < data.size(); ++index) {
        if (data.at(index) != '\n') {
            continue;
        }
        if (index > 0 && data.at(index - 1) == '\r') {
            ++crlfCount;
        } else {
            ++lfCount;
        }
    }
    return crlfCount > lfCount ? trimark::core::LineEnding::CrLf
                               : trimark::core::LineEnding::Lf;
}

} // namespace

namespace trimark::core {

std::expected<DecodedText, DecodeError> TextCodec::decode(const QByteArray& data)
{
    DecodedText result;
    QByteArray payload = data;
    if (startsWithUtf8Bom(payload)) {
        result.format.hasBom = true;
        payload.remove(0, 3);
    }

    result.format.lineEnding = detectLineEnding(payload);

    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    result.text = decoder.decode(payload);
    if (decoder.hasError()) {
        result.readOnly = true;
    }

    result.text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    result.text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return result;
}

QByteArray TextCodec::encode(const QString& text, const TextFormat& format)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    if (format.lineEnding == LineEnding::CrLf) {
        normalized.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));
    }

    QByteArray bytes = normalized.toUtf8();
    if (format.hasBom) {
        bytes.prepend(QByteArray("\xEF\xBB\xBF", 3));
    }
    return bytes;
}

} // namespace trimark::core
