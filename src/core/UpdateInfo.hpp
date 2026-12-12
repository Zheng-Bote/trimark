/**
 * SPDX-License-Identifier: Apache-2.0
 * @file UpdateInfo.hpp
 * @brief Reading the latest release from GitHub's answer and deciding when to ask (ADR 0007).
 */
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVersionNumber>

#include <chrono>
#include <optional>

namespace trimark::core {

/** @brief GitHub REST endpoint of the latest release (drafts and pre-releases excluded). */
inline constexpr auto kLatestReleaseApiUrl =
    "https://api.github.com/repos/Zheng-Bote/trimark/releases/latest";

/** @brief Page the status-bar entry opens; never taken from a response. */
inline constexpr auto kLatestReleasePageUrl =
    "https://github.com/Zheng-Bote/trimark/releases/latest";

/** @brief Largest answer that is read; a release object is a few KiB. */
inline constexpr qsizetype kMaxReleaseResponseBytes = 256 * 1024;

/** @brief Least time between two attempts. */
inline constexpr std::chrono::hours kUpdateCheckInterval{24};

/**
 * @brief Parses a release version: `x.y.z` with an optional leading `v`.
 *
 * Each part is a decimal number without leading zeros and at most six digits;
 * anything else, including suffixes such as `-rc1`, is rejected.
 */
[[nodiscard]] std::optional<QVersionNumber> parseReleaseVersion(const QString& text);

/**
 * @brief The version of the latest release in GitHub's JSON answer.
 *
 * The answer is untrusted: it must be at most kMaxReleaseResponseBytes, a JSON
 * object whose `draft` and `prerelease` are not `true`, with a `tag_name`
 * accepted by parseReleaseVersion. Anything else yields nullopt.
 */
[[nodiscard]] std::optional<QVersionNumber> latestReleaseVersion(const QByteArray& json);

/** @brief True when @p candidate is a greater version than @p running. */
[[nodiscard]] bool isNewerVersion(const QVersionNumber& candidate, const QVersionNumber& running);

/**
 * @brief True when a check may be sent at @p now.
 *
 * Due when no attempt is recorded (invalid @p lastAttempt), the last one is at
 * least kUpdateCheckInterval ago, or it lies in the future (clock changed).
 */
[[nodiscard]] bool isUpdateCheckDue(const QDateTime& lastAttempt, const QDateTime& now);

} // namespace trimark::core
