/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_iconprovider.cpp
 * @brief Tests for the bundled SVG icons and their palette-driven rendering.
 */
#include "ui/IconProvider.hpp"
#include "ui/UiResources.hpp"

#include <QApplication>
#include <QColor>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPalette>
#include <QPixmap>
#include <QRect>
#include <QSize>
#include <QStyle>
#include <QTest>

#include <array>

using trimark::ui::IconId;
using trimark::ui::IconProvider;

namespace {

constexpr std::array<IconId, 12> kAllIcons{
    IconId::NewFile,     IconId::OpenFolder,  IconId::ExplorerOnly, IconId::PreviewOnly,
    IconId::SourceOnly,  IconId::TwoPanel,    IconId::ThreePanel,   IconId::Swap,
    IconId::ToggleExplorer, IconId::FullWidth, IconId::Reload,     IconId::Settings,
};

/** @brief Committed PNG sizes of the application icon (feature app-icon). */
constexpr std::array<int, 7> kApplicationIconSizes{16, 32, 48, 64, 128, 256, 512};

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
    void applicationIconBundlesEverySize();
    void applicationIconOffersEverySize();
    void svgMasterCarriesTheSpdxHeaderAndNoArrow();
    void windowsIconCarriesTheRequiredSizes();
    void macBundleCarriesTheIcon();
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
// view-options AC-6: the Explorer and full-width switches have bundled icons.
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

// app-icon AC-1: the derived PNGs are committed and bundled as `:/app-icon/`
// resources, each loading as an image of exactly its size, so a normal build
// needs no icon tool.
void TestIconProvider::applicationIconBundlesEverySize()
{
    trimark::ui::ensureUiResources();
    for (const int size : kApplicationIconSizes) {
        const QString path = QStringLiteral(":/app-icon/trimark-%1.png").arg(size);
        QVERIFY2(QFile::exists(path), qPrintable(path));
        const QImage image(path);
        QVERIFY2(!image.isNull(), qPrintable(path));
        QCOMPARE(image.size(), QSize(size, size));
    }
}

// app-icon AC-1: the master keeps the project's SPDX header, needs no font and
// contains no arrow; an arrow would need a third shape next to the "M" and "D".
void TestIconProvider::svgMasterCarriesTheSpdxHeaderAndNoArrow()
{
    QFile file(QStringLiteral(TRIMARK_APP_ICON_DIR "/trimark.svg"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString svg = QString::fromUtf8(file.readAll());

    QVERIFY(svg.contains(QStringLiteral("SPDX-License-Identifier: Apache-2.0")));
    QVERIFY(!svg.contains(QStringLiteral("<text")));
    QVERIFY(!svg.contains(QStringLiteral("font-family")));
    QCOMPARE(svg.count(QStringLiteral("<path")), 2);
    QVERIFY(!svg.contains(QStringLiteral("<polygon")));
    QVERIFY(!svg.contains(QStringLiteral("<polyline")));
}

// app-icon AC-3: the Windows resource icon lists 16, 32, 48 and 256 px in its
// ICO directory (a width byte of 0 means 256).
void TestIconProvider::windowsIconCarriesTheRequiredSizes()
{
    QFile file(QStringLiteral(TRIMARK_APP_ICON_DIR "/trimark.ico"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QDataStream stream(&file);
    stream.setByteOrder(QDataStream::LittleEndian);

    quint16 reserved = 0;
    quint16 type = 0;
    quint16 count = 0;
    stream >> reserved >> type >> count;
    QCOMPARE(reserved, quint16{0});
    QCOMPARE(type, quint16{1});
    QVERIFY(count >= 4);

    QList<int> sizes;
    for (quint16 index = 0; index < count; ++index) {
        quint8 width = 0;
        quint8 height = 0;
        quint8 colourCount = 0;
        quint8 reservedEntry = 0;
        quint16 planes = 0;
        quint16 bitCount = 0;
        quint32 bytesInImage = 0;
        quint32 offset = 0;
        stream >> width >> height >> colourCount >> reservedEntry >> planes >> bitCount
            >> bytesInImage >> offset;
        QVERIFY(!stream.status());
        // A width or height byte of 0 means 256; every icon is square.
        QCOMPARE(width == 0 ? 256 : static_cast<int>(width),
                 height == 0 ? 256 : static_cast<int>(height));
        sizes.append(width == 0 ? 256 : static_cast<int>(width));
    }

    for (const int expected : {16, 32, 48, 256}) {
        QVERIFY2(sizes.contains(expected), qPrintable(QString::number(expected)));
    }
}

// app-icon AC-2: the built macOS bundle names trimark.icns in Info.plist and
// carries the file in Contents/Resources, so Finder and the Dock show the icon.
void TestIconProvider::macBundleCarriesTheIcon()
{
#if defined(Q_OS_MACOS)
    const QDir contents{QStringLiteral(TRIMARK_BUNDLE_CONTENT_DIR)};
    const QString plistPath = contents.filePath(QStringLiteral("Info.plist"));
    if (!QFileInfo::exists(plistPath)) {
        QSKIP("TriMark.app is not built in this build tree.");
    }

    QFile plist(plistPath);
    QVERIFY(plist.open(QIODevice::ReadOnly));
    // Both the XML and the binary plist format store key and value as bytes.
    const QByteArray bytes = plist.readAll();
    QVERIFY(bytes.contains("CFBundleIconFile"));
    QVERIFY(bytes.contains("trimark.icns"));
    QVERIFY(QFileInfo::exists(contents.filePath(QStringLiteral("Resources/trimark.icns"))));
#else
    QSKIP("The application bundle exists only on macOS.");
#endif
}

// app-icon AC-4: the application icon offers 16 to 512 px, so title bars, task
// bars and the Dock can pick a suited size.
void TestIconProvider::applicationIconOffersEverySize()
{
    const QIcon icon = IconProvider::applicationIcon();
    QVERIFY(!icon.isNull());
    const QList<QSize> sizes = icon.availableSizes();
    for (const int expected : kApplicationIconSizes) {
        QVERIFY2(sizes.contains(QSize(expected, expected)),
                 qPrintable(QString::number(expected)));
    }
    QCOMPARE(sizes.size(), static_cast<qsizetype>(kApplicationIconSizes.size()));
}

QTEST_MAIN(TestIconProvider)
#include "tst_iconprovider.moc"
