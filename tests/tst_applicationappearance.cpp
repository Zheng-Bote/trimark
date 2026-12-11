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
#include <QVariant>

using trimark::core::contrastRatio;
using trimark::core::isDark;
using trimark::core::Theme;
using trimark::core::ThemePreference;
using trimark::ui::applyColourScheme;
using trimark::ui::fallbackPalette;

namespace {

/** @brief The property that marks a fallback palette this module installed. */
constexpr auto kFallbackPaletteProperty = "trimarkFallbackPalette";

/** @brief Restores the application palette and colour scheme, also on failure. */
class ApplicationAppearanceGuard {
public:
    ~ApplicationAppearanceGuard()
    {
        QApplication::styleHints()->unsetColorScheme();
        if (qApp != nullptr) {
            qApp->setProperty(kFallbackPaletteProperty, QVariant());
        }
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
    void installedFallbackIsRemembered();
    void darkRequestAppliesADarkPalette();
    void lightRequestAppliesALightPalette();
    void systemRestoresTheOriginalPaletteAndScheme();
    void honouredRequestRemovesTheFallbackPalette();
    void removingTheFallbackClearsItsMarker();
    void systemLeavesAForeignPaletteUntouched();
    void foreignPaletteAfterTheFallbackIsNeverReset();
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

    // Every role the Qt version knows is set in every group, including roles a
    // later Qt version adds: none may fall through to the platform default.
    for (const QPalette& palette : {dark, light}) {
        for (int index = 0; index < QPalette::NColorRoles; ++index) {
            if (index == QPalette::NoRole) {
                continue;
            }
            const auto role = static_cast<QPalette::ColorRole>(index);
            for (const QPalette::ColorGroup group :
                 {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
                QVERIFY(palette.isBrushSet(group, role));
            }
        }
    }
}

// appearance AC-2: TriMark remembers the palette it actually installed, so it can
// tell its own fallback from a palette someone else set. A platform that honours
// the request installs none.
void TestApplicationAppearance::installedFallbackIsRemembered()
{
    const ApplicationAppearanceGuard guard;

    applyColourScheme(ThemePreference::Dark);

    const QVariant stored = qApp->property(kFallbackPaletteProperty);
    if (QApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark) {
        QVERIFY(!stored.isValid());
        return;
    }

    QVERIFY(stored.isValid());
    QCOMPARE(stored.value<QPalette>(), QApplication::palette());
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

// appearance AC-2: a fallback palette installed for an earlier forced theme is
// removed when the next request is honoured, so Dark -> Light on a platform that
// reports the operating system's scheme never keeps the dark fallback. On a
// platform that ignores the request (offscreen) the matching fallback is
// installed instead, which has the requested colours as well.
void TestApplicationAppearance::honouredRequestRemovesTheFallbackPalette()
{
    const ApplicationAppearanceGuard guard;

    // The platform's own scheme makes one request a no-op; install the opposite
    // fallback as TriMark would have for an earlier forced theme.
    const Qt::ColorScheme reported = QApplication::styleHints()->colorScheme();
    const bool requestDark = reported == Qt::ColorScheme::Dark;
    const ThemePreference request =
        requestDark ? ThemePreference::Dark : ThemePreference::Light;
    QApplication::setPalette(fallbackPalette(requestDark ? Theme::Light : Theme::Dark));
    qApp->setProperty(kFallbackPaletteProperty,
                      QVariant::fromValue(QApplication::palette()));

    applyColourScheme(request);

    QCOMPARE(isDark(QApplication::palette().color(QPalette::Window)), requestDark);
    QCOMPARE(isDark(QApplication::palette().color(QPalette::Base)), requestDark);
}

// appearance AC-2: removing a fallback clears the marker that remembers it, so a
// later palette change is not mistaken for TriMark's own.
void TestApplicationAppearance::removingTheFallbackClearsItsMarker()
{
    const ApplicationAppearanceGuard guard;

    // The state a platform that ignored an earlier forced Dark leaves behind.
    QApplication::setPalette(fallbackPalette(Theme::Dark));
    qApp->setProperty(kFallbackPaletteProperty,
                      QVariant::fromValue(QApplication::palette()));

    applyColourScheme(ThemePreference::System);

    QVERIFY(!qApp->property(kFallbackPaletteProperty).isValid());
    QVERIFY(QApplication::palette() != fallbackPalette(Theme::Dark));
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

// appearance AC-2: a palette someone else set after the fallback is never reset,
// even though TriMark still remembers its own palette.
void TestApplicationAppearance::foreignPaletteAfterTheFallbackIsNeverReset()
{
    const ApplicationAppearanceGuard guard;

    QApplication::setPalette(fallbackPalette(Theme::Dark));
    qApp->setProperty(kFallbackPaletteProperty,
                      QVariant::fromValue(QApplication::palette()));

    QPalette foreign = QApplication::palette();
    foreign.setColor(QPalette::Window, QColor(0x12, 0x34, 0x56));
    QApplication::setPalette(foreign);

    applyColourScheme(ThemePreference::System);

    QCOMPARE(QApplication::palette().color(QPalette::Window), QColor(0x12, 0x34, 0x56));
    QVERIFY(!qApp->property(kFallbackPaletteProperty).isValid());
}

QTEST_MAIN(TestApplicationAppearance)
#include "tst_applicationappearance.moc"
