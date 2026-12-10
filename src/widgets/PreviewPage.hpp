/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewPage.hpp
 * @brief Web page that never navigates away and routes links through LinkPolicy.
 */
#pragma once

#include <QString>
#include <QUrl>
#include <QWebEnginePage>

namespace trimark::widgets {

/**
 * @brief QWebEnginePage with the navigation rules of the preview.
 *
 * The shell document is accepted exactly once, in the main frame and with the
 * exact shell URL. In-page fragment links never navigate; they are reported
 * through inPageLinkRequested(). Every other navigation is refused; only link
 * clicks and new-window requests are classified with LinkPolicy: external URLs
 * are reported for the system browser, local Markdown files for TriMark,
 * everything else is ignored. New windows are never created.
 */
class PreviewPage final : public QWebEnginePage {
    Q_OBJECT

public:
    explicit PreviewPage(QWebEngineProfile* profile, QObject* parent = nullptr);
    ~PreviewPage() override;

    void setRootPath(const QString& rootPath);
    [[nodiscard]] QString rootPath() const;

    /** @brief Handles a new-window request without ever opening one. */
    void handleNewWindowRequest(const QUrl& url);

    /** @brief Shell document URL loaded once at start-up. */
    [[nodiscard]] static QUrl shellUrl();

    bool acceptNavigationRequest(const QUrl& url,
                                 NavigationType type,
                                 bool isMainFrame) override;
    [[nodiscard]] QWebEnginePage* createWindow(WebWindowType type) override;

Q_SIGNALS:
    void externalLinkRequested(const QUrl& url);
    void openFileRequested(const QString& path);
    /** @brief A link to a fragment of this document was activated. */
    void inPageLinkRequested(const QString& fragment);

private:
    void routeLink(const QUrl& url);

    QString rootPath_;
    bool shellLoaded_{false};
};

} // namespace trimark::widgets
