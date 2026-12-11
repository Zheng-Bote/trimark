/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ColourScheme.hpp
 * @brief Pure colour logic for custom preview and editor colours.
 */
#pragma once

#include "core/Theme.hpp"

#include <QColor>
#include <QMetaType>
#include <QString>
#include <QStringView>

#include <optional>

namespace trimark::core {

/**
 * @brief The user's colour choice for one panel.
 *
 * Each colour is optional; a panel with only one colour set falls back to its
 * own default for the other one. The struct is empty when both are unset.
 */
struct CustomColours {
    std::optional<QColor> background; ///< Chosen background colour.
    std::optional<QColor> text;       ///< Chosen text colour.

    /** @brief True when neither colour is set. */
    [[nodiscard]] bool isEmpty() const noexcept
    {
        return !background.has_value() && !text.has_value();
    }

    bool operator==(const CustomColours&) const = default;
};

/** @brief The panel a colour choice belongs to. */
enum class ColourTarget {
    Preview, ///< The Markdown preview.
    Editor,  ///< The source editor.
};

/** @brief Every colour the preview needs for one custom scheme. */
struct PreviewPalette {
    QColor background;
    QColor text;
    QColor link;
    QColor codeBackground;
    QColor codeText;
    QColor border;
    QColor muted;
    QString scheme; ///< `dark` or `light`, derived from the background.
};

/** @brief Every colour the source editor needs for one custom scheme. */
struct EditorPalette {
    QColor background;
    QColor text;
    QColor selectionBackground;
    QColor selectionText;
};

/**
 * @brief Parses exactly `#RRGGBB` (case-insensitive) into an opaque QColor.
 * @return The colour, or std::nullopt for anything else.
 */
[[nodiscard]] std::optional<QColor> parseHexColour(QStringView value);

/** @brief Lower-case `#rrggbb` for @p colour. */
[[nodiscard]] QString toHex(const QColor& colour);

/** @brief WCAG 2.x contrast ratio of two colours, range 1 to 21. */
[[nodiscard]] double contrastRatio(const QColor& first, const QColor& second);

/** @brief True when the relative luminance of @p colour is below 0.18. */
[[nodiscard]] bool isDark(const QColor& colour);

/**
 * @brief Linear sRGB mix of @p first and @p second, @p amount 0 to 1.
 *
 * `amount == 0` yields @p first, `amount == 1` yields @p second.
 */
[[nodiscard]] QColor mix(const QColor& first, const QColor& second, double amount);

/**
 * @brief Moves @p candidate in HSL lightness until it reaches @p minimum.
 *
 * The direction is away from @p against: towards white on dark backgrounds and
 * towards black on light backgrounds. If no step reaches the minimum, black or
 * white is returned, whichever contrasts more with @p against.
 */
[[nodiscard]] QColor ensureContrast(QColor candidate, const QColor& against, double minimum);

/** @brief Derives the whole preview palette from a background and text colour. */
[[nodiscard]] PreviewPalette derivePreviewPalette(const QColor& background,
                                                  const QColor& text);

/** @brief Derives the editor palette from a background and text colour. */
[[nodiscard]] EditorPalette deriveEditorPalette(const QColor& background, const QColor& text);

/** @brief The GitHub canvas and foreground colours of @p theme, fully derived. */
[[nodiscard]] PreviewPalette defaultPreviewColours(Theme theme);

} // namespace trimark::core

Q_DECLARE_METATYPE(trimark::core::CustomColours)
Q_DECLARE_METATYPE(trimark::core::ColourTarget)
