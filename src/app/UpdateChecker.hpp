/**
 * SPDX-License-Identifier: Apache-2.0
 * @file UpdateChecker.hpp
 * @brief Asks GitHub for the latest release in the background (feature update-check, ADR 0007).
 */
#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVersionNumber>

#include <optional>

class QNetworkAccessManager;
class QNetworkReply;

namespace trimark::app {

/**
 * @brief One asynchronous request for the latest release.
 *
 * start() sends a single GET with GitHub's media type and a TriMark user agent,
 * a 10 s transfer timeout and no redirect to a less safe scheme. The answer is
 * read up to core::kMaxReleaseResponseBytes and parsed by
 * core::latestReleaseVersion. Every failure (no network, timeout, HTTP status
 * other than 200, oversize or invalid answer) ends in finished(nullopt) and an
 * info log line; nothing is shown to the user. Destroying the checker aborts a
 * request in flight without emitting finished().
 */
class UpdateChecker final : public QObject {
    Q_OBJECT

public:
    /** @param url endpoint; production uses core::kLatestReleaseApiUrl, tests a local server. */
    explicit UpdateChecker(const QUrl& url, QObject* parent = nullptr);
    ~UpdateChecker() override;

    UpdateChecker(const UpdateChecker&) = delete;
    UpdateChecker& operator=(const UpdateChecker&) = delete;

    /** @brief Sends the request; does nothing while one is running. */
    void start();

    /** @brief True while a request is in flight. */
    [[nodiscard]] bool isRunning() const noexcept;

    /** @brief Replaces the endpoint for the next start(); tests point it at a local server. */
    void setUrl(const QUrl& url);

    /** @brief Transfer timeout in milliseconds, default 10000; tests shorten it. */
    void setTimeoutMs(int milliseconds);

Q_SIGNALS:
    /** @brief The latest release version, or nullopt when none could be read. */
    void finished(std::optional<QVersionNumber> version);

private:
    void readAvailable();
    void handleFinished();

    QUrl url_;
    QNetworkAccessManager* network_;
    QPointer<QNetworkReply> reply_;
    QByteArray body_;
    bool tooLarge_{false};
    int timeoutMs_{10000};
};

} // namespace trimark::app
