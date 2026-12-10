/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MarkdownFileFilterProxy.cpp
 * @brief Implementation of the explorer Markdown filter.
 */
#include "widgets/MarkdownFileFilterProxy.hpp"

#include <QFileInfo>
#include <QFileSystemModel>
#include <QModelIndex>

#include <algorithm>

namespace trimark::widgets {

MarkdownFileFilterProxy::MarkdownFileFilterProxy(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setRecursiveFilteringEnabled(false);
    setDynamicSortFilter(true);
    setSortCaseSensitivity(Qt::CaseInsensitive);
}

MarkdownFileFilterProxy::~MarkdownFileFilterProxy() = default;

bool MarkdownFileFilterProxy::isMarkdownFile(const QString& fileName)
{
    const QString suffix = QFileInfo(fileName).suffix().toLower();
    return suffix == QStringLiteral("md") || suffix == QStringLiteral("markdown")
           || suffix == QStringLiteral("mdown");
}

bool MarkdownFileFilterProxy::filterAcceptsRow(int sourceRow,
                                               const QModelIndex& sourceParent) const
{
    const QAbstractItemModel* source = sourceModel();
    if (source == nullptr) {
        return false;
    }
    const QModelIndex index = source->index(sourceRow, 0, sourceParent);
    if (!index.isValid()) {
        return false;
    }

    const auto* fileSystemModel = qobject_cast<const QFileSystemModel*>(source);
    if (fileSystemModel != nullptr) {
        if (fileSystemModel->isDir(index)) {
            return true;
        }
        return isMarkdownFile(fileSystemModel->fileName(index));
    }

    const QFileInfo info(index.data(QFileSystemModel::FilePathRole).toString());
    return info.isDir() || isMarkdownFile(info.fileName());
}

bool MarkdownFileFilterProxy::lessThan(const QModelIndex& left, const QModelIndex& right) const
{
    const auto* fileSystemModel = qobject_cast<const QFileSystemModel*>(sourceModel());
    if (fileSystemModel == nullptr) {
        return QSortFilterProxyModel::lessThan(left, right);
    }

    const bool leftIsDir = fileSystemModel->isDir(left);
    const bool rightIsDir = fileSystemModel->isDir(right);
    if (leftIsDir != rightIsDir) {
        return leftIsDir;
    }

    const QString leftName = fileSystemModel->fileName(left);
    const QString rightName = fileSystemModel->fileName(right);
    return QString::localeAwareCompare(leftName, rightName) < 0;
}

} // namespace trimark::widgets
