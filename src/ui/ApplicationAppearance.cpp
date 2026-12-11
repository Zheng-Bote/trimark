/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ApplicationAppearance.cpp
 * @brief Implementation of the application-wide colour scheme.
 */
#include "ui/ApplicationAppearance.hpp"

#include "core/ColourScheme.hpp"

#include <QApplication>
#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>

#include <array>

namespace trimark::ui {

namespace {

/** @brief The anchors every role of one fallback palette is derived from. */
struct PaletteAnchors {
    QColor window;
    QColor base;
    QColor text;
    QColor button;
    QColor link;
    QColor highlight;
    QColor highlightedText;
};

[[nodiscard]] PaletteAnchors anchorsFor(core::Theme theme)
{
    if (theme == core::Theme::Dark) {
        return {QColor(0x0d, 0x11, 0x17), QColor(0x0d, 0x11, 0x17), QColor(0xf0, 0xf6, 0xfc),
                QColor(0x16, 0x1b, 0x22), QColor(0x44, 0x93, 0xf8), QColor(0x1f, 0x6f, 0xeb),
                QColor(0xff, 0xff, 0xff)};
    }
    return {QColor(0xff, 0xff, 0xff), QColor(0xff, 0xff, 0xff), QColor(0x1f, 0x23, 0x28),
            QColor(0xf6, 0xf8, 0xfa), QColor(0x09, 0x69, 0xda), QColor(0x09, 0x69, 0xda),
            QColor(0xff, 0xff, 0xff)};
}

constexpr std::array<QPalette::ColorGroup, 3> kColourGroups{QPalette::Active, QPalette::Inactive,
                                                            QPalette::Disabled};

constexpr std::array<QPalette::ColorRole, 21> kColourRoles{
    QPalette::WindowText,     QPalette::Window,          QPalette::Base,
    QPalette::AlternateBase,  QPalette::ToolTipBase,     QPalette::ToolTipText,
    QPalette::Text,           QPalette::Button,          QPalette::ButtonText,
    QPalette::BrightText,     QPalette::Link,            QPalette::LinkVisited,
    QPalette::Highlight,      QPalette::HighlightedText, QPalette::PlaceholderText,
    QPalette::Light,          QPalette::Midlight,        QPalette::Dark,
    QPalette::Mid,            QPalette::Shadow,          QPalette::Accent,
};

/** @brief A palette with every role in every group, derived from @p theme. */
[[nodiscard]] QPalette buildPalette(core::Theme theme)
{
    const PaletteAnchors anchors = anchorsFor(theme);
    const QColor disabledText = core::mix(anchors.text, anchors.window, 0.55);

    QPalette palette;
    for (const QPalette::ColorGroup group : kColourGroups) {
        const bool disabled = group == QPalette::Disabled;
        const QColor& text = disabled ? disabledText : anchors.text;
        for (const QPalette::ColorRole role : kColourRoles) {
            QColor colour;
            switch (role) {
            case QPalette::Window:
                colour = anchors.window;
                break;
            case QPalette::WindowText:
            case QPalette::Text:
            case QPalette::ButtonText:
            case QPalette::BrightText:
                colour = text;
                break;
            case QPalette::Base:
            case QPalette::ToolTipBase:
                colour = anchors.base;
                break;
            case QPalette::AlternateBase:
                colour = core::mix(anchors.base, anchors.text, 0.04);
                break;
            case QPalette::ToolTipText:
                colour = anchors.text;
                break;
            case QPalette::Button:
                colour = anchors.button;
                break;
            case QPalette::Link:
                colour = anchors.link;
                break;
            case QPalette::LinkVisited:
                colour = core::mix(anchors.link, anchors.text, 0.30);
                break;
            case QPalette::Highlight:
                colour = disabled ? core::mix(anchors.highlight, anchors.window, 0.50)
                                  : anchors.highlight;
                break;
            case QPalette::HighlightedText:
                colour = anchors.highlightedText;
                break;
            case QPalette::PlaceholderText:
                colour = core::mix(text, anchors.base, 0.40);
                break;
            case QPalette::Light:
                colour = core::mix(anchors.window, anchors.text, 0.30);
                break;
            case QPalette::Midlight:
                colour = core::mix(anchors.window, anchors.text, 0.15);
                break;
            case QPalette::Dark:
                colour = core::mix(anchors.window, anchors.text, 0.55);
                break;
            case QPalette::Mid:
                colour = core::mix(anchors.window, anchors.text, 0.40);
                break;
            case QPalette::Shadow:
                colour = core::mix(anchors.window, anchors.text, 0.75);
                break;
            case QPalette::Accent:
                colour = anchors.highlight;
                break;
            case QPalette::NoRole:
            case QPalette::NColorRoles:
                continue;
            }
            palette.setColor(group, role, colour);
        }
    }
    return palette;
}

/** @brief True when @p palette is one of the two fallback palettes. */
[[nodiscard]] bool isFallbackPalette(const QPalette& palette)
{
    return palette == buildPalette(core::Theme::Light)
           || palette == buildPalette(core::Theme::Dark);
}

} // namespace

QPalette fallbackPalette(core::Theme theme)
{
    return buildPalette(theme);
}

void applyColourScheme(core::ThemePreference preference)
{
    QStyleHints* hints = QGuiApplication::styleHints();
    if (hints == nullptr) {
        return;
    }

    if (preference == core::ThemePreference::System) {
        hints->unsetColorScheme();
        // Only remove an explicit palette that came from here: a palette the
        // platform or the user set is never reset.
        if (isFallbackPalette(QApplication::palette())) {
            QApplication::setPalette(QPalette());
        }
        return;
    }

    const core::Theme theme =
        preference == core::ThemePreference::Light ? core::Theme::Light : core::Theme::Dark;
    const Qt::ColorScheme requested = theme == core::Theme::Light ? Qt::ColorScheme::Light
                                                                  : Qt::ColorScheme::Dark;
    hints->setColorScheme(requested);
    if (hints->colorScheme() == requested) {
        return;
    }

    // The platform ignored the request (some Linux themes and the offscreen
    // platform): force the colours through a complete application palette.
    QApplication::setPalette(buildPalette(theme));
}

} // namespace trimark::ui
