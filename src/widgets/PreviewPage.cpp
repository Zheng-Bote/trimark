/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewPage.cpp
 * @brief Implementation of the preview navigation rules.
 */
#include "widgets/PreviewPage.hpp"

#include "core/LinkPolicy.hpp"

#include <QWebEngineNewWindowRequest>

namespace trimark::widgets {

PreviewPage::PreviewPage(QWebEngineProfile* profile, QObject* parent)
    : QWebEnginePage(profile, parent)
{
    connect(this, &QWebEnginePage::newWindowRequested, this,
            [this](QWebEngineNewWindowRequest& request) {
                handleNewWindowRequest(request.requestedUrl());
            });
}

PreviewPage::~PreviewPage() = default;

void PreviewPage::setRootPath(const QString& rootPath)
{
    rootPath_ = rootPath;
}

QString PreviewPage::rootPath() const
{
    return rootPath_;
}

QUrl PreviewPage::shellUrl()
{
    return QUrl(QStringLiteral("trimark://app/preview/shell.html"));
}

void PreviewPage::handleNewWindowRequest(const QUrl& url)
{
    routeLink(url);
}

bool PreviewPage::acceptNavigationRequest(const QUrl& url,
                                          NavigationType type,
                                          bool isMainFrame)
{
    // The shell is loaded exactly once, by the widget, and only in the main
    // frame with the exact URL the widget requested.
    if (isMainFrame && !shellLoaded_ && type != NavigationTypeLinkClicked
        && url == shellUrl()) {
        shellLoaded_ = true;
        return true;
    }

    // The page never navigates for an in-page link: a fragment target is
    // reported to the widget, which scrolls to the heading anchor itself. All
    // other requests except real link activations are refused silently.
    if (isMainFrame && type == NavigationTypeLinkClicked) {
        routeLink(url);
    }
    return false;
}

QWebEnginePage* PreviewPage::createWindow(WebWindowType type)
{
    Q_UNUSED(type);
    return nullptr;
}

void PreviewPage::routeLink(const QUrl& url)
{
    // A link into this document (only the fragment differs) never navigates:
    // it is reported so the widget can scroll to the heading anchor itself,
    // which also handles the lower-case fallback and a missing anchor.
    if (url.hasFragment() && !this->url().isEmpty()
        && url.adjusted(QUrl::RemoveFragment) == this->url().adjusted(QUrl::RemoveFragment)) {
        Q_EMIT inPageLinkRequested(
            QUrl::fromPercentEncoding(url.fragment(QUrl::FullyEncoded).toUtf8()));
        return;
    }

    const core::LinkPolicy::Result classified =
        core::LinkPolicy::classify(url.toString(QUrl::FullyEncoded), rootPath_);
    switch (classified.kind) {
    case core::LinkPolicy::Kind::External:
        Q_EMIT externalLinkRequested(url);
        break;
    case core::LinkPolicy::Kind::LocalMarkdown:
        Q_EMIT openFileRequested(classified.path);
        break;
    case core::LinkPolicy::Kind::InPage:
        Q_EMIT inPageLinkRequested(
            QUrl::fromPercentEncoding(url.fragment(QUrl::FullyEncoded).toUtf8()));
        break;
    case core::LinkPolicy::Kind::Blocked:
        break;
    }
}

} // namespace trimark::widgets
