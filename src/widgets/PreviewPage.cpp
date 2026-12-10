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

    if (isMainFrame && url.hasFragment() && !this->url().isEmpty()
        && url.adjusted(QUrl::RemoveFragment) == this->url().adjusted(QUrl::RemoveFragment)) {
        return true; // in-page anchor; the page itself scrolls
    }

    // Only real link activations in the main frame reach LinkPolicy; typed,
    // redirected, form, reload and sub-frame navigations are refused silently.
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
    case core::LinkPolicy::Kind::Blocked:
        break;
    }
}

} // namespace trimark::widgets
