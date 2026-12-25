/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewBridge.hpp
 * @brief Read-only state object exposed to preview.js through QWebChannel.
 */
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace trimark::widgets {

/**
 * @brief C++ to JavaScript bridge of the preview page.
 *
 * The object is registered as "trimark" on the QWebChannel. It exposes the
 * current html, style and script state, the preview preferences, the custom
 * colour map and the scroll target as read-only properties with notify signals,
 * so preview.js can read the full state after connecting and follow later
 * changes. There are no
 * invokable slots and no WRITE accessors, so no data flows from the page to C++
 * except navigation requests handled by PreviewPage.
 */
class PreviewBridge final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString html READ html NOTIFY contentChanged)
    Q_PROPERTY(QStringList styles READ styles NOTIFY stylesChanged)
    Q_PROPERTY(QStringList scripts READ scripts NOTIFY scriptsChanged)
    Q_PROPERTY(int fontSize READ fontSize NOTIFY fontSizeChanged)
    Q_PROPERTY(bool showFrontmatter READ showFrontmatter NOTIFY showFrontmatterChanged)
    Q_PROPERTY(bool fullWidth READ fullWidth NOTIFY fullWidthChanged)
    Q_PROPERTY(QVariantMap scrollTarget READ scrollTarget NOTIFY scrollTargetChanged)
    Q_PROPERTY(QVariantMap colours READ colours NOTIFY coloursChanged)

public:
    explicit PreviewBridge(QObject* parent = nullptr);
    ~PreviewBridge() override;

    [[nodiscard]] QString html() const;
    [[nodiscard]] QStringList styles() const;
    [[nodiscard]] QStringList scripts() const;
    [[nodiscard]] int fontSize() const;
    [[nodiscard]] bool showFrontmatter() const;
    [[nodiscard]] bool fullWidth() const;
    /** @brief Current scroll target as { "seq": int, "anchor": QString }. */
    [[nodiscard]] QVariantMap scrollTarget() const;
    /** @brief Custom colour map; empty means the theme colours. */
    [[nodiscard]] QVariantMap colours() const;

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
    /** @brief Sets the full-width display and emits fullWidthChanged if it changed. */
    void setFullWidth(bool enabled);
    /** @brief Replaces the custom colour map and emits coloursChanged if it changed. */
    void setColours(const QVariantMap& colours);

    /**
     * @brief Publishes a new scroll target and emits scrollTargetChanged.
     *
     * The page scrolls only when @p seq differs from the sequence it has
     * already seen, so repeating a target scrolls again while loading the page
     * or re-creating the bridge does not.
     */
    void setScrollTarget(int seq, const QString& anchorId);

Q_SIGNALS:
    void contentChanged(const QString& html);
    void stylesChanged(const QStringList& cssUrls);
    void scriptsChanged(const QStringList& scriptUrls);
    void fontSizeChanged(int pixels);
    void showFrontmatterChanged(bool show);
    void fullWidthChanged(bool enabled);
    /** @brief The read-only scrollTarget property changed. */
    void scrollTargetChanged(const QVariantMap& target);
    /** @brief The read-only colours property changed. */
    void coloursChanged(const QVariantMap& colours);

private:
    QString html_;
    QStringList styleUrls_;
    QStringList scriptUrls_;
    int fontSize_{15};
    bool showFrontmatter_{true};
    bool fullWidth_{false};
    QVariantMap scrollTarget_;
    QVariantMap colours_;
};

} // namespace trimark::widgets
