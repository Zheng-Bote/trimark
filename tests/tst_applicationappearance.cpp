/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_applicationappearance.cpp
 * @brief Tests for the application-wide colour scheme.
 */
#include "core/ColourScheme.hpp"
#include "core/Theme.hpp"
#include "ui/ApplicationAppearance.hpp"

#include <QApplication>
#include <QColor>
#include <QPalette>
#include <QStyleHints>
#include <QTest>

using trimark::core::contrastRatio;
using trimark::core::isDark;
using trimark::core::Theme;
using trimark::core::ThemePreference;
using trimark::ui::applyColourScheme;
using trimark::ui::fallbackPalette;

namespace {

/** @brief Restores the application palette and colour scheme, also on failure. */
class ApplicationAppearanceGuard {
public:
    ~ApplicationAppearanceGuard()
    {
        QApplication::styleHints()->unsetColorScheme();
        QApplication::setPalette(original_);
    }

private:
    const QPalette original_ = QApplication::palette();
};

} // namespace

class TestApplicationAppearance : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void fallbackPalettesCoverBothThemes();
    void darkRequestAppliesADarkPalette();
    void lightRequestAppliesALightPalette();
    void systemRestoresTheOriginalPaletteAndScheme();
    void systemLeavesAForeignPaletteUntouched();
};

// appearance AC-1: the fallback palettes paint a dark and a light interface with
// a text colour that is readable on the window and base colours, and they set
// every role in every group.
void TestApplicationAppearance::fallbackPalettesCoverBothThemes()
{
    const QPalette dark = fallbackPalette(Theme::Dark);
    const QPalette light = fallbackPalette(Theme::Light);

    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        QVERIFY(isDark(dark.color(group, QPalette::Window)));
        QVERIFY(isDark(dark.color(group, QPalette::Base)));
        QVERIFY(!isDark(dark.color(group, QPalette::Text)));

        QVERIFY(!isDark(light.color(group, QPalette::Window)));
        QVERIFY(!isDark(light.color(group, QPalette::Base)));
        QVERIFY(isDark(light.color(group, QPalette::Text)));
    }

    QVERIFY(contrastRatio(dark.color(QPalette::Active, QPalette::Text),
                          dark.color(QPalette::Active, QPalette::Window))
            >= 7.0);
    QVERIFY(contrastRatio(light.color(QPalette::Active, QPalette::Text),
                          light.color(QPalette::Active, QPalette::Window))
            >= 7.0);

    // The disabled text is muted but different from the enabled one.
    QVERIFY(dark.color(QPalette::Disabled, QPalette::Text)
            != dark.color(QPalette::Active, QPalette::Text));
    QVERIFY(light.color(QPalette::Disabled, QPalette::Text)
            != light.color(QPalette::Active, QPalette::Text));

    // Every role has a value of its own instead of the default black: buttons,
    // links and the highlight are distinct from the window and text anchors.
    for (const QPalette& palette : {dark, light}) {
        QVERIFY(palette.color(QPalette::Active, QPalette::Button)
                != palette.color(QPalette::Active, QPalette::Window));
        QVERIFY(palette.color(QPalette::Active, QPalette::Link)
                != palette.color(QPalette::Active, QPalette::Text));
        QVERIFY(palette.color(QPalette::Active, QPalette::Highlight)
                != palette.color(QPalette::Active, QPalette::Window));
        QVERIFY(palette.color(QPalette::Active, QPalette::PlaceholderText)
                != palette.color(QPalette::Active, QPalette::Text));
        QVERIFY(palette.color(QPalette::Active, QPalette::Accent)
                != palette.color(QPalette::Active, QPalette::Window));
    }
}

// appearance AC-1: "Dark" makes the application palette dark, either through the
// honoured QStyleHints request or through the fallback palette.
void TestApplicationAppearance::darkRequestAppliesADarkPalette()
{
    const ApplicationAppearanceGuard guard;

    applyColourScheme(ThemePreference::Dark);

    const QPalette palette = QApplication::palette();
    QVERIFY(isDark(palette.color(QPalette::Window)));
    QVERIFY(isDark(palette.color(QPalette::Base)));
    QVERIFY(!isDark(palette.color(QPalette::Text)));
    QVERIFY(contrastRatio(palette.color(QPalette::Text), palette.color(QPalette::Base)) >= 7.0);

    // Either the platform honoured the request or the fallback palette is in
    // effect; nothing else can produce this palette.
    QVERIFY(QApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark
            || palette == fallbackPalette(Theme::Dark));
}

// appearance AC-1: "Light" makes the application palette light, either through
// the honoured QStyleHints request or through the fallback palette.
void TestApplicationAppearance::lightRequestAppliesALightPalette()
{
    const ApplicationAppearanceGuard guard;

    applyColourScheme(ThemePreference::Light);

    const QPalette palette = QApplication::palette();
    QVERIFY(!isDark(palette.color(QPalette::Window)));
    QVERIFY(!isDark(palette.color(QPalette::Base)));
    QVERIFY(isDark(palette.color(QPalette::Text)));
    QVERIFY(contrastRatio(palette.color(QPalette::Text), palette.color(QPalette::Base)) >= 7.0);

    QVERIFY(QApplication::styleHints()->colorScheme() == Qt::ColorScheme::Light
            || palette == fallbackPalette(Theme::Light));
}

// appearance AC-2: switching from Light or Dark back to System restores the
// original application palette and leaves no forced colour scheme behind.
void TestApplicationAppearance::systemRestoresTheOriginalPaletteAndScheme()
{
    const ApplicationAppearanceGuard guard;
    const QPalette original = QApplication::palette();
    const Qt::ColorScheme originalScheme = QApplication::styleHints()->colorScheme();

    for (const ThemePreference forced : {ThemePreference::Dark, ThemePreference::Light}) {
        applyColourScheme(forced);
        applyColourScheme(ThemePreference::System);

        QVERIFY(QApplication::palette() == original);
        QVERIFY(QApplication::styleHints()->colorScheme() == originalScheme);
    }
}

// appearance AC-2: System only removes a fallback palette it installed itself; an
// explicit palette set by someone else stays.
void TestApplicationAppearance::systemLeavesAForeignPaletteUntouched()
{
    const ApplicationAppearanceGuard guard;

    QPalette foreign = QApplication::palette();
    foreign.setColor(QPalette::Window, QColor(0x12, 0x34, 0x56));
    foreign.setColor(QPalette::WindowText, QColor(0xfe, 0xdc, 0xba));
    QApplication::setPalette(foreign);

    applyColourScheme(ThemePreference::System);

    QCOMPARE(QApplication::palette().color(QPalette::Window), QColor(0x12, 0x34, 0x56));
    QCOMPARE(QApplication::palette().color(QPalette::WindowText), QColor(0xfe, 0xdc, 0xba));
}

QTEST_MAIN(TestApplicationAppearance)
#include "tst_applicationappearance.moc"
