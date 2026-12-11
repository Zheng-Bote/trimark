/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ColourScheme.cpp
 * @brief Pure colour logic for custom preview and editor colours.
 */
#include "core/ColourScheme.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace trimark::core {

namespace {

/** @brief One sRGB channel (0-255) linearised for relative luminance. */
[[nodiscard]] double linearChannel(double channel)
{
    const double value = channel / 255.0;
    if (value <= 0.04045) {
        return value / 12.92;
    }
    return std::pow((value + 0.055) / 1.055, 2.4);
}

/** @brief WCAG 2.x relative luminance of an opaque colour. */
[[nodiscard]] double relativeLuminance(const QColor& colour)
{
    return 0.2126 * linearChannel(colour.redF() * 255.0)
           + 0.7152 * linearChannel(colour.greenF() * 255.0)
           + 0.0722 * linearChannel(colour.blueF() * 255.0);
}

/** @brief The GitHub accent colour for the given background luminance. */
[[nodiscard]] QColor githubAccent(const QColor& background)
{
    if (isDark(background)) {
        return QColor(0x44, 0x93, 0xf8);
    }
    return QColor(0x09, 0x69, 0xda);
}

} // namespace

std::optional<QColor> parseHexColour(QStringView value)
{
    if (value.size() != 7 || value.at(0) != QLatin1Char('#')) {
        return std::nullopt;
    }
    for (qsizetype index = 1; index < value.size(); ++index) {
        const QChar character = value.at(index);
        const bool digit = character >= QLatin1Char('0') && character <= QLatin1Char('9');
        const bool lower = character >= QLatin1Char('a') && character <= QLatin1Char('f');
        const bool upper = character >= QLatin1Char('A') && character <= QLatin1Char('F');
        if (!digit && !lower && !upper) {
            return std::nullopt;
        }
    }
    const QString hex = value.mid(1).toString();
    bool ok = false;
    const uint rgb = hex.toUInt(&ok, 16);
    if (!ok) {
        return std::nullopt;
    }
    return QColor(static_cast<int>((rgb >> 16u) & 0xffu),
                  static_cast<int>((rgb >> 8u) & 0xffu), static_cast<int>(rgb & 0xffu));
}

QString toHex(const QColor& colour)
{
    return colour.name(QColor::HexRgb).toLower();
}

double contrastRatio(const QColor& first, const QColor& second)
{
    const double firstLuminance = relativeLuminance(first);
    const double secondLuminance = relativeLuminance(second);
    const double lighter = std::max(firstLuminance, secondLuminance);
    const double darker = std::min(firstLuminance, secondLuminance);
    return (lighter + 0.05) / (darker + 0.05);
}

bool isDark(const QColor& colour)
{
    return relativeLuminance(colour) < 0.18;
}

QColor mix(const QColor& first, const QColor& second, double amount)
{
    const double clamped = std::clamp(amount, 0.0, 1.0);
    const auto channel = [clamped](int start, int end) {
        return static_cast<int>(std::lround(start + (end - start) * clamped));
    };
    QColor result(channel(first.red(), second.red()), channel(first.green(), second.green()),
                  channel(first.blue(), second.blue()));
    result.setAlpha(255);
    return result;
}

QColor ensureContrast(QColor candidate, const QColor& against, double minimum)
{
    // The palette reaches the page and the editor as 8-bit `#rrggbb`, and Qt
    // draws in 8-bit sRGB. Measure exactly those bytes: a higher-precision
    // intermediate can pass the check and then round below the minimum.
    candidate = QColor(candidate.red(), candidate.green(), candidate.blue());
    if (contrastRatio(candidate, against) >= minimum) {
        return candidate;
    }

    const bool towardsWhite = isDark(against);
    int hue = 0;
    int saturation = 0;
    int lightness = 0;
    int alpha = 255;
    candidate.getHsl(&hue, &saturation, &lightness, &alpha);
    if (hue < 0 || hue > 359) {
        hue = 0;
    }

    constexpr int kSteps = 100;
    const int targetLightness = towardsWhite ? 255 : 0;
    for (int step = 1; step <= kSteps; ++step) {
        const double fraction = static_cast<double>(step) / kSteps;
        const int nextLightness =
            lightness + qRound((targetLightness - lightness) * fraction);
        QColor adjusted = QColor::fromHsl(hue, saturation, nextLightness, 255);
        adjusted = QColor(adjusted.red(), adjusted.green(), adjusted.blue());
        if (contrastRatio(adjusted, against) >= minimum) {
            return adjusted;
        }
    }

    const QColor white(Qt::white);
    const QColor black(Qt::black);
    return contrastRatio(white, against) >= contrastRatio(black, against) ? white : black;
}

PreviewPalette derivePreviewPalette(const QColor& background, const QColor& text)
{
    PreviewPalette palette;
    palette.background = background;
    palette.text = text;
    palette.scheme = isDark(background) ? QStringLiteral("dark") : QStringLiteral("light");

    palette.link = ensureContrast(githubAccent(background), background, 4.5);
    palette.codeBackground = mix(background, text, 0.08);
    palette.codeText = ensureContrast(text, palette.codeBackground, 4.5);
    palette.border = ensureContrast(mix(background, text, 0.25), background, 1.5);
    palette.muted = ensureContrast(mix(text, background, 0.35), background, 4.5);
    return palette;
}

EditorPalette deriveEditorPalette(const QColor& background, const QColor& text)
{
    EditorPalette palette;
    palette.background = background;
    palette.text = text;
    palette.selectionBackground = mix(background, text, 0.30);
    palette.selectionText = ensureContrast(text, palette.selectionBackground, 4.5);
    return palette;
}

PreviewPalette defaultPreviewColours(Theme theme)
{
    if (theme == Theme::Dark) {
        return derivePreviewPalette(QColor(0x0d, 0x11, 0x17), QColor(0xf0, 0xf6, 0xfc));
    }
    return derivePreviewPalette(QColor(0xff, 0xff, 0xff), QColor(0x1f, 0x23, 0x28));
}

} // namespace trimark::core
