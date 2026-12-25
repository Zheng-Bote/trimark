/**
 * SPDX-License-Identifier: Apache-2.0
 * @file TestFiles.hpp
 * @brief Small helpers to create file fixtures for the Qt Test suites.
 */
#pragma once

#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QString>

namespace trimark::test {

/** @brief Writes a minimal valid PNG file to @p path. */
inline bool writePng(const QString& path)
{
    QImage image(2, 2, QImage::Format_ARGB32);
    image.fill(Qt::red);
    return image.save(path, "PNG");
}

/** @brief Writes @p data to @p path, replacing any existing file. */
inline bool writeFile(const QString& path, const QByteArray& data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(data) == data.size();
}

/**
 * @brief Overwrites the existing file at @p path in one step, as one change.
 *
 * writeFile() truncates first, so a file watcher can read the empty file in
 * between and report two changes. This function writes over the old content
 * instead. @p data must not be shorter than it; otherwise nothing is written.
 */
inline bool overwriteFile(const QString& path, const QByteArray& data)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite | QIODevice::ExistingOnly) || data.size() < file.size()) {
        return false;
    }
    return file.write(data) == data.size();
}

} // namespace trimark::test
