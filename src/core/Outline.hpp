/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Outline.hpp
 * @brief Document outline entries and the GitHub-style heading slug.
 */
#pragma once

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringView>

namespace trimark::core {

/**
 * @brief One heading of a document, as the render pass collected it.
 *
 * `line` is 1-based in the document text, `anchor` is the full id the preview
 * uses (`user-content-<slug>`), and `text` is the heading as plain text.
 */
struct OutlineEntry {
    int level{1};
    QString text;
    QString anchor;
    int line{1};

    bool operator==(const OutlineEntry&) const = default;
};

/** @brief The headings of a document in document order. */
using Outline = QList<OutlineEntry>;

/**
 * @brief GitHub-style slug of a heading text.
 *
 * Lower-cases the text, keeps letters, digits, `-` and `_`, turns every space
 * into `-` and drops every other character. Non-ASCII letters such as `ä` stay,
 * so the resulting id needs no escaping. An empty result becomes `heading`; the
 * caller appends `-1`, `-2`, … for repeated slugs.
 */
[[nodiscard]] QString headingSlug(QStringView text);

} // namespace trimark::core

Q_DECLARE_METATYPE(trimark::core::OutlineEntry)
Q_DECLARE_METATYPE(trimark::core::Outline)
