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
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

} // namespace

namespace trimark::widgets {

PreviewWidget::PreviewWidget(QWidget* parent)
    : QWidget(parent)
    , view_(new QWebEngineView(this))
    , profile_(new QWebEngineProfile(this))
    , handler_(new PreviewSchemeHandler(profile_))
    , page_(new PreviewPage(profile_, this))
    , channel_(new QWebChannel(this))
    , bridge_(new PreviewBridge(this))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(view_);

    hardenSettings(profile_->settings());
    profile_->installUrlSchemeHandler(QByteArrayLiteral("trimark"), handler_);

    view_->setPage(page_);
    view_->setAcceptDrops(false);
    view_->setContextMenuPolicy(Qt::NoContextMenu);

    bridge_->setObjectName(QStringLiteral("trimark"));
    channel_->registerObject(QStringLiteral("trimark"), bridge_);
    page_->setWebChannel(channel_);

    connect(page_, &QWebEnginePage::loadFinished, this, &PreviewWidget::handleLoadFinished);
    connect(page_, &PreviewPage::externalLinkRequested, this,
            [](const QUrl& url) { QDesktopServices::openUrl(url); });
    connect(page_, &PreviewPage::openFileRequested, this, &PreviewWidget::openFileRequested);

    rebuildAssets();
    page_->setUrl(PreviewPage::shellUrl());
}

PreviewWidget::~PreviewWidget() = default;

void PreviewWidget::setRootPath(const QString& rootPath)
{
    page_->setRootPath(rootPath);
}

void PreviewWidget::setAssetProviders(
    std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> providers)
{
    providers_ = std::move(providers);
    rebuildAssets();
    if (loaded_) {
        sendStyles();
        sendScripts();
    }
}

void PreviewWidget::applyTheme(core::Theme theme)
{
    theme_ = theme;
    rebuildAssets();
    if (loaded_) {
        sendStyles();
        sendScripts();
    }
}

void PreviewWidget::setContent(const core::RenderResult& result)
{
    const QString directory =
        result.documentPath.isEmpty() ? QString() : QFileInfo(result.documentPath).absolutePath();
    handler_->setDocumentDirectory(directory);
    contentHtml_ = result.html;
    Q_EMIT bridge_->contentChanged(contentHtml_);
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
    return bridge_;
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

void PreviewWidget::handleLoadFinished(bool ok)
{
    if (!ok) {
        return;
    }
    loaded_ = true;
    pushInitialState();
    sendStyles();
    sendScripts();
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

void PreviewWidget::sendStyles()
{
    Q_EMIT bridge_->stylesChanged(styleUrls_);
}

void PreviewWidget::sendScripts()
{
    Q_EMIT bridge_->scriptsChanged(scriptUrls_);
}

void PreviewWidget::pushInitialState()
{
    if (!loaded_) {
        return;
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("html"), contentHtml_);
    payload.insert(QStringLiteral("styles"), QJsonArray::fromStringList(styleUrls_));
    payload.insert(QStringLiteral("scripts"), QJsonArray::fromStringList(scriptUrls_));
    const QString json =
        QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Compact));
    page_->runJavaScript(QStringLiteral("window.trimarkApply && window.trimarkApply(%1);").arg(json));
}

} // namespace trimark::widgets
