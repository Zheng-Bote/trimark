/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewWidget.hpp
 * @brief Preview panel with its own off-the-record WebEngine profile.
 */
#pragma once

#include "core/RenderPipeline.hpp"
#include "core/Theme.hpp"
#include "core/extensions/IPreviewAssetProvider.hpp"

#include <QString>
#include <QStringList>
#include <QWebEngineProfile>
#include <QWidget>

#include <memory>
#include <vector>

class QWebChannel;
class QWebEnginePage;
class QWebEngineView;

namespace trimark::widgets {

class PreviewBridge;
class PreviewPage;
class PreviewSchemeHandler;

/**
 * @brief Preview panel that loads the shell once and replaces only the body.
 *
 * Each instance owns an off-the-record QWebEngineProfile, installs its own
 * trimark scheme handler and exposes a signal-only PreviewBridge. Content and
 * style updates after the shell load travel through the bridge, so scripts
 * initialise once and the scroll position is kept.
 */
class PreviewWidget final : public QWidget {
    Q_OBJECT

public:
    explicit PreviewWidget(QWidget* parent = nullptr);
    ~PreviewWidget() override;

    void setRootPath(const QString& rootPath);

    /** @brief Replaces the asset providers used by the next theme update. */
    void setAssetProviders(
        std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> providers);

    /** @brief Applies @p theme without reloading the page. */
    void applyTheme(core::Theme theme);

    /** @brief Shows @p result in the preview body. */
    void setContent(const core::RenderResult& result);

    [[nodiscard]] QWebEngineProfile* profile() const noexcept;
    [[nodiscard]] QWebEnginePage* page() const noexcept;
    [[nodiscard]] PreviewBridge* bridge() const noexcept;
    [[nodiscard]] QString contentHtml() const;
    [[nodiscard]] QStringList styleUrls() const;
    [[nodiscard]] QStringList scriptUrls() const;

Q_SIGNALS:
    void openFileRequested(const QString& path);

private:
    void handleLoadFinished(bool ok);
    void rebuildAssets();
    void sendStyles();
    void sendScripts();
    void pushInitialState();

    QWebEngineView* view_;
    QWebEngineProfile* profile_;
    PreviewSchemeHandler* handler_;
    PreviewPage* page_;
    QWebChannel* channel_;
    PreviewBridge* bridge_;
    std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> providers_;
    core::Theme theme_{core::Theme::Light};
    QStringList styleUrls_;
    QStringList scriptUrls_;
    QStringList assetPaths_;
    QString contentHtml_;
    bool loaded_{false};
};

} // namespace trimark::widgets
