/**
 * SPDX-License-Identifier: Apache-2.0
 * @file OutlineWidget.hpp
 * @brief Contents tab: the headings of the open document as a tree.
 */
#pragma once

#include "core/Outline.hpp"

#include <QWidget>

class QLabel;
class QStackedLayout;
class QTreeWidget;
class QTreeWidgetItem;

namespace trimark::widgets {

/**
 * @brief Tree of the document headings with placeholders.
 *
 * setOutline() rebuilds the tree only when the outline actually changed, so a
 * render that produces the same headings never disturbs the user's selection
 * or scroll position. Each item shows the heading as plain text (setText never
 * interprets markup), and an activation is reported once through
 * headingActivated(). Without a document the widget shows "No document open",
 * with a document that has no headings "No headings".
 */
class OutlineWidget final : public QWidget {
    Q_OBJECT

public:
    explicit OutlineWidget(QWidget* parent = nullptr);
    ~OutlineWidget() override;

    /** @brief Replaces the outline; a rebuilt tree keeps selection and scroll. */
    void setOutline(const core::Outline& outline);
    /** @brief Shows "No document open" and forgets the current outline. */
    void showNoDocument();

    [[nodiscard]] QTreeWidget* tree() const noexcept;
    [[nodiscard]] QLabel* placeholder() const noexcept;
    [[nodiscard]] core::Outline outline() const;

Q_SIGNALS:
    /** @brief The user activated @p entry by click or Return/Enter. */
    void headingActivated(const trimark::core::OutlineEntry& entry);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void rebuild(const core::Outline& outline);
    void showPlaceholder(const QString& text);
    void emitActivated(QTreeWidgetItem* item);

    QTreeWidget* tree_;
    QLabel* placeholder_;
    QStackedLayout* stack_;
    core::Outline outline_;
    bool documentShown_{false};
};

} // namespace trimark::widgets
