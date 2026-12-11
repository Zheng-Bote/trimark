/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.hpp
 * @brief Explorer panel listing Markdown files of an opened folder.
 */
#pragma once

#include <QString>
#include <QWidget>

#include <memory>

class QFileSystemModel;
class QMenu;
class QModelIndex;
class QPoint;
class QTreeView;

namespace trimark::widgets {

class MarkdownFileFilterProxy;

/**
 * @brief Explorer panel backed by QFileSystemModel and the Markdown filter.
 *
 * Opening a folder only sets the model root; QFileSystemModel populates the
 * rows asynchronously, so a folder with thousands of files does not block the
 * GUI thread. A Markdown file opens on a single click and on activation; plain
 * arrow-key navigation never opens it. fileActivated is emitted at most once per
 * user action and not again for the document that is already open; the owner
 * keeps that path in sync through setActivePath().
 */
class ExplorerWidget final : public QWidget {
    Q_OBJECT

public:
    explicit ExplorerWidget(QWidget* parent = nullptr);
    ~ExplorerWidget() override;

    /** @brief Shows @p path as the new root folder and forgets the active file. */
    void openFolder(const QString& path);

    /**
     * @brief Sets the document that is actually open in the window.
     *
     * A click on that path is not announced again. The window updates this on
     * every successful load and after a failed load with the path that is still
     * current, so returning from a preview link or retrying a failed load works.
     * The entry is selected as soon as the model knows it; a file the model has
     * not loaded yet is remembered and selected when its row appears. A
     * selection the user makes in the meantime drops the remembered path, so a
     * late model update never moves the selection away from that choice.
     */
    void setActivePath(const QString& path);

    /**
     * @brief Deselects the tree without announcing a click.
     *
     * Used after the open document was closed (for example through "Move to
     * Trash"), so a later click on the same row opens it again.
     */
    void clearActivePath();

    /** @brief Path of the currently selected entry, empty when nothing is selected. */
    [[nodiscard]] QString selectedPath() const;

    [[nodiscard]] QTreeView* view() const noexcept;
    [[nodiscard]] QFileSystemModel* fileSystemModel() const noexcept;
    [[nodiscard]] MarkdownFileFilterProxy* proxyModel() const noexcept;

    /**
     * @brief Target folder of a context-menu request at @p viewportPos.
     *
     * Returns the folder under the position, the folder of a file under it, or
     * the opened root when no row is hit; empty when no folder is open.
     */
    [[nodiscard]] QString folderAt(const QPoint& viewportPos) const;

    /**
     * @brief Builds the explorer context menu for @p viewportPos.
     *
     * Contains the "New Markdown File…" entry, which emits
     * newFileRequested(folder) with the folder captured at build time, and —
     * only for a file row — "Move to Trash" behind a separator, which emits
     * trashRequested(path) with the file captured at build time. Returns
     * nullptr when no folder is open. The caller owns the menu.
     */
    [[nodiscard]] std::unique_ptr<QMenu> createContextMenu(const QPoint& viewportPos);

Q_SIGNALS:
    void fileActivated(const QString& path);
    void newFileRequested(const QString& folder);
    /** @brief "Move to Trash" was chosen for the file at @p path. */
    void trashRequested(const QString& path);

private:
    void activateIndex(const QModelIndex& proxyIndex);
    void selectPath(const QString& path);
    void resolvePendingSelection();
    void showContextMenu(const QPoint& viewportPos);

    QFileSystemModel* model_;
    MarkdownFileFilterProxy* proxy_;
    QTreeView* view_;
    QString activePath_;
    QString pendingPath_;
    bool selectingProgrammatically_ = false;
};

} // namespace trimark::widgets
