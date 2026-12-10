/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_previewpage.cpp
 * @brief Tests for the preview navigation and new-window policy.
 */
#include "widgets/PreviewPage.hpp"

#include "TestFiles.hpp"
#include "core/PreviewUrl.hpp"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QWebEngineProfile>
#include <QWebEngineUrlScheme>

#include <memory>

using trimark::widgets::PreviewPage;

class TestPreviewPage : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void acceptsShellExactlyOnce();
    void refusesNavigationAway();
    void refusesNonLinkNavigationsSilently();
    void refusesUnsafeLinksSilently();
    void reportsExternalLinks();
    void reportsLocalMarkdownLinks();
    void reportsInPageLinksWithoutNavigating();
    void ignoresInPageAnchorsAndEmptyUrls();
    void handlesNewWindowsWithoutOpeningThem();
    void neverCreatesWindows();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QWebEngineProfile> profile_;
    std::unique_ptr<PreviewPage> page_;
    QString markdown_;
};

void TestPreviewPage::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    markdown_ = dir_->path() + QStringLiteral("/page.md");
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("# page\n")));

    profile_ = std::make_unique<QWebEngineProfile>();
    page_ = std::make_unique<PreviewPage>(profile_.get());
    page_->setRootPath(dir_->path());
}

void TestPreviewPage::cleanup()
{
    page_.reset();
    profile_.reset();
    dir_.reset();
}

// mvp-reader-2-preview AC-6: the shell is accepted exactly once, only in the main frame.
void TestPreviewPage::acceptsShellExactlyOnce()
{
    // A sub-frame request for the shell is refused and never marks it loaded.
    QVERIFY(!page_->acceptNavigationRequest(PreviewPage::shellUrl(),
                                            QWebEnginePage::NavigationTypeTyped, false));
    // A shell URL with a query is not the exact shell URL.
    QVERIFY(!page_->acceptNavigationRequest(
        QUrl(QStringLiteral("trimark://app/preview/shell.html?x=1")),
        QWebEnginePage::NavigationTypeTyped, true));

    QVERIFY(page_->acceptNavigationRequest(PreviewPage::shellUrl(),
                                           QWebEnginePage::NavigationTypeTyped, true));
    QVERIFY(!page_->acceptNavigationRequest(PreviewPage::shellUrl(),
                                            QWebEnginePage::NavigationTypeTyped, true));
    QVERIFY(!page_->acceptNavigationRequest(PreviewPage::shellUrl(),
                                            QWebEnginePage::NavigationTypeLinkClicked, true));
}

// mvp-reader-2-preview AC-6: typed, redirected, form, reload and sub-frame navigations are silent.
void TestPreviewPage::refusesNonLinkNavigationsSilently()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);

    const QUrl url(QStringLiteral("https://example.com/docs"));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeTyped, true));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeRedirect, true));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeFormSubmitted,
                                            true));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeReload, true));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeLinkClicked,
                                            false));

    QCOMPARE(external.count(), 0);
    QCOMPARE(local.count(), 0);
}

// mvp-reader-2-preview AC-6: unsafe link targets are refused without any signal.
void TestPreviewPage::refusesUnsafeLinksSilently()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);

    QVERIFY(!page_->acceptNavigationRequest(QUrl(QStringLiteral("javascript:alert(1)")),
                                            QWebEnginePage::NavigationTypeLinkClicked, true));
    QVERIFY(!page_->acceptNavigationRequest(
        QUrl(QStringLiteral("trimark://doc/link?path=")
             + trimark::core::PreviewUrl::encodePath(dir_->path()
                                                     + QStringLiteral("/note.txt"))),
        QWebEnginePage::NavigationTypeLinkClicked, true));

    QCOMPARE(external.count(), 0);
    QCOMPARE(local.count(), 0);
}

// mvp-reader-2-preview AC-6: the preview never navigates to another document.
void TestPreviewPage::refusesNavigationAway()
{
    QVERIFY(!page_->acceptNavigationRequest(QUrl(QStringLiteral("https://example.com/")),
                                            QWebEnginePage::NavigationTypeTyped, true));
    QVERIFY(!page_->acceptNavigationRequest(QUrl(QStringLiteral("trimark://app/other.html")),
                                            QWebEnginePage::NavigationTypeTyped, true));
}

// mvp-reader-2-preview AC-6: external links are reported for the system browser.
void TestPreviewPage::reportsExternalLinks()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);

    const QUrl url(QStringLiteral("https://example.com/docs"));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeLinkClicked, true));

    QCOMPARE(external.count(), 1);
    QCOMPARE(external.at(0).at(0).toUrl(), url);
    QCOMPARE(local.count(), 0);
}

// mvp-reader-2-preview AC-6: local Markdown links inside the root open in TriMark.
void TestPreviewPage::reportsLocalMarkdownLinks()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);

    const QUrl url(trimark::core::PreviewUrl::link(markdown_));
    QVERIFY(!page_->acceptNavigationRequest(url, QWebEnginePage::NavigationTypeLinkClicked, true));

    QCOMPARE(local.count(), 1);
    QCOMPARE(QFileInfo(local.at(0).at(0).toString()).canonicalFilePath(),
             QFileInfo(markdown_).canonicalFilePath());
    QCOMPARE(external.count(), 0);
}

// document-outline AC-5: an in-page link reports the percent-decoded fragment
// and never navigates the page.
void TestPreviewPage::reportsInPageLinksWithoutNavigating()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);
    QSignalSpy inPage(page_.get(), &PreviewPage::inPageLinkRequested);

    QVERIFY(!page_->acceptNavigationRequest(QUrl(QStringLiteral("#Setup%20Here")),
                                            QWebEnginePage::NavigationTypeLinkClicked, true));

    QCOMPARE(inPage.count(), 1);
    QCOMPARE(inPage.at(0).at(0).toString(), QStringLiteral("Setup Here"));
    QCOMPARE(external.count(), 0);
    QCOMPARE(local.count(), 0);
    QVERIFY(page_->url().isEmpty());
}

// mvp-reader-2-preview AC-6: anchors and empty hrefs stay inside the page and are ignored.
void TestPreviewPage::ignoresInPageAnchorsAndEmptyUrls()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);

    QVERIFY(!page_->acceptNavigationRequest(QUrl(QStringLiteral("#section")),
                                            QWebEnginePage::NavigationTypeLinkClicked, true));
    QVERIFY(!page_->acceptNavigationRequest(QUrl(), QWebEnginePage::NavigationTypeLinkClicked,
                                            true));

    QCOMPARE(external.count(), 0);
    QCOMPARE(local.count(), 0);
}

// mvp-reader-2-preview AC-6: new-window requests are routed like normal links.
void TestPreviewPage::handlesNewWindowsWithoutOpeningThem()
{
    QSignalSpy external(page_.get(), &PreviewPage::externalLinkRequested);
    QSignalSpy local(page_.get(), &PreviewPage::openFileRequested);

    page_->handleNewWindowRequest(QUrl(QStringLiteral("https://example.com/")));
    page_->handleNewWindowRequest(QUrl(trimark::core::PreviewUrl::link(markdown_)));

    QCOMPARE(external.count(), 1);
    QCOMPARE(local.count(), 1);
}

// mvp-reader-2-preview AC-6: createWindow never creates a new page.
void TestPreviewPage::neverCreatesWindows()
{
    QCOMPARE(page_->createWindow(QWebEnginePage::WebBrowserWindow), nullptr);
    QCOMPARE(page_->createWindow(QWebEnginePage::WebBrowserTab), nullptr);
}

int main(int argc, char* argv[])
{
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);

    QApplication app(argc, argv);
    TestPreviewPage test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_previewpage.moc"
