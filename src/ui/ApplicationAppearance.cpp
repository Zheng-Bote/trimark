/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ApplicationAppearance.cpp
 * @brief Implementation of the application-wide colour scheme.
 */
#include "ui/ApplicationAppearance.hpp"

#include "core/ColourScheme.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QVariant>

#include <array>

namespace trimark::ui {

namespace {

/** @brief The application property that marks a fallback palette installed here. */
constexpr auto kFallbackPaletteProperty = "trimarkFallbackPalette";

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

/**
 * @brief The colour of @p role for one group, derived from @p anchors.
 *
 * @p text is the group's text colour, so the disabled group mutes it. A role a
 * later Qt version adds falls through to the neutral default below instead of
 * staying at the platform default.
 */
[[nodiscard]] QColor colourForRole(QPalette::ColorRole role, const PaletteAnchors& anchors,
                                   const QColor& text, bool disabled)
{
    switch (role) {
    case QPalette::Window:
        return anchors.window;
    case QPalette::WindowText:
    case QPalette::Text:
    case QPalette::ButtonText:
    case QPalette::BrightText:
        return text;
    case QPalette::Base:
    case QPalette::ToolTipBase:
        return anchors.base;
    case QPalette::AlternateBase:
        return core::mix(anchors.base, text, 0.04);
    case QPalette::ToolTipText:
        return anchors.text;
    case QPalette::Button:
        return anchors.button;
    case QPalette::Link:
        return anchors.link;
    case QPalette::LinkVisited:
        return core::mix(anchors.link, anchors.text, 0.30);
    case QPalette::Highlight:
        return disabled ? core::mix(anchors.highlight, anchors.window, 0.50) : anchors.highlight;
    case QPalette::HighlightedText:
        return anchors.highlightedText;
    case QPalette::PlaceholderText:
        return core::mix(text, anchors.base, 0.40);
    case QPalette::Light:
        return core::mix(anchors.window, anchors.text, 0.30);
    case QPalette::Midlight:
        return core::mix(anchors.window, anchors.text, 0.15);
    case QPalette::Dark:
        return core::mix(anchors.window, anchors.text, 0.55);
    case QPalette::Mid:
        return core::mix(anchors.window, anchors.text, 0.40);
    case QPalette::Shadow:
        return core::mix(anchors.window, anchors.text, 0.75);
    case QPalette::Accent:
        return anchors.highlight;
    case QPalette::NoRole:
    case QPalette::NColorRoles:
        break;
    }
    return core::mix(anchors.window, text, 0.50);
}

/** @brief A palette with every role in every group, derived from @p theme. */
[[nodiscard]] QPalette buildPalette(core::Theme theme)
{
    const PaletteAnchors anchors = anchorsFor(theme);
    const QColor disabledText = core::mix(anchors.text, anchors.window, 0.55);

    QPalette palette;
    for (const QPalette::ColorGroup group : kColourGroups) {
        const bool disabled = group == QPalette::Disabled;
        const QColor text = disabled ? disabledText : anchors.text;
        // Every known role, without a hard-coded list: a role added by a later
        // Qt version gets the default mapping above instead of being skipped.
        for (int index = 0; index < QPalette::NColorRoles; ++index) {
            const auto role = static_cast<QPalette::ColorRole>(index);
            if (role == QPalette::NoRole) {
                continue;
            }
            palette.setColor(group, role, colourForRole(role, anchors, text, disabled));
        }
    }
    return palette;
}

/** @brief Installs @p theme as the application palette and remembers it. */
void installFallbackPalette(core::Theme theme)
{
    QApplication::setPalette(buildPalette(theme));
    QObject* application = QCoreApplication::instance();
    if (application == nullptr) {
        return;
    }
    // The style may polish a palette while it is applied, so what is remembered
    // is the palette the application reports, not the one that was passed in.
    application->setProperty(kFallbackPaletteProperty,
                             QVariant::fromValue(QApplication::palette()));
}

/**
 * @brief Removes the fallback palette installed here, if it is still current.
 *
 * Only a palette that is still exactly the remembered one is reset: a palette
 * someone else set afterwards stays untouched. The marker is cleared in either
 * case, because it belongs to exactly one installed palette.
 */
void removeFallbackPalette()
{
    QObject* application = QCoreApplication::instance();
    if (application == nullptr) {
        return;
    }
    const QVariant stored = application->property(kFallbackPaletteProperty);
    application->setProperty(kFallbackPaletteProperty, QVariant());
    if (!stored.canConvert<QPalette>()) {
        return;
    }
    if (stored.value<QPalette>() == QApplication::palette()) {
        QApplication::setPalette(QPalette());
    }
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
        removeFallbackPalette();
        return;
    }

    const core::Theme theme =
        preference == core::ThemePreference::Light ? core::Theme::Light : core::Theme::Dark;
    const Qt::ColorScheme requested = theme == core::Theme::Light ? Qt::ColorScheme::Light
                                                                  : Qt::ColorScheme::Dark;
    hints->setColorScheme(requested);
    if (hints->colorScheme() == requested) {
        // The platform honoured the request. A fallback installed for an earlier
        // forced theme (or for the same theme before the OS scheme changed)
        // would otherwise stay on top of the platform palette after switching.
        removeFallbackPalette();
        return;
    }

    // The platform ignored the request (some Linux themes and the offscreen
    // platform): force the colours through a complete application palette.
    installFallbackPalette(theme);
}

} // namespace trimark::ui
