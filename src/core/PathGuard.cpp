/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PathGuard.cpp
 * @brief Implementation of the shared lexical path rejection.
 */
#include "core/PathGuard.hpp"

#include <QRegularExpression>

namespace {

[[nodiscard]] bool isSlash(QChar character)
{
    return character == QLatin1Char('/') || character == QLatin1Char('\\');
}

} // namespace

namespace trimark::core {

bool PathGuard::isLexicallyRejected(const QString& path)
{
    if (path.isEmpty()) {
        return true;
    }

    // UNC, mixed-slash UNC, \\?\ and \\.\ all start with two slashes of any kind.
    if (path.size() >= 2 && isSlash(path.at(0)) && isSlash(path.at(1))) {
        return true;
    }

    // Drive-relative paths such as C:foo are not allowed; C:/foo and C:\foo are.
    static const QRegularExpression driveRelative(QStringLiteral("^[A-Za-z]:(?![\\\\/])"));
    if (driveRelative.match(path).hasMatch()) {
        return true;
    }

#ifdef Q_OS_WIN
    // A single leading slash or backslash probes the current drive root.
    if (isSlash(path.at(0))) {
        return true;
    }
#endif

    return false;
}

} // namespace trimark::core
