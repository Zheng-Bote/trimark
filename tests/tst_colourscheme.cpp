/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_colourscheme.cpp
 * @brief Tests for the pure custom colour logic.
 */
#include "core/ColourScheme.hpp"
#include "core/Theme.hpp"

#include <QColor>
#include <QString>
#include <QTest>

#include <cmath>
#include <vector>

using trimark::core::contrastRatio;
using trimark::core::CustomColours;
using trimark::core::defaultPreviewColours;
using trimark::core::deriveEditorPalette;
using trimark::core::derivePreviewPalette;
using trimark::core::EditorPalette;
using trimark::core::ensureContrast;
using trimark::core::isDark;
using trimark::core::mix;
using trimark::core::parseHexColour;
using trimark::core::PreviewPalette;
using trimark::core::Theme;
using trimark::core::toHex;

namespace {

/**
 * @brief A fixed set of backgrounds and text colours for the contrast grid.
 *
 * Includes black with green, white with black, mid greys and saturated hues.
 */
[[nodiscard]] std::vector<QColor> colourGrid()
{
    return {
        QColor(0x00, 0x00, 0x00), QColor(0xff, 0xff, 0xff), QColor(0x0d, 0x11, 0x17),
        QColor(0xf0, 0xf6, 0xfc), QColor(0x1f, 0x23, 0x28), QColor(0x77, 0x77, 0x77),
        QColor(0x88, 0x88, 0x88), QColor(0x40, 0x40, 0x40), QColor(0xe0, 0xe0, 0xe0),
        QColor(0xff, 0x00, 0x00), QColor(0x00, 0xff, 0x00), QColor(0x00, 0x00, 0xff),
        QColor(0xff, 0xff, 0x00), QColor(0x00, 0xff, 0xff), QColor(0xff, 0x00, 0xff),
        QColor(0x33, 0x66, 0x99), QColor(0x99, 0xcc, 0xff), QColor(0x11, 0x22, 0x33),
        QColor(0x09, 0x69, 0xda), QColor(0x44, 0x93, 0xf8),
    };
}

} // namespace

class TestColourScheme : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void parsesOnlyOpaqueSixDigitHex();
    void printsLowercaseHex();
    void contrastFollowsWcag();
    void detectsDarkColours();
    void mixIsLinearInSrgb();
    void ensureContrastReachesTheMinimum();
    void defaultsFollowTheTheme();
    void derivedPreviewColoursMeetContrastOnTheGrid();
    void derivedEditorSelectionMeetsContrastOnTheGrid();
};

// custom-colours AC-9: only exactly six hex digits after '#' are a valid stored
// colour; anything else counts as unset.
void TestColourScheme::parsesOnlyOpaqueSixDigitHex()
{
    const auto black = parseHexColour(QStringLiteral("#000000"));
    QVERIFY(black.has_value());
    QCOMPARE(toHex(*black), QStringLiteral("#000000"));

    const auto mixedCase = parseHexColour(QStringLiteral("#AaB0cC"));
    QVERIFY(mixedCase.has_value());
    QCOMPARE(toHex(*mixedCase), QStringLiteral("#aab0cc"));

    const auto green = parseHexColour(QStringLiteral("#00ff00"));
    QVERIFY(green.has_value());
    QCOMPARE(green->alpha(), 255);

    for (const QString& invalid :
         {QString(), QStringLiteral("red"), QStringLiteral("#12345"),
          QStringLiteral("#1234567"), QStringLiteral("#ggg000"), QStringLiteral("000000"),
          QStringLiteral("#00ff0"), QStringLiteral("red;} body{display:none"),
          QStringLiteral("#00ff00ff"), QStringLiteral(" #000000")}) {
        QVERIFY2(!parseHexColour(invalid).has_value(), qPrintable(invalid));
    }
}

// custom-colours AC-10: the only form that reaches the page is the lower-case
// #rrggbb produced by toHex, never user text.
void TestColourScheme::printsLowercaseHex()
{
    QCOMPARE(toHex(QColor(0xab, 0xcd, 0xef)), QStringLiteral("#abcdef"));
    QCOMPARE(toHex(QColor(Qt::white)), QStringLiteral("#ffffff"));
    QCOMPARE(toHex(QColor(Qt::black)), QStringLiteral("#000000"));
}

// custom-colours AC-4: contrast follows the WCAG 2.x formula.
void TestColourScheme::contrastFollowsWcag()
{
    QCOMPARE(contrastRatio(QColor(Qt::black), QColor(Qt::white)), 21.0);
    QCOMPARE(contrastRatio(QColor(Qt::white), QColor(Qt::black)), 21.0);
    QCOMPARE(contrastRatio(QColor(Qt::black), QColor(Qt::black)), 1.0);
    QVERIFY(std::abs(contrastRatio(QColor(QStringLiteral("#777777")),
                                   QColor(Qt::white))
                     - 4.478) < 0.01);
}

// custom-colours AC-5: the theme scheme follows the background luminance.
void TestColourScheme::detectsDarkColours()
{
    QVERIFY(isDark(QColor(Qt::black)));
    QVERIFY(isDark(QColor(QStringLiteral("#0d1117"))));
    QVERIFY(!isDark(QColor(Qt::white)));
    QVERIFY(!isDark(QColor(QStringLiteral("#f0f6fc"))));
}

// custom-colours AC-4: the helper mix is linear in sRGB and clamped.
void TestColourScheme::mixIsLinearInSrgb()
{
    QCOMPARE(toHex(mix(QColor(Qt::black), QColor(Qt::white), 0.0)), QStringLiteral("#000000"));
    QCOMPARE(toHex(mix(QColor(Qt::black), QColor(Qt::white), 1.0)), QStringLiteral("#ffffff"));
    QCOMPARE(toHex(mix(QColor(Qt::black), QColor(Qt::white), 0.5)), QStringLiteral("#808080"));
    QCOMPARE(toHex(mix(QColor(0x10, 0x20, 0x30), QColor(0x10, 0x20, 0x30), 1.0)),
             QStringLiteral("#102030"));
}

// custom-colours AC-4: ensureContrast keeps a passing colour and moves a failing
// one away from the background until the minimum holds.
void TestColourScheme::ensureContrastReachesTheMinimum()
{
    const QColor white(Qt::white);
    const QColor black(Qt::black);

    QCOMPARE(toHex(ensureContrast(black, white, 4.5)), QStringLiteral("#000000"));
    QVERIFY(contrastRatio(ensureContrast(QColor(QStringLiteral("#777777")), black, 4.5), black)
            >= 4.5);
    QVERIFY(contrastRatio(ensureContrast(QColor(QStringLiteral("#888888")), white, 4.5), white)
            >= 4.5);
    QVERIFY(contrastRatio(ensureContrast(QColor(QStringLiteral("#0969da")), white, 4.5), white)
            >= 4.5);

    // An unreachable minimum ends at whichever of black or white contrasts more.
    const QColor fallback = ensureContrast(QColor(QStringLiteral("#777777")), white, 22.0);
    QVERIFY(fallback == white || fallback == black);
    QVERIFY(contrastRatio(fallback, white) >= 4.5);
}

// custom-colours AC-3: the preview defaults are the GitHub theme colours and
// their derived palette for the matching scheme.
void TestColourScheme::defaultsFollowTheTheme()
{
    const PreviewPalette light = defaultPreviewColours(Theme::Light);
    QCOMPARE(toHex(light.background), QStringLiteral("#ffffff"));
    QCOMPARE(toHex(light.text), QStringLiteral("#1f2328"));
    QCOMPARE(light.scheme, QStringLiteral("light"));

    const PreviewPalette dark = defaultPreviewColours(Theme::Dark);
    QCOMPARE(toHex(dark.background), QStringLiteral("#0d1117"));
    QCOMPARE(toHex(dark.text), QStringLiteral("#f0f6fc"));
    QCOMPARE(dark.scheme, QStringLiteral("dark"));
}

// custom-colours AC-4: for every pair of user colours whose own contrast is at
// least 4.5:1, every derived text colour keeps 4.5:1 against what it is drawn
// on and the border keeps 1.5:1 against the background. The palette reaches the
// page as lower-case `#rrggbb`, so every check runs on the colour after the
// toHex/parseHexColour round trip.
void TestColourScheme::derivedPreviewColoursMeetContrastOnTheGrid()
{
    const auto published = [](const QColor& colour) {
        return parseHexColour(toHex(colour)).value_or(QColor());
    };

    int testedPairs = 0;
    const auto checkPair = [&published, &testedPairs](const QColor& background,
                                                      const QColor& text) {
        ++testedPairs;
        const PreviewPalette palette = derivePreviewPalette(background, text);
        QCOMPARE(palette.background, background);
        QCOMPARE(palette.text, text);
        QCOMPARE(palette.scheme,
                 isDark(background) ? QStringLiteral("dark") : QStringLiteral("light"));

        const QColor pageBackground = published(palette.background);
        QVERIFY2(contrastRatio(published(palette.link), pageBackground) >= 4.5,
                 qPrintable(toHex(background) + QStringLiteral(" / ")
                            + toHex(palette.link)));
        QVERIFY2(contrastRatio(published(palette.codeText), published(palette.codeBackground))
                     >= 4.5,
                 qPrintable(toHex(palette.codeBackground) + QStringLiteral(" / ")
                            + toHex(palette.codeText)));
        QVERIFY2(contrastRatio(published(palette.muted), pageBackground) >= 4.5,
                 qPrintable(toHex(background) + QStringLiteral(" / ")
                            + toHex(palette.muted)));
        QVERIFY2(contrastRatio(published(palette.border), pageBackground) >= 1.5,
                 qPrintable(toHex(background) + QStringLiteral(" / ")
                            + toHex(palette.border)));
    };

    for (const QColor& background : colourGrid()) {
        for (const QColor& text : colourGrid()) {
            if (contrastRatio(background, text) >= 4.5) {
                checkPair(background, text);
            }
        }
    }

    // These pairs only fell below the minimum after the 8-bit rounding in
    // ensureContrast, so they stay as explicit rows.
    checkPair(QColor(QStringLiteral("#e0e0e0")), QColor(QStringLiteral("#000000")));
    checkPair(QColor(QStringLiteral("#0d1117")), QColor(QStringLiteral("#4493f8")));
    checkPair(QColor(QStringLiteral("#336699")), QColor(QStringLiteral("#ffffff")));
    checkPair(QColor(QStringLiteral("#0d1117")), QColor(QStringLiteral("#888888")));

    QVERIFY(testedPairs > 50);
}

// custom-colours AC-6: for every pair of user colours whose own contrast is at
// least 4.5:1, the selection text stays readable on the derived selection.
void TestColourScheme::derivedEditorSelectionMeetsContrastOnTheGrid()
{
    int testedPairs = 0;
    for (const QColor& background : colourGrid()) {
        for (const QColor& text : colourGrid()) {
            if (contrastRatio(background, text) < 4.5) {
                continue;
            }
            ++testedPairs;

            const EditorPalette palette = deriveEditorPalette(background, text);
            QCOMPARE(palette.background, background);
            QCOMPARE(palette.text, text);
            QVERIFY2(contrastRatio(palette.selectionText, palette.selectionBackground) >= 4.5,
                     qPrintable(toHex(palette.selectionBackground) + QStringLiteral(" / ")
                                + toHex(palette.selectionText)));
            QVERIFY(palette.selectionBackground != palette.background);
        }
    }
    QVERIFY(testedPairs > 50);
}

QTEST_MAIN(TestColourScheme)
#include "tst_colourscheme.moc"
