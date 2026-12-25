/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.cpp
 * @brief Implementation of the explorer panel.
 */
#include "widgets/ExplorerWidget.hpp"

#include "core/FileIdentity.hpp"
#include "widgets/MarkdownFileFilterProxy.hpp"

#include <QAbstractItemModel>
#include <QAction>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QItemSelectionModel>
#include <QMenu>
#include <QModelIndex>
#include <QPointer>
#include <QScopedValueRollback>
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
    view_->setContextMenuPolicy(Qt::CustomContextMenu);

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

    // A selection the user makes (click, keyboard navigation) outranks a path
    // that is still waiting for the model. Only our own selection calls keep
    // it, so a late model update cannot pull the user away from their choice.
    connect(view_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex&, const QModelIndex&) {
                if (!selectingProgrammatically_) {
                    pendingPath_.clear();
                }
            });

    // A path set before the model has loaded its row is selected once the row
    // appears, for example a file that was just created.
    connect(model_, &QFileSystemModel::directoryLoaded, this,
            [this](const QString&) { resolvePendingSelection(); });
    connect(proxy_, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex&, int, int) { resolvePendingSelection(); });
    connect(proxy_, &QAbstractItemModel::modelReset, this,
            [this] { resolvePendingSelection(); });
    connect(view_, &QTreeView::customContextMenuRequested, this,
            &ExplorerWidget::showContextMenu);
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

void ExplorerWidget::clearActivePath()
{
    activePath_.clear();
    pendingPath_.clear();
    const QScopedValueRollback selecting(selectingProgrammatically_, true);
    view_->setCurrentIndex(QModelIndex());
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
    const QScopedValueRollback selecting(selectingProgrammatically_, true);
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
    const QScopedValueRollback selecting(selectingProgrammatically_, true);
    view_->setCurrentIndex(proxyIndex);
    view_->scrollTo(proxyIndex);
}

QString ExplorerWidget::folderAt(const QPoint& viewportPos) const
{
    const QModelIndex root = view_->rootIndex();
    if (!root.isValid()) {
        return {};
    }
    const QModelIndex proxyIndex = view_->indexAt(viewportPos);
    if (!proxyIndex.isValid()) {
        const QModelIndex sourceRoot = proxy_->mapToSource(root);
        return sourceRoot.isValid() ? model_->filePath(sourceRoot) : QString();
    }
    const QModelIndex sourceIndex = proxy_->mapToSource(proxyIndex);
    if (!sourceIndex.isValid()) {
        return {};
    }
    const QString path = model_->filePath(sourceIndex);
    if (path.isEmpty()) {
        return {};
    }
    return model_->isDir(sourceIndex) ? path : QFileInfo(path).absolutePath();
}

std::unique_ptr<QMenu> ExplorerWidget::createContextMenu(const QPoint& viewportPos)
{
    const QString folder = folderAt(viewportPos);
    if (folder.isEmpty()) {
        return nullptr;
    }

    // "Move to Trash" only makes sense for a file row; a folder row or empty
    // space keeps the menu folder-only (deleting folders is out of scope).
    QString filePath;
    const QModelIndex hit = view_->indexAt(viewportPos);
    if (hit.isValid()) {
        const QModelIndex sourceIndex = proxy_->mapToSource(hit);
        if (sourceIndex.isValid() && !model_->isDir(sourceIndex)) {
            filePath = model_->filePath(sourceIndex);
        }
    }

    auto menu = std::make_unique<QMenu>();
    auto* action = menu->addAction(tr("New Markdown File…"));
    action->setObjectName(QStringLiteral("explorerNewFileAction"));
    // The widget may be gone while the menu is open; the context object of the
    // connection removes it, and the guard keeps the lambda from using a gap.
    const QPointer<ExplorerWidget> self(this);
    connect(action, &QAction::triggered, this, [self, folder] {
        if (!self.isNull()) {
            Q_EMIT self->newFileRequested(folder);
        }
    });

    if (!filePath.isEmpty()) {
        menu->addSeparator();
        auto* trashAction = menu->addAction(tr("Move to Trash"));
        trashAction->setObjectName(QStringLiteral("explorerTrashAction"));
        connect(trashAction, &QAction::triggered, this, [self, filePath] {
            if (!self.isNull()) {
                Q_EMIT self->trashRequested(filePath);
            }
        });
    }
    return menu;
}

void ExplorerWidget::showContextMenu(const QPoint& viewportPos)
{
    // exec() runs a nested event loop; the window can close while it is open,
    // so the widget is only touched through the guard afterwards.
    const QPointer<ExplorerWidget> self(this);
    const std::unique_ptr<QMenu> menu = createContextMenu(viewportPos);
    if (self.isNull() || menu == nullptr) {
        return;
    }
    menu->exec(view_->viewport()->mapToGlobal(viewportPos));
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
    // Activating an entry is a user choice as well; it drops a pending path
    // even when the current row does not change (for example on Return).
    pendingPath_.clear();
    const QModelIndex sourceIndex = proxy_->mapToSource(proxyIndex);
    if (model_->isDir(sourceIndex)) {
        return;
    }
    const QString path = model_->filePath(sourceIndex);
    if (path.isEmpty() || path == activePath_ || core::sameEntry(path, activePath_)) {
        return;
    }
    activePath_ = path;
    Q_EMIT fileActivated(path);
}

} // namespace trimark::widgets
