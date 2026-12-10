/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Document.hpp
 * @brief Value type describing a Markdown document and its on-disk format.
 */
#pragma once

#include <QByteArray>
#include <QMetaType>
#include <QString>

namespace trimark::core {

/** @brief Line-ending convention of a document on disk. */
enum class LineEnding {
    Lf,
    CrLf,
};

/** @brief Byte-level formatting that TextCodec restores when encoding. */
struct TextFormat {
    bool hasBom{false};
    LineEnding lineEnding{LineEnding::Lf};

    bool operator==(const TextFormat&) const = default;
};

/** @brief Immutable snapshot of a Markdown document. */
struct Document {
    QString path;
    QString text;
    TextFormat format;
    bool readOnly{false};
    QByteArray diskHash; ///< SHA-256 of the bytes last read from or written to disk.

    bool operator==(const Document&) const = default;
};

} // namespace trimark::core

Q_DECLARE_METATYPE(trimark::core::Document)
