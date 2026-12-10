/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.cpp
 * @brief Implementation of the explorer panel.
 */
#include "widgets/ExplorerWidget.hpp"

#include "widgets/MarkdownFileFilterProxy.hpp"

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
}

ExplorerWidget::~ExplorerWidget() = default;

void ExplorerWidget::openFolder(const QString& path)
{
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const QModelIndex sourceRoot = model_->setRootPath(absolute);
    proxy_->sort(0, Qt::AscendingOrder);
    view_->setRootIndex(proxy_->mapFromSource(sourceRoot));
    activePath_.clear();
}

void ExplorerWidget::setActivePath(const QString& path)
{
    activePath_ = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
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
