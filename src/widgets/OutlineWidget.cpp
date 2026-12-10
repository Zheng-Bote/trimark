/**
 * SPDX-License-Identifier: Apache-2.0
 * @file OutlineWidget.cpp
 * @brief Implementation of the contents tree.
 */
#include "widgets/OutlineWidget.hpp"

#include <QLabel>
#include <QKeyEvent>
#include <QList>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedLayout>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
#include <QVariant>

namespace {

/** @brief Item role that carries the full core::OutlineEntry. */
constexpr int kEntryRole = Qt::UserRole;

[[nodiscard]] int entryLevel(const QTreeWidgetItem* item)
{
    return item->data(0, kEntryRole).value<trimark::core::OutlineEntry>().level;
}

} // namespace

namespace trimark::widgets {

OutlineWidget::OutlineWidget(QWidget* parent)
    : QWidget(parent)
    , tree_(new QTreeWidget(this))
    , placeholder_(new QLabel(this))
    , stack_(new QStackedLayout(this))
{
    tree_->setColumnCount(1);
    tree_->setHeaderHidden(true);
    tree_->setUniformRowHeights(true);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setRootIsDecorated(true);

    placeholder_->setAlignment(Qt::AlignCenter);
    placeholder_->setWordWrap(true);

    stack_->addWidget(placeholder_);
    stack_->addWidget(tree_);
    stack_->setCurrentWidget(placeholder_);
    placeholder_->setText(tr("No document open"));

    connect(tree_, &QTreeWidget::itemClicked, this,
            [this](QTreeWidgetItem* item, int column) {
                Q_UNUSED(column);
                emitActivated(item);
            });
    connect(tree_, &QTreeWidget::itemActivated, this,
            [this](QTreeWidgetItem* item, int column) {
                Q_UNUSED(column);
                emitActivated(item);
            });
    // Return/Enter activates the current entry. Handled here so it works with
    // every platform style and emits exactly once per key press.
    tree_->installEventFilter(this);
}

OutlineWidget::~OutlineWidget() = default;

void OutlineWidget::setOutline(const core::Outline& outline)
{
    if (documentShown_ && outline == outline_) {
        return;
    }
    documentShown_ = true;
    outline_ = outline;
    if (outline.isEmpty()) {
        tree_->clear();
        showPlaceholder(tr("No headings"));
        return;
    }
    rebuild(outline);
}

void OutlineWidget::showNoDocument()
{
    documentShown_ = false;
    outline_.clear();
    tree_->clear();
    showPlaceholder(tr("No document open"));
}

QTreeWidget* OutlineWidget::tree() const noexcept
{
    return tree_;
}

QLabel* OutlineWidget::placeholder() const noexcept
{
    return placeholder_;
}

core::Outline OutlineWidget::outline() const
{
    return outline_;
}

void OutlineWidget::rebuild(const core::Outline& outline)
{
    const QString selectedAnchor =
        tree_->currentItem() != nullptr
            ? tree_->currentItem()->data(0, kEntryRole).value<core::OutlineEntry>().anchor
            : QString();
    const int scrollValue = tree_->verticalScrollBar()->value();

    // The rebuild must not look like a user action; the blocker also keeps the
    // selection from firing signals while the tree is replaced.
    const QSignalBlocker blocker(tree_);
    tree_->clear();

    QList<QTreeWidgetItem*> stack;
    for (const core::OutlineEntry& entry : outline) {
        while (!stack.isEmpty() && entryLevel(stack.last()) >= entry.level) {
            stack.removeLast();
        }
        auto* item = new QTreeWidgetItem();
        item->setText(0, entry.text);
        item->setData(0, kEntryRole, QVariant::fromValue(entry));
        if (stack.isEmpty()) {
            tree_->addTopLevelItem(item);
        } else {
            stack.last()->addChild(item);
        }
        stack.append(item);
    }
    tree_->expandAll();

    if (!selectedAnchor.isEmpty()) {
        for (QTreeWidgetItemIterator it(tree_); *it != nullptr; ++it) {
            const core::OutlineEntry entry =
                (*it)->data(0, kEntryRole).value<core::OutlineEntry>();
            if (entry.anchor == selectedAnchor) {
                tree_->setCurrentItem(*it);
                break;
            }
        }
    }
    tree_->verticalScrollBar()->setValue(scrollValue);
    stack_->setCurrentWidget(tree_);
}

void OutlineWidget::showPlaceholder(const QString& text)
{
    placeholder_->setText(text);
    stack_->setCurrentWidget(placeholder_);
}

bool OutlineWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == tree_ && event->type() == QEvent::KeyPress) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            emitActivated(tree_->currentItem());
            return true; // consumed, so the view cannot emit a second activation
        }
    }
    return QWidget::eventFilter(watched, event);
}

void OutlineWidget::emitActivated(QTreeWidgetItem* item)
{
    if (item == nullptr) {
        return;
    }
    const QVariant value = item->data(0, kEntryRole);
    if (!value.isValid()) {
        return;
    }
    Q_EMIT headingActivated(value.value<core::OutlineEntry>());
}

} // namespace trimark::widgets
