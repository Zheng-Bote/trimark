/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExplorerWidget.hpp
 * @brief Explorer panel listing Markdown files of an opened folder.
 */
#pragma once

#include "widgets/MarkdownFileFilterProxy.hpp"

#include <QFileSystemModel>
#include <QString>
#include <QTreeView>
#include <QWidget>

namespace trimark::widgets {

/**
 * @brief Explorer panel backed by QFileSystemModel and the Markdown filter.
 *
 * Opening a folder only sets the model root; QFileSystemModel populates the
 * rows asynchronously, so a folder with thousands of files does not block the
 * GUI thread. Selecting a Markdown file emits fileActivated.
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
    void handleCurrentChanged(const QModelIndex& current);
    void activateIndex(const QModelIndex& proxyIndex);

    QFileSystemModel model_;
    MarkdownFileFilterProxy proxy_;
    QTreeView view_;
};

} // namespace trimark::widgets
