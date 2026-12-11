/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.cpp
 * @brief Implementation of the explorer panel.
 */
#include "widgets/ExplorerWidget.hpp"

#include "widgets/MarkdownFileFilterProxy.hpp"

#include <QAbstractItemModel>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QModelIndex>
#include <QTreeView>
#include <QVBoxLayout>

namespace trimark::widgets {

ExplorerWidget::ExplorerWidget(QWidget* parent)
    : QWidget(parent)
    , model_(new QFileSystemModel(this))
    , proxy_(new MarkdownFileFilterProxy(this))
    , view_(new QTreeView(this))
{
    model_->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    model_->setReadOnly(true);
    model_->setResolveSymlinks(false);

    proxy_->setSourceModel(model_);

    view_->setModel(proxy_);
    view_->setRootIsDecorated(true);
    view_->setUniformRowHeights(true);
    view_->setAnimated(false);
    view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view_->setSelectionMode(QAbstractItemView::SingleSelection);
    view_->setSelectionBehavior(QAbstractItemView::SelectRows);
    view_->setHeaderHidden(true);
    view_->hideColumn(1);
    view_->hideColumn(2);
    view_->hideColumn(3);
    view_->sortByColumn(0, Qt::AscendingOrder);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(view_);

    // Single click and platform activation both open; plain arrow navigation
    // only changes the current row. A double click arrives as click plus
    // activation, which activateIndex() collapses to one emission.
    connect(view_, &QTreeView::clicked, this,
            [this](const QModelIndex& index) { activateIndex(index); });
    connect(view_, &QTreeView::activated, this,
            [this](const QModelIndex& index) { activateIndex(index); });

    // A path set before the model has loaded its row is selected once the row
    // appears, for example a file that was just created.
    connect(model_, &QFileSystemModel::directoryLoaded, this,
            [this](const QString&) { resolvePendingSelection(); });
    connect(proxy_, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex&, int, int) { resolvePendingSelection(); });
    connect(proxy_, &QAbstractItemModel::modelReset, this,
            [this] { resolvePendingSelection(); });
}

ExplorerWidget::~ExplorerWidget() = default;

void ExplorerWidget::openFolder(const QString& path)
{
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const QModelIndex sourceRoot = model_->setRootPath(absolute);
    proxy_->sort(0, Qt::AscendingOrder);
    view_->setRootIndex(proxy_->mapFromSource(sourceRoot));
    activePath_.clear();
    pendingPath_.clear();
}

void ExplorerWidget::setActivePath(const QString& path)
{
    activePath_ = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
    if (activePath_.isEmpty()) {
        pendingPath_.clear();
        return;
    }
    selectPath(activePath_);
}

QString ExplorerWidget::selectedPath() const
{
    const QModelIndex current = view_->currentIndex();
    if (!current.isValid()) {
        return {};
    }
    const QModelIndex sourceIndex = proxy_->mapToSource(current);
    if (!sourceIndex.isValid()) {
        return {};
    }
    return model_->filePath(sourceIndex);
}

void ExplorerWidget::selectPath(const QString& path)
{
    const QModelIndex proxyIndex = proxy_->mapFromSource(model_->index(path));
    if (!proxyIndex.isValid()) {
        pendingPath_ = path;
        return;
    }
    pendingPath_.clear();
    view_->setCurrentIndex(proxyIndex);
    view_->scrollTo(proxyIndex);
}

void ExplorerWidget::resolvePendingSelection()
{
    if (pendingPath_.isEmpty()) {
        return;
    }
    const QModelIndex proxyIndex = proxy_->mapFromSource(model_->index(pendingPath_));
    if (!proxyIndex.isValid()) {
        return;
    }
    pendingPath_.clear();
    view_->setCurrentIndex(proxyIndex);
    view_->scrollTo(proxyIndex);
}

QTreeView* ExplorerWidget::view() const noexcept
{
    return view_;
}

QFileSystemModel* ExplorerWidget::fileSystemModel() const noexcept
{
    return model_;
}

MarkdownFileFilterProxy* ExplorerWidget::proxyModel() const noexcept
{
    return proxy_;
}

void ExplorerWidget::activateIndex(const QModelIndex& proxyIndex)
{
    if (!proxyIndex.isValid()) {
        return;
    }
    const QModelIndex sourceIndex = proxy_->mapToSource(proxyIndex);
    if (model_->isDir(sourceIndex)) {
        return;
    }
    const QString path = model_->filePath(sourceIndex);
    if (path.isEmpty() || path == activePath_) {
        return;
    }
    activePath_ = path;
    Q_EMIT fileActivated(path);
}

} // namespace trimark::widgets
