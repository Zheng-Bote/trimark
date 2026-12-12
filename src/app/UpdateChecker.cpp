/**
 * SPDX-License-Identifier: Apache-2.0
 * @file UpdateChecker.cpp
 * @brief Implementation of the background release check.
 */
#include "app/UpdateChecker.hpp"

#include "core/BuildInfo.hpp"
#include "core/UpdateInfo.hpp"

#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace trimark::app {

namespace {
Q_LOGGING_CATEGORY(lcUpdate, "trimark.update")
} // namespace

UpdateChecker::UpdateChecker(const QUrl& url, QObject* parent)
    : QObject(parent)
    , url_(url)
    , network_(new QNetworkAccessManager(this))
{
}

UpdateChecker::~UpdateChecker()
{
    if (reply_) {
        // No finished() from a checker that is going away.
        reply_->disconnect(this);
        reply_->abort();
        reply_->deleteLater();
    }
}

void UpdateChecker::start()
{
    if (reply_) {
        return;
    }
    body_.clear();
    tooLarge_ = false;

    QNetworkRequest request(url_);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TriMark/%1").arg(core::applicationVersion()));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute,
                         QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute,
                         QNetworkRequest::Manual);
    request.setTransferTimeout(timeoutMs_);

    reply_ = network_->get(request);
    connect(reply_, &QIODevice::readyRead, this, &UpdateChecker::readAvailable);
    connect(reply_, &QNetworkReply::finished, this, &UpdateChecker::handleFinished);
}

bool UpdateChecker::isRunning() const noexcept
{
    return !reply_.isNull();
}

void UpdateChecker::setUrl(const QUrl& url)
{
    url_ = url;
}

void UpdateChecker::setTimeoutMs(int milliseconds)
{
    timeoutMs_ = milliseconds;
}

void UpdateChecker::readAvailable()
{
    if (!reply_ || tooLarge_) {
        return;
    }
    body_ += reply_->read(core::kMaxReleaseResponseBytes + 1 - body_.size());
    if (body_.size() > core::kMaxReleaseResponseBytes) {
        tooLarge_ = true;
        reply_->abort(); // emits finished(), handled below
    }
}

void UpdateChecker::handleFinished()
{
    QNetworkReply* reply = reply_.data();
    if (reply == nullptr) {
        return;
    }
    reply_.clear();
    reply->deleteLater();
    if (!tooLarge_) {
        body_ += reply->read(core::kMaxReleaseResponseBytes + 1 - body_.size());
    }

    std::optional<QVersionNumber> version;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (tooLarge_ || body_.size() > core::kMaxReleaseResponseBytes) {
        qCInfo(lcUpdate) << "update check: answer larger than the limit";
    } else if (reply->error() != QNetworkReply::NoError) {
        qCInfo(lcUpdate) << "update check failed:" << reply->errorString();
    } else if (status != 200) {
        qCInfo(lcUpdate) << "update check: HTTP status" << status;
    } else {
        version = core::latestReleaseVersion(body_);
        if (!version.has_value()) {
            qCInfo(lcUpdate) << "update check: no valid release in the answer";
        }
    }
    body_.clear();
    Q_EMIT finished(version);
}

} // namespace trimark::app
