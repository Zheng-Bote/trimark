/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.cpp
 * @brief Implementation of the explorer panel.
 */
#include "widgets/ExplorerWidget.hpp"

#include <QDir>
#include <QFileInfo>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QVBoxLayout>

namespace trimark::widgets {

ExplorerWidget::ExplorerWidget(QWidget* parent)
    : QWidget(parent)
    , model_(this)
    , proxy_(this)
    , view_(this)
{
    model_.setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    model_.setReadOnly(true);
    model_.setResolveSymlinks(false);

    proxy_.setSourceModel(&model_);

    view_.setModel(&proxy_);
    view_.setRootIsDecorated(true);
    view_.setUniformRowHeights(true);
    view_.setAnimated(false);
    view_.setEditTriggers(QAbstractItemView::NoEditTriggers);
    view_.setSelectionMode(QAbstractItemView::SingleSelection);
    view_.setSelectionBehavior(QAbstractItemView::SelectRows);
    view_.setHeaderHidden(true);
    view_.hideColumn(1);
    view_.hideColumn(2);
    view_.hideColumn(3);
    view_.sortByColumn(0, Qt::AscendingOrder);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(&view_);

    connect(&view_, &QTreeView::activated, this,
            [this](const QModelIndex& index) { activateIndex(index); });
    connect(&view_, &QTreeView::doubleClicked, this,
            [this](const QModelIndex& index) { activateIndex(index); });
    if (QItemSelectionModel* selection = view_.selectionModel(); selection != nullptr) {
        connect(selection, &QItemSelectionModel::currentChanged, this,
                [this](const QModelIndex& current, const QModelIndex&) {
                    handleCurrentChanged(current);
                });
    }
}

ExplorerWidget::~ExplorerWidget() = default;

void ExplorerWidget::openFolder(const QString& path)
{
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const QModelIndex sourceRoot = model_.setRootPath(absolute);
    proxy_.sort(0, Qt::AscendingOrder);
    view_.setRootIndex(proxy_.mapFromSource(sourceRoot));
}

QTreeView* ExplorerWidget::view() const noexcept
{
    return const_cast<QTreeView*>(&view_);
}

QFileSystemModel* ExplorerWidget::fileSystemModel() const noexcept
{
    return const_cast<QFileSystemModel*>(&model_);
}

MarkdownFileFilterProxy* ExplorerWidget::proxyModel() const noexcept
{
    return const_cast<MarkdownFileFilterProxy*>(&proxy_);
}

void ExplorerWidget::handleCurrentChanged(const QModelIndex& current)
{
    activateIndex(current);
}

void ExplorerWidget::activateIndex(const QModelIndex& proxyIndex)
{
    if (!proxyIndex.isValid()) {
        return;
    }
    const QModelIndex sourceIndex = proxy_.mapToSource(proxyIndex);
    if (!model_.isDir(sourceIndex)) {
        const QString path = model_.filePath(sourceIndex);
        if (!path.isEmpty()) {
            Q_EMIT fileActivated(path);
        }
    }
}

} // namespace trimark::widgets
