/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Outline.cpp
 * @brief Implementation of the GitHub-style heading slug.
 */
#include "core/Outline.hpp"

#include <QLatin1Char>

namespace trimark::core {

QString headingSlug(QStringView text)
{
    QString slug;
    slug.reserve(text.size());
    const QString lowered = text.toString().toLower();
    for (const QChar character : lowered) {
        if (character.isLetterOrNumber() || character == QLatin1Char('-')
            || character == QLatin1Char('_')) {
            slug.append(character);
        } else if (character.isSpace()) {
            slug.append(QLatin1Char('-'));
        }
    }
    if (slug.isEmpty()) {
        return QStringLiteral("heading");
    }
    return slug;
}

} // namespace trimark::core
