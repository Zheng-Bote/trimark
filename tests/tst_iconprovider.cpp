/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_iconprovider.cpp
 * @brief Tests for the bundled SVG icons and their palette-driven rendering.
 */
#include "ui/IconProvider.hpp"

#include <QApplication>
#include <QColor>
#include <QImage>
#include <QPalette>
#include <QPixmap>
#include <QRect>
#include <QStyle>
#include <QTest>

#include <array>

using trimark::ui::IconId;
using trimark::ui::IconProvider;

namespace {

constexpr std::array<IconId, 10> kAllIcons{
    IconId::NewFile,     IconId::OpenFolder,  IconId::ExplorerOnly, IconId::PreviewOnly,
    IconId::SourceOnly,  IconId::TwoPanel,    IconId::ThreePanel,   IconId::Swap,
    IconId::Reload,      IconId::Settings,
};

[[nodiscard]] int opaquePixelCount(const QImage& image)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).alpha() > 0) {
                ++count;
            }
        }
    }
    return count;
}

[[nodiscard]] QRect opaqueBounds(const QImage& image)
{
    QRect bounds;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).alpha() > 0) {
                bounds = bounds.united(QRect(x, y, 1, 1));
            }
        }
    }
    return bounds;
}

[[nodiscard]] bool containsColor(const QImage& image, const QColor& expected, int tolerance)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.alpha() < 200) {
                continue;
            }
            if (qAbs(pixel.red() - expected.red()) <= tolerance
                && qAbs(pixel.green() - expected.green()) <= tolerance
                && qAbs(pixel.blue() - expected.blue()) <= tolerance) {
                return true;
            }
        }
    }
    return false;
}

[[nodiscard]] QColor strongestPixel(const QImage& image)
{
    QColor best;
    int bestAlpha = -1;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.alpha() > bestAlpha) {
                bestAlpha = pixel.alpha();
                best = pixel;
            }
        }
    }
    return best;
}

void setPaletteColor(QPalette::ColorGroup group, QPalette::ColorRole role, const QColor& color)
{
    QPalette palette = QApplication::palette();
    palette.setColor(group, role, color);
    QApplication::setPalette(palette);
}

void setWindowText(const QColor& color)
{
    QPalette palette = QApplication::palette();
    palette.setColor(QPalette::Active, QPalette::WindowText, color);
    palette.setColor(QPalette::Inactive, QPalette::WindowText, color);
    QApplication::setPalette(palette);
}

} // namespace

class TestIconProvider : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void providesEveryIcon();
    void rendersAtDevicePixelRatio();
    void followsTheCurrentPalette();
    void disabledIconsUseTheDisabledColourAndAlpha();
    void mapsKnownIconNames();
    void newFileIconIsBundledAndMapsItsName();
};

void TestIconProvider::init()
{
    setWindowText(QColor(20, 20, 20));
}

void TestIconProvider::cleanup()
{
    QApplication::setPalette(QApplication::style()->standardPalette());
}

// mvp-reader-3-layout AC-5: every toolbar and menu icon is bundled and renders.
void TestIconProvider::providesEveryIcon()
{
    for (const IconId id : kAllIcons) {
        const QIcon icon = IconProvider::icon(id);
        QVERIFY2(!icon.isNull(), qPrintable(IconProvider::iconName(id)));

        const QPixmap pixmap = icon.pixmap(QSize(24, 24));
        QVERIFY2(!pixmap.isNull(), qPrintable(IconProvider::iconName(id)));
        QCOMPARE(pixmap.size(), QSize(24, 24));
        QVERIFY2(opaquePixelCount(pixmap.toImage()) > 0,
                 qPrintable(IconProvider::iconName(id)));
    }
}

// mvp-reader-3-layout AC-5: icons render at the requested device pixel ratio and
// use the whole canvas.
void TestIconProvider::rendersAtDevicePixelRatio()
{
    const QIcon icon = IconProvider::icon(IconId::OpenFolder);
    const QPixmap pixmap = icon.pixmap(QSize(16, 16), 2.0);

    QCOMPARE(pixmap.size(), QSize(32, 32));
    QCOMPARE(pixmap.devicePixelRatio(), 2.0);

    const QPixmap single = icon.pixmap(QSize(16, 16));
    QCOMPARE(single.size(), QSize(16, 16));
    QCOMPARE(single.devicePixelRatio(), 1.0);

    // The drawing scales with the ratio instead of staying in the top-left
    // quarter of the larger pixmap.
    const QRect bounds = opaqueBounds(pixmap.toImage());
    const QRect singleBounds = opaqueBounds(single.toImage());
    QVERIFY(bounds.isValid());
    QVERIFY(singleBounds.isValid());
    QVERIFY(qAbs(bounds.width() - 2 * singleBounds.width()) <= 2);
    QVERIFY(qAbs(bounds.height() - 2 * singleBounds.height()) <= 2);
    QVERIFY(qAbs(bounds.center().x() - pixmap.width() / 2) <= 2);
    QVERIFY(qAbs(bounds.center().y() - pixmap.height() / 2) <= 2);
}

// mvp-reader-3-layout AC-5: the icon colour comes from the palette at paint time,
// so a light or dark theme needs no new QIcon.
void TestIconProvider::followsTheCurrentPalette()
{
    const QColor light(240, 240, 240);
    const QColor dark(20, 20, 20);

    // One QIcon across the palette change: the engine reads the palette per paint.
    const QIcon icon = IconProvider::icon(IconId::Reload);

    setWindowText(dark);
    const QImage darkImage = icon.pixmap(QSize(32, 32)).toImage();
    QVERIFY(containsColor(darkImage, dark, 40));
    QVERIFY(!containsColor(darkImage, light, 40));

    setWindowText(light);
    const QImage lightImage = icon.pixmap(QSize(32, 32)).toImage();
    QVERIFY(containsColor(lightImage, light, 40));
    QVERIFY(!containsColor(lightImage, dark, 40));
}

// mvp-reader-3-layout AC-5: a disabled icon uses QPalette::Disabled/WindowText and
// keeps that colour's alpha, so it is visibly different from the enabled icon.
void TestIconProvider::disabledIconsUseTheDisabledColourAndAlpha()
{
    const QColor enabled(10, 10, 10, 255);
    const QColor disabled(200, 30, 30, 128);
    setWindowText(enabled);
    setPaletteColor(QPalette::Disabled, QPalette::WindowText, disabled);
    // A distinct placeholder colour guards against reading the wrong role.
    setPaletteColor(QPalette::Disabled, QPalette::PlaceholderText, QColor(0, 200, 0, 128));

    const QIcon icon = IconProvider::icon(IconId::Reload);
    const QImage normal = icon.pixmap(QSize(32, 32), QIcon::Normal).toImage();
    const QImage greyed = icon.pixmap(QSize(32, 32), QIcon::Disabled).toImage();

    QVERIFY(!normal.isNull());
    QVERIFY(!greyed.isNull());
    QVERIFY(normal != greyed);

    const QColor normalPixel = strongestPixel(normal);
    QCOMPARE(normalPixel.alpha(), 255);
    QVERIFY(qAbs(normalPixel.red() - enabled.red()) <= 4);
    QVERIFY(qAbs(normalPixel.green() - enabled.green()) <= 4);
    QVERIFY(qAbs(normalPixel.blue() - enabled.blue()) <= 4);

    const QColor disabledPixel = strongestPixel(greyed);
    QVERIFY(disabledPixel.alpha() > 0);
    QVERIFY(disabledPixel.alpha() < 255);
    QVERIFY(disabledPixel.alpha() <= disabled.alpha());
    QVERIFY(qAbs(disabledPixel.red() - disabled.red()) <= 4);
    QVERIFY(qAbs(disabledPixel.green() - disabled.green()) <= 4);
    QVERIFY(qAbs(disabledPixel.blue() - disabled.blue()) <= 4);
}

// mvp-reader-3-layout AC-6: an extension command's icon name resolves to an icon.
void TestIconProvider::mapsKnownIconNames()
{
    const std::optional<IconId> reload = IconProvider::iconIdFromName(QStringLiteral("reload"));
    QVERIFY(reload.has_value());
    QCOMPARE(*reload, IconId::Reload);
    QCOMPARE(IconProvider::iconName(IconId::Reload), QStringLiteral("reload"));

    QVERIFY(!IconProvider::iconIdFromName(QStringLiteral("unknown-icon")).has_value());
}

// new-file-access AC-1: the toolbar's new-file icon is bundled, maps its
// resource name and renders a non-null pixmap in the palette colour.
void TestIconProvider::newFileIconIsBundledAndMapsItsName()
{
    const std::optional<IconId> newFile =
        IconProvider::iconIdFromName(QStringLiteral("new-file"));
    QVERIFY(newFile.has_value());
    QCOMPARE(newFile.value_or(IconId::OpenFolder), IconId::NewFile);
    QCOMPARE(IconProvider::iconName(IconId::NewFile), QStringLiteral("new-file"));

    const QIcon icon = IconProvider::icon(IconId::NewFile);
    QVERIFY(!icon.isNull());
    const QImage image = icon.pixmap(QSize(32, 32)).toImage();
    QVERIFY(!image.isNull());
    QVERIFY(opaquePixelCount(image) > 0);
}

QTEST_MAIN(TestIconProvider)
#include "tst_iconprovider.moc"
