/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewWidget.cpp
 * @brief Implementation of the preview panel.
 */
#include "widgets/PreviewWidget.hpp"

#include "widgets/PreviewBridge.hpp"
#include "widgets/PreviewPage.hpp"
#include "widgets/PreviewSchemeHandler.hpp"

#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QMimeData>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineSettings>
#include <QWebEngineView>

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
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(view_);

    hardenSettings(profile_->settings());
    profile_->installUrlSchemeHandler(QByteArrayLiteral("trimark"), handler_);

    view_->setPage(page_);
    view_->setAcceptDrops(false);
    view_->setContextMenuPolicy(Qt::NoContextMenu);
    setAcceptDrops(true);

    page_->setWebChannel(channel_);
    createBridge();

    connect(page_, &PreviewPage::externalLinkRequested, this,
            [](const QUrl& url) { QDesktopServices::openUrl(url); });
    connect(page_, &PreviewPage::openFileRequested, this, &PreviewWidget::openFileRequested);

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
    rebuildAssets();
    publishBridgeState();
}

void PreviewWidget::setContent(const core::RenderResult& result)
{
    const QString directory =
        result.documentPath.isEmpty() ? QString() : QFileInfo(result.documentPath).absolutePath();
    handler_->setDocumentDirectory(directory);
    contentHtml_ = result.html;
    publishBridgeState();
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

    connect(bridge, &QObject::destroyed, this, [this] {
        if (destroying_) {
            return;
        }
        // QWebChannel finishes deregistering the destroyed object during the
        // same signal emission, so re-register on the next event-loop turn.
        QTimer::singleShot(0, this, [this] { ensureBridge(); });
    });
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
