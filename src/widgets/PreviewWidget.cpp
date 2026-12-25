/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewWidget.cpp
 * @brief Implementation of the preview panel.
 */
#include "widgets/PreviewWidget.hpp"

#include "core/SettingsManager.hpp"
#include "widgets/PreviewBridge.hpp"
#include "widgets/PreviewPage.hpp"
#include "widgets/PreviewSchemeHandler.hpp"

#include <QChildEvent>
#include <QColor>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileInfo>
#include <QMimeData>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QWebEngineView>

#include <algorithm>
#include <utility>

namespace {

void hardenSettings(QWebEngineSettings* settings)
{
    settings->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
    settings->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, false);
    settings->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, false);
    settings->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, false);
    settings->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard, false);
    settings->setAttribute(QWebEngineSettings::PluginsEnabled, false);
    settings->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, false);
    settings->setAttribute(QWebEngineSettings::HyperlinkAuditingEnabled, false);
    settings->setAttribute(QWebEngineSettings::NavigateOnDropEnabled, false);
}

[[nodiscard]] QString appPath(const QString& url)
{
    const QUrl parsed(url);
    if (parsed.scheme() != QStringLiteral("trimark") || parsed.host() != QStringLiteral("app")) {
        return {};
    }
    return parsed.path(QUrl::FullyDecoded);
}

[[nodiscard]] bool carriesUrls(const QMimeData* mimeData)
{
    return mimeData != nullptr && mimeData->hasUrls();
}

} // namespace

namespace trimark::widgets {

PreviewWidget::PreviewWidget(QWidget* parent)
    : QWidget(parent)
    , view_(new QWebEngineView(this))
    , profile_(new QWebEngineProfile(this))
    , handler_(new PreviewSchemeHandler(profile_))
    , page_(new PreviewPage(profile_, this))
    , channel_(new QWebChannel(this))
    , bridge_(nullptr)
    , fontSize_(core::SettingsManager::kPreviewFontSizeDefault)
    , showFrontmatter_(true)
    , fullWidth_(false)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(view_);

    hardenSettings(profile_->settings());
    profile_->installUrlSchemeHandler(QByteArrayLiteral("trimark"), handler_);

    view_->setPage(page_);
    view_->setContextMenuPolicy(Qt::NoContextMenu);
    setAcceptDrops(true);
    // QWebEngineView renders through an internal focus proxy that accepts drops
    // on its own; watch the view and every child so PreviewWidget alone decides.
    watchDropTarget(view_);

    page_->setWebChannel(channel_);
    createBridge();

    connect(page_, &PreviewPage::externalLinkRequested, this,
            [](const QUrl& url) { QDesktopServices::openUrl(url); });
    connect(page_, &PreviewPage::openFileRequested, this, &PreviewWidget::openFileRequested);
    // An in-page link never navigates: the widget scrolls to the heading anchor
    // itself, with the same id prefix the renderer inserted.
    connect(page_, &PreviewPage::inPageLinkRequested, this, [this](const QString& fragment) {
        scrollToAnchor(QStringLiteral("user-content-") + fragment);
    });
    // The focus proxy is created lazily by the web engine.
    connect(page_, &QWebEnginePage::loadFinished, this,
            [this] { watchDropTarget(view_->focusProxy()); });
    QTimer::singleShot(0, this, [this] { watchDropTarget(view_->focusProxy()); });

    rebuildAssets();
    publishBridgeState();
    page_->setUrl(PreviewPage::shellUrl());
}

PreviewWidget::~PreviewWidget()
{
    // Qt WebEngine requires the profile to outlive its pages, but QObject
    // deletes children in creation order. Detach and delete the page first.
    destroying_ = true;
    view_->setPage(nullptr);
    delete page_;
    page_ = nullptr;
}

void PreviewWidget::setRootPath(const QString& rootPath)
{
    page_->setRootPath(rootPath);
}

void PreviewWidget::setAssetProviders(
    std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> providers)
{
    providers_ = std::move(providers);
    rebuildAssets();
    publishBridgeState();
}

void PreviewWidget::applyTheme(core::Theme theme)
{
    theme_ = theme;
    // The custom palette depends on the theme for a partially set panel, so it
    // is recomputed before the new stylesheets load.
    publishColours();
    rebuildAssets();
    publishBridgeState();
}

void PreviewWidget::setCustomColours(const core::CustomColours& colours)
{
    customColours_ = colours;
    publishColours();
}

void PreviewWidget::setFontSize(int pixels)
{
    const int clamped =
        std::clamp(pixels, core::SettingsManager::kPreviewFontSizeMin,
                   core::SettingsManager::kPreviewFontSizeMax);
    if (fontSize_ == clamped) {
        return;
    }
    fontSize_ = clamped;
    ensureBridge();
    if (bridge_) {
        bridge_->setFontSize(fontSize_);
    }
}

void PreviewWidget::setShowFrontmatter(bool show)
{
    if (showFrontmatter_ == show) {
        return;
    }
    showFrontmatter_ = show;
    ensureBridge();
    if (bridge_) {
        bridge_->setShowFrontmatter(showFrontmatter_);
    }
}

void PreviewWidget::setFullWidth(bool enabled)
{
    if (fullWidth_ == enabled) {
        return;
    }
    fullWidth_ = enabled;
    ensureBridge();
    if (bridge_) {
        bridge_->setFullWidth(fullWidth_);
    }
}

void PreviewWidget::setContent(const core::RenderResult& result)
{
    const QString directory =
        result.documentPath.isEmpty() ? QString() : QFileInfo(result.documentPath).absolutePath();
    handler_->setDocumentDirectory(directory);
    contentHtml_ = result.html;
    publishBridgeState();
}

void PreviewWidget::scrollToAnchor(const QString& anchorId)
{
    if (anchorId.isEmpty()) {
        return;
    }
    ensureBridge();
    ++scrollSeq_;
    scrollAnchor_ = anchorId;
    if (bridge_ != nullptr) {
        bridge_->setScrollTarget(scrollSeq_, scrollAnchor_);
    }
}

QWebEngineProfile* PreviewWidget::profile() const noexcept
{
    return profile_;
}

QWebEnginePage* PreviewWidget::page() const noexcept
{
    return page_;
}

PreviewBridge* PreviewWidget::bridge() const noexcept
{
    return bridge_.data();
}

QString PreviewWidget::contentHtml() const
{
    return contentHtml_;
}

QStringList PreviewWidget::styleUrls() const
{
    return styleUrls_;
}

QStringList PreviewWidget::scriptUrls() const
{
    return scriptUrls_;
}

void PreviewWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (carriesUrls(event->mimeData())) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragEnterEvent(event);
}

void PreviewWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (carriesUrls(event->mimeData())) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragMoveEvent(event);
}

void PreviewWidget::dropEvent(QDropEvent* event)
{
    if (carriesUrls(event->mimeData())) {
        const QList<QUrl> urls = event->mimeData()->urls();
        event->acceptProposedAction();
        handleUrlDrop(urls);
        return;
    }
    QWidget::dropEvent(event);
}

void PreviewWidget::handleUrlDrop(const QList<QUrl>& urls)
{
    Q_EMIT urlsDropped(urls);
}

void PreviewWidget::watchDropTarget(QWidget* widget)
{
    if (widget == nullptr || watchesDropTarget(widget)) {
        return;
    }
    dropTargets_.append(widget);
    // The web view's internal widgets accept drops on their own. Disabling
    // them lets the panel be the drop site; the filter also catches events that
    // tests or the platform send directly to such a child.
    widget->setAcceptDrops(false);
    widget->installEventFilter(this);
}

bool PreviewWidget::watchesDropTarget(QWidget* widget) const
{
    if (widget == nullptr) {
        return false;
    }
    for (const QPointer<QWidget>& target : dropTargets_) {
        if (target.data() == widget) {
            return true;
        }
    }
    return false;
}

bool PreviewWidget::eventFilter(QObject* watched, QEvent* event)
{
    // ChildPolished is sent once the child is fully constructed, so the cast is
    // safe (qobject_cast on ChildAdded would be a lie; clazy flags it).
    if (event->type() == QEvent::ChildPolished) {
        QObject* child = static_cast<QChildEvent*>(event)->child();
        if (child->isWidgetType()) {
            watchDropTarget(static_cast<QWidget*>(child));
        }
    }

    auto* widget = qobject_cast<QWidget*>(watched);
    if (!watchesDropTarget(widget)) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove: {
        auto* dragEvent = static_cast<QDragMoveEvent*>(event);
        if (carriesUrls(dragEvent->mimeData())) {
            dragEvent->acceptProposedAction();
            return true;
        }
        break;
    }
    case QEvent::Drop: {
        auto* dropEvent = static_cast<QDropEvent*>(event);
        if (carriesUrls(dropEvent->mimeData())) {
            const QList<QUrl> urls = dropEvent->mimeData()->urls();
            dropEvent->acceptProposedAction();
            handleUrlDrop(urls);
            return true;
        }
        break;
    }
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void PreviewWidget::rebuildAssets()
{
    styleUrls_.clear();
    scriptUrls_.clear();
    assetPaths_.clear();

    for (const std::shared_ptr<const ext::IPreviewAssetProvider>& provider : providers_) {
        if (!provider) {
            continue;
        }
        for (const ext::PreviewAsset& asset : provider->assets()) {
            const QString path = appPath(asset.url);
            if (!path.isEmpty() && !assetPaths_.contains(path)) {
                assetPaths_.append(path);
            }
            if (asset.theme.has_value() && *asset.theme != theme_) {
                continue;
            }
            if (asset.kind == ext::PreviewAsset::Kind::Css) {
                styleUrls_.append(asset.url);
            } else {
                scriptUrls_.append(asset.url);
            }
        }
    }
    handler_->setAssetPaths(assetPaths_);
}

void PreviewWidget::ensureBridge()
{
    if (bridge_ || destroying_) {
        return;
    }
    createBridge();
}

void PreviewWidget::createBridge()
{
    if (bridge_) {
        return;
    }
    auto* bridge = new PreviewBridge(this);
    bridge->setObjectName(QStringLiteral("trimark"));
    bridge_ = bridge;
    channel_->registerObject(QStringLiteral("trimark"), bridge);
    bridge->setHtml(contentHtml_);
    bridge->setStyles(styleUrls_);
    bridge->setScripts(scriptUrls_);
    bridge->setFontSize(fontSize_);
    bridge->setShowFrontmatter(showFrontmatter_);
    bridge->setFullWidth(fullWidth_);
    bridge->setColours(colourMap_);
    bridge->setScrollTarget(scrollSeq_, scrollAnchor_);

    connect(bridge, &QObject::destroyed, this, [this] {
        if (destroying_) {
            return;
        }
        // QWebChannel finishes deregistering the destroyed object during the
        // same signal emission, so re-register on the next event-loop turn.
        QTimer::singleShot(0, this, [this] { ensureBridge(); });
    });
}

void PreviewWidget::publishColours()
{
    if (customColours_.isEmpty()) {
        colourMap_.clear();
        // Set before the page or a stylesheet loads, so no white frame appears
        // while loading and no white flash appears while switching.
        page_->setBackgroundColor(core::defaultPreviewColours(theme_).background);
    } else {
        const core::PreviewPalette defaults = core::defaultPreviewColours(theme_);
        const QColor background = customColours_.background.value_or(defaults.background);
        const QColor text = customColours_.text.value_or(defaults.text);
        const core::PreviewPalette palette = core::derivePreviewPalette(background, text);

        page_->setBackgroundColor(palette.background);
        colourMap_.clear();
        colourMap_.insert(QStringLiteral("background"), core::toHex(palette.background));
        colourMap_.insert(QStringLiteral("text"), core::toHex(palette.text));
        colourMap_.insert(QStringLiteral("link"), core::toHex(palette.link));
        colourMap_.insert(QStringLiteral("codeBackground"), core::toHex(palette.codeBackground));
        colourMap_.insert(QStringLiteral("codeText"), core::toHex(palette.codeText));
        colourMap_.insert(QStringLiteral("border"), core::toHex(palette.border));
        colourMap_.insert(QStringLiteral("muted"), core::toHex(palette.muted));
        colourMap_.insert(QStringLiteral("scheme"), palette.scheme);
    }

    ensureBridge();
    if (bridge_) {
        bridge_->setColours(colourMap_);
    }
}

void PreviewWidget::publishBridgeState()
{
    ensureBridge();
    if (!bridge_) {
        return;
    }
    bridge_->setHtml(contentHtml_);
    bridge_->setStyles(styleUrls_);
    bridge_->setScripts(scriptUrls_);
}

} // namespace trimark::widgets
