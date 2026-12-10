/**
 * SPDX-License-Identifier: Apache-2.0
 * @file TextCodec.hpp
 * @brief UTF-8 decoding and encoding with BOM and line-ending preservation.
 */
#pragma once

#include "core/Document.hpp"

#include <QByteArray>
#include <QString>

#include <expected>

namespace trimark::core {

/** @brief Result of decoding a byte sequence read from disk. */
struct DecodedText {
    QString text;
    TextFormat format;
    bool readOnly{false};
};

/** @brief Decoding failure that prevents building a document. */
struct DecodeError {
    QString message;
};

/**
 * @brief Stateless UTF-8 codec for document text.
 *
 * Decoding strips a UTF-8 BOM, detects the dominant line ending and normalises
 * the in-memory text to LF. Encoding restores the BOM and the detected line
 * ending. Invalid UTF-8 decodes with replacement characters and marks the
 * result read-only.
 */
class TextCodec {
public:
    TextCodec() = delete;

    /** @brief Decodes @p data into normalised text and its on-disk format. */
    [[nodiscard]] static std::expected<DecodedText, DecodeError> decode(const QByteArray& data);

    /** @brief Encodes @p text using the BOM and line ending recorded in @p format. */
    [[nodiscard]] static QByteArray encode(const QString& text, const TextFormat& format);
};

} // namespace trimark::core
