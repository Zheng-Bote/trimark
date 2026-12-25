/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FileIdentity.cpp
 * @brief Implementation of the path comparisons.
 */
#include "core/FileIdentity.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace {

[[nodiscard]] bool equalExceptCase(const QString& first, const QString& second)
{
    return first.compare(second, Qt::CaseInsensitive) == 0;
}

/**
 * @brief True when two existing symlinks are one link in two spellings.
 *
 * std::filesystem::equivalent follows links and cannot tell two links to one
 * target apart, so the folder decides: it lists one entry for one link, and two
 * entries when the volume is case-sensitive and both spellings exist.
 */
[[nodiscard]] bool sameLink(const QFileInfo& first, const QFileInfo& second)
{
    const QString name = first.fileName();
    if (!equalExceptCase(name, second.fileName())
        || !trimark::core::samePath(first.absolutePath(), second.absolutePath())) {
        return false;
    }
    const QStringList entries = QDir(first.absolutePath())
                                    .entryList(QDir::AllEntries | QDir::Hidden | QDir::System
                                               | QDir::NoDotAndDotDot);
    return std::ranges::count_if(entries, [&name](const QString& entry) {
               return equalExceptCase(entry, name);
           })
           == 1;
}

} // namespace

namespace trimark::core {

bool samePath(const QString& first, const QString& second)
{
    if (first.isEmpty() || second.isEmpty()) {
        return false;
    }
    const QFileInfo firstInfo(first);
    const QFileInfo secondInfo(second);
    if (firstInfo.absoluteFilePath() == secondInfo.absoluteFilePath()) {
        return true;
    }
    const QString firstCanonical = firstInfo.canonicalFilePath();
    const QString secondCanonical = secondInfo.canonicalFilePath();
    if (firstCanonical.isEmpty() || secondCanonical.isEmpty()) {
        return false;
    }
    if (firstCanonical == secondCanonical) {
        return true;
    }
    // On Windows the canonical path keeps the case it was asked with. Paths that
    // differ only in case are the same file when the file system says so; on a
    // case-sensitive volume they are two files.
    if (!equalExceptCase(firstCanonical, secondCanonical)) {
        return false;
    }
    std::error_code error;
    return std::filesystem::equivalent(QFileInfo(firstCanonical).filesystemFilePath(),
                                       QFileInfo(secondCanonical).filesystemFilePath(), error)
           && !error;
}

QString entryPath(const QString& path)
{
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo info(path);
    const QString folder = QFileInfo(info.absolutePath()).canonicalFilePath();
    if (folder.isEmpty()) {
        return {}; // like moveFileToTrash(): a vanished folder is refused
    }
    return QDir::cleanPath(folder + QLatin1Char('/') + info.fileName());
}

bool sameEntry(const QString& first, const QString& second)
{
    const QString firstEntry = entryPath(first);
    if (firstEntry.isEmpty() || second.isEmpty()) {
        return false;
    }
    if (firstEntry == entryPath(second)) {
        return true;
    }
    const QFileInfo firstInfo(first);
    const QFileInfo secondInfo(second);
    if (firstInfo.isSymLink() != secondInfo.isSymLink()) {
        return false;
    }
    return firstInfo.isSymLink() ? sameLink(firstInfo, secondInfo) : samePath(first, second);
}

} // namespace trimark::core
