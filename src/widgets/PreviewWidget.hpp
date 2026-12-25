/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewWidget.hpp
 * @brief Preview panel with its own off-the-record WebEngine profile.
 */
#pragma once

#include "core/ColourScheme.hpp"
#include "core/RenderPipeline.hpp"
#include "core/Theme.hpp"
#include "core/extensions/IPreviewAssetProvider.hpp"

#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <QWebEngineProfile>
#include <QWidget>

#include <memory>
#include <vector>

class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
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
 * trimark scheme handler and exposes a read-only PreviewBridge whose properties
 * carry the current content, style and script state. preview.js reads that
 * state when the channel connects and follows the notify signals afterwards, so
 * scripts initialise once and the scroll position is kept. The page is deleted
 * before the profile and the bridge is re-created if it is destroyed. URL drops
 * are never navigated by the web view; the panel forwards them as urlsDropped.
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

    /**
     * @brief Applies custom colours without re-rendering the document.
     *
     * An empty choice restores the theme colours. A partially set choice takes
     * the missing colour from the current theme, then derives the whole palette.
     */
    void setCustomColours(const core::CustomColours& colours);

    /** @brief Sets the preview font size, applied without re-rendering. */
    void setFontSize(int pixels);
    /** @brief Shows or hides front matter blocks, applied without re-rendering. */
    void setShowFrontmatter(bool show);
    /** @brief Lets the text use the full panel width, applied without re-rendering. */
    void setFullWidth(bool enabled);

    /** @brief Shows @p result in the preview body. */
    void setContent(const core::RenderResult& result);

    /**
     * @brief Scrolls the page to the element with @p anchorId.
     *
     * Increments the sequence of the read-only scrollTarget property (after
     * ensuring a bridge exists), so the page scrolls also for a repeated
     * target, and only for a new sequence. The page does the lookup with
     * getElementById and ignores an unknown id.
     */
    void scrollToAnchor(const QString& anchorId);

    /** @brief Forwards URLs dropped on the panel; emits urlsDropped. */
    void handleUrlDrop(const QList<QUrl>& urls);

    [[nodiscard]] QWebEngineProfile* profile() const noexcept;
    [[nodiscard]] QWebEnginePage* page() const noexcept;
    [[nodiscard]] PreviewBridge* bridge() const noexcept;
    [[nodiscard]] QString contentHtml() const;
    [[nodiscard]] QStringList styleUrls() const;
    [[nodiscard]] QStringList scriptUrls() const;

Q_SIGNALS:
    void openFileRequested(const QString& path);
    /** @brief URLs were dropped onto the panel; MainWindow decides what opens. */
    void urlsDropped(const QList<QUrl>& urls);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /** @brief Disables native drops on @p widget and intercepts its drag events. */
    void watchDropTarget(QWidget* widget);
    [[nodiscard]] bool watchesDropTarget(QWidget* widget) const;
    void rebuildAssets();
    void ensureBridge();
    void createBridge();
    void publishBridgeState();
    /** @brief Recomputes the page background and the published colour map. */
    void publishColours();

    QWebEngineView* view_;
    QWebEngineProfile* profile_;
    PreviewSchemeHandler* handler_;
    PreviewPage* page_;
    QWebChannel* channel_;
    QPointer<PreviewBridge> bridge_;
    std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> providers_;
    core::Theme theme_{core::Theme::Light};
    QStringList styleUrls_;
    QStringList scriptUrls_;
    QStringList assetPaths_;
    QString contentHtml_;
    // Presentation state kept here, not only in the bridge, so a re-created
    // bridge hands the page the current values again (bridge invariant).
    int fontSize_;
    bool showFrontmatter_;
    bool fullWidth_;
    core::CustomColours customColours_;
    // Published to the page only as validated #rrggbb strings; empty means the
    // theme colours and removes the custom class in preview.js.
    QVariantMap colourMap_;
    // Newest scroll request; the page scrolls only for a sequence it has not
    // seen yet, so a re-created bridge does not scroll on its own.
    int scrollSeq_{0};
    QString scrollAnchor_;
    // QPointer empties itself when a web-engine child is destroyed, without a
    // callback that would run after this object's members are gone.
    QList<QPointer<QWidget>> dropTargets_;
    bool destroying_{false};
};

} // namespace trimark::widgets
