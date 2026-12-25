/**
 * SPDX-License-Identifier: Apache-2.0
 * @file IconProvider.cpp
 * @brief QIconEngine that renders bundled SVGs with the palette colour.
 */
#include "ui/IconProvider.hpp"

#include "ui/UiResources.hpp"

#include <QApplication>
#include <QByteArray>
#include <QColor>
#include <QFile>
#include <QIconEngine>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSvgRenderer>

#include <array>
#include <utility>

namespace trimark::ui {

namespace {

constexpr QSize kDefaultIconSize{16, 16};

/** @brief Committed PNG sizes of the application icon (feature app-icon). */
constexpr std::array<int, 7> kApplicationIconSizes{16, 32, 48, 64, 128, 256, 512};

/** @brief Substitutes `currentColor` with the colour of @p mode. */
[[nodiscard]] QColor iconColor(QIcon::Mode mode)
{
    const bool hasApplication = qApp != nullptr;
    const QPalette palette = hasApplication ? QApplication::palette() : QPalette();
    switch (mode) {
    case QIcon::Disabled:
        return palette.color(QPalette::Disabled, QPalette::WindowText);
    case QIcon::Selected:
        return palette.color(QPalette::Active, QPalette::HighlightedText);
    case QIcon::Active:
    case QIcon::Normal:
        break;
    }
    return palette.color(QPalette::Active, QPalette::WindowText);
}

/**
 * @brief Icon engine that renders `:/icons/<name>.svg` at paint time.
 *
 * The SVG source is read once when the icon is created; the palette colour is
 * substituted on every paint, so a palette change needs no new QIcon.
 */
class SvgIconEngine final : public QIconEngine {
public:
    explicit SvgIconEngine(QString resourcePath)
        : resourcePath_(std::move(resourcePath))
    {
        QFile file(resourcePath_);
        if (file.open(QIODevice::ReadOnly)) {
            source_ = file.readAll();
        }
    }

    SvgIconEngine(const SvgIconEngine&) = default;
    ~SvgIconEngine() override = default;

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode,
               QIcon::State /*state*/) override
    {
        if (painter == nullptr || rect.isEmpty() || source_.isEmpty()) {
            return;
        }

        const QColor color = iconColor(mode);
        QByteArray svg = source_;
        svg.replace("currentColor", color.name(QColor::HexRgb).toUtf8());
        QSvgRenderer renderer(svg);
        if (renderer.isValid()) {
            painter->save();
            // QColor::HexRgb drops the alpha channel; carry it over as painter
            // opacity so a disabled colour stays visibly translucent.
            painter->setOpacity(painter->opacity() * color.alphaF());
            painter->setRenderHint(QPainter::Antialiasing, true);
            renderer.render(painter, QRectF(rect));
            painter->restore();
        }
    }

    [[nodiscard]] QSize actualSize(const QSize& size, QIcon::Mode /*mode*/,
                                   QIcon::State /*state*/) override
    {
        return size;
    }

    [[nodiscard]] QPixmap pixmap(const QSize& size, QIcon::Mode mode,
                                 QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    [[nodiscard]] QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state,
                                       qreal scale) override
    {
        const QSize logicalSize = size.isEmpty() ? kDefaultIconSize : size;
        const qreal ratio = scale > 0.0 ? scale : 1.0;
        const QSize pixelSize(qRound(logicalSize.width() * ratio),
                              qRound(logicalSize.height() * ratio));

        QPixmap result(pixelSize);
        result.setDevicePixelRatio(ratio);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        paint(&painter, QRect(QPoint(0, 0), logicalSize), mode, state);
        painter.end();
        return result;
    }

    [[nodiscard]] QIconEngine* clone() const override
    {
        return new SvgIconEngine(*this);
    }

    [[nodiscard]] bool isNull() override
    {
        return source_.isEmpty();
    }

private:
    QString resourcePath_;
    QByteArray source_;
};

struct IconEntry {
    IconId id;
    const char* name;
};

constexpr std::array<IconEntry, 12> kIcons{{
    {IconId::NewFile, "new-file"},
    {IconId::OpenFolder, "open-folder"},
    {IconId::ExplorerOnly, "panel-explorer"},
    {IconId::PreviewOnly, "panel-preview"},
    {IconId::SourceOnly, "panel-source"},
    {IconId::TwoPanel, "layout-two"},
    {IconId::ThreePanel, "layout-three"},
    {IconId::Swap, "swap"},
    {IconId::ToggleExplorer, "toggle-explorer"},
    {IconId::FullWidth, "full-width"},
    {IconId::Reload, "reload"},
    {IconId::Settings, "settings"},
}};

} // namespace

QIcon IconProvider::icon(IconId id)
{
    ensureUiResources();
    return QIcon(new SvgIconEngine(QStringLiteral(":/icons/%1.svg").arg(iconName(id))));
}

QString IconProvider::iconName(IconId id)
{
    for (const IconEntry& entry : kIcons) {
        if (entry.id == id) {
            return QString::fromLatin1(entry.name);
        }
    }
    return {};
}

QIcon IconProvider::applicationIcon()
{
    ensureUiResources();
    QIcon icon;
    for (const int size : kApplicationIconSizes) {
        icon.addFile(QStringLiteral(":/app-icon/trimark-%1.png").arg(size), QSize(size, size));
    }
    return icon;
}

std::optional<IconId> IconProvider::iconIdFromName(const QString& name)
{
    for (const IconEntry& entry : kIcons) {
        if (name == QString::fromLatin1(entry.name)) {
            return entry.id;
        }
    }
    return std::nullopt;
}

} // namespace trimark::ui
