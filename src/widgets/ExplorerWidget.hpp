/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.hpp
 * @brief Explorer panel listing Markdown files of an opened folder.
 */
#pragma once

#include <QString>
#include <QWidget>

class QFileSystemModel;
class QModelIndex;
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
 * user action and not again for the path that was opened last.
 */
class ExplorerWidget final : public QWidget {
    Q_OBJECT

public:
    explicit ExplorerWidget(QWidget* parent = nullptr);
    ~ExplorerWidget() override;

    /** @brief Shows @p path as the new root folder. */
    void openFolder(const QString& path);

    [[nodiscard]] QTreeView* view() const noexcept;
    [[nodiscard]] QFileSystemModel* fileSystemModel() const noexcept;
    [[nodiscard]] MarkdownFileFilterProxy* proxyModel() const noexcept;

Q_SIGNALS:
    void fileActivated(const QString& path);

private:
    void activateIndex(const QModelIndex& proxyIndex);

    QFileSystemModel* model_;
    MarkdownFileFilterProxy* proxy_;
    QTreeView* view_;
    QString lastActivatedPath_;
};

} // namespace trimark::widgets
