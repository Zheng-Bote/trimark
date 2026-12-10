/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewBridge.hpp
 * @brief Read-only state object exposed to preview.js through QWebChannel.
 */
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace trimark::widgets {

/**
 * @brief C++ to JavaScript bridge of the preview page.
 *
 * The object is registered as "trimark" on the QWebChannel. It exposes the
 * current html, style and script state as read-only properties with notify
 * signals, so preview.js can read the full state after connecting and follow
 * later changes. There are no invokable slots and no WRITE accessors, so no
 * data flows from the page to C++ except navigation requests handled by
 * PreviewPage.
 */
class PreviewBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString html READ html NOTIFY contentChanged)
    Q_PROPERTY(QStringList styles READ styles NOTIFY stylesChanged)
    Q_PROPERTY(QStringList scripts READ scripts NOTIFY scriptsChanged)
    Q_PROPERTY(int fontSize READ fontSize NOTIFY fontSizeChanged)
    Q_PROPERTY(bool showFrontmatter READ showFrontmatter NOTIFY showFrontmatterChanged)

public:
    explicit PreviewBridge(QObject* parent = nullptr);
    ~PreviewBridge() override;

    [[nodiscard]] QString html() const;
    [[nodiscard]] QStringList styles() const;
    [[nodiscard]] QStringList scripts() const;
    [[nodiscard]] int fontSize() const;
    [[nodiscard]] bool showFrontmatter() const;

    /** @brief Replaces the html and emits contentChanged if it changed. */
    void setHtml(const QString& html);
    /** @brief Replaces the style list and emits stylesChanged if it changed. */
    void setStyles(const QStringList& styleUrls);
    /** @brief Replaces the script list and emits scriptsChanged if it changed. */
    void setScripts(const QStringList& scriptUrls);
    /** @brief Sets the preview font size and emits fontSizeChanged if it changed. */
    void setFontSize(int pixels);
    /** @brief Sets the front matter visibility and emits showFrontmatterChanged if it changed. */
    void setShowFrontmatter(bool show);

    /**
     * @brief Emits scrollToAnchorRequested; C++ side only, never invokable.
     *
     * The page receives the notification through QWebChannel and scrolls to
     * the element with that id. Used by PreviewWidget, which cannot emit a
     * signal of another object.
     */
    void requestScrollToAnchor(const QString& anchorId);

Q_SIGNALS:
    void contentChanged(const QString& html);
    void stylesChanged(const QStringList& cssUrls);
    void scriptsChanged(const QStringList& scriptUrls);
    void fontSizeChanged(int pixels);
    void showFrontmatterChanged(bool show);
    /**
     * @brief The preview should scroll to @p anchorId.
     *
     * A signal only: no property, no slot, no Q_INVOKABLE, so the page can
     * read it but never call into C++.
     */
    void scrollToAnchorRequested(const QString& anchorId);

private:
    QString html_;
    QStringList styleUrls_;
    QStringList scriptUrls_;
    int fontSize_{15};
    bool showFrontmatter_{true};
};

} // namespace trimark::widgets
