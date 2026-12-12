/**
 * SPDX-License-Identifier: Apache-2.0
 * @file UpdateInfo.cpp
 * @brief Implementation of the release parsing and the check schedule.
 */
#include "core/UpdateInfo.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QRegularExpression>

namespace trimark::core {

std::optional<QVersionNumber> parseReleaseVersion(const QString& text)
{
    // anchoredPattern: "$" alone would also accept a trailing newline.
    static const QRegularExpression pattern(QRegularExpression::anchoredPattern(QStringLiteral(
        R"(v?(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5}))")));
    const QRegularExpressionMatch match = pattern.match(text);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    return QVersionNumber(match.captured(1).toInt(), match.captured(2).toInt(),
                          match.captured(3).toInt());
}

std::optional<QVersionNumber> latestReleaseVersion(const QByteArray& json)
{
    if (json.isEmpty() || json.size() > kMaxReleaseResponseBytes) {
        return std::nullopt;
    }
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return std::nullopt;
    }
    const QJsonObject release = document.object();
    // "latest" never returns these, but the answer is not trusted.
    if (release.value(QStringLiteral("draft")).toBool(false)
        || release.value(QStringLiteral("prerelease")).toBool(false)) {
        return std::nullopt;
    }
    const QJsonValue tag = release.value(QStringLiteral("tag_name"));
    if (!tag.isString()) {
        return std::nullopt;
    }
    return parseReleaseVersion(tag.toString());
}

bool isNewerVersion(const QVersionNumber& candidate, const QVersionNumber& running)
{
    return !candidate.isNull() && QVersionNumber::compare(candidate, running) > 0;
}

bool isUpdateCheckDue(const QDateTime& lastAttempt, const QDateTime& now)
{
    if (!lastAttempt.isValid() || lastAttempt > now) {
        return true;
    }
    return lastAttempt.secsTo(now)
           >= std::chrono::duration_cast<std::chrono::seconds>(kUpdateCheckInterval).count();
}

} // namespace trimark::core
