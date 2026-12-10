/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MarkdownFileFilterProxy.hpp
 * @brief Explorer filter that accepts directories and Markdown files only.
 */
#pragma once

#include <QSortFilterProxyModel>
#include <QString>

namespace trimark::widgets {

/**
 * @brief Filters a QFileSystemModel to Markdown files and keeps directories.
 *
 * Directories are always accepted and sort before files. Files are accepted
 * only if their suffix is md, markdown or mdown, compared case-insensitively
 * on every platform. Recursive filtering is disabled, so empty folders stay
 * visible and no deep traversal happens.
 */
class MarkdownFileFilterProxy final : public QSortFilterProxyModel {
    Q_OBJECT

public:
    explicit MarkdownFileFilterProxy(QObject* parent = nullptr);
    ~MarkdownFileFilterProxy() override;

    /** @brief Returns true if @p fileName has a Markdown suffix. */
    [[nodiscard]] static bool isMarkdownFile(const QString& fileName);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;
};

} // namespace trimark::widgets
