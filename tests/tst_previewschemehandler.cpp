/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_previewschemehandler.cpp
 * @brief Tests for the trimark URL scheme resolution and policy checks.
 */
#include "widgets/PreviewSchemeHandler.hpp"

#include "TestFiles.hpp"
#include "core/PreviewUrl.hpp"

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>

using trimark::core::PreviewUrl;
using trimark::widgets::PreviewSchemeHandler;

class TestPreviewSchemeHandler : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void servesFixedAppResources();
    void servesRegisteredAssetPaths();
    void refusesUnlistedAppResources();
    void refusesTraversalAndBackslashes();
    void refusesAppCredentialsAndPorts();
    void servesAllowedDocumentImage();
    void refusesImageOutsideDocumentDirectory();
    void refusesRelativeAndFilePaths();
    void usesCurrentDocumentDirectory();
    void refusesDocumentLinksAndOtherPaths();
    void refusesUnknownHostsAndSchemes();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    QString docs_;
    QString other_;
    QString image_;
    QString markdown_;
};

void TestPreviewSchemeHandler::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    docs_ = dir_->path() + QStringLiteral("/docs");
    other_ = dir_->path() + QStringLiteral("/other");
    QVERIFY(QDir().mkpath(docs_));
    QVERIFY(QDir().mkpath(other_));

    image_ = docs_ + QStringLiteral("/image.png");
    markdown_ = docs_ + QStringLiteral("/page.md");
    QVERIFY(trimark::test::writePng(image_));
    QVERIFY(trimark::test::writePng(other_ + QStringLiteral("/outside.png")));
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("# page\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/text.txt"),
                                     QByteArray("text\n")));
}

void TestPreviewSchemeHandler::cleanup()
{
    dir_.reset();
}

// mvp-reader-2-preview AC-4: the shell, preview.js and qwebchannel.js are served.
void TestPreviewSchemeHandler::servesFixedAppResources()
{
    const auto shell = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/preview/shell.html")), QString(), {});
    QVERIFY(shell.status == PreviewSchemeHandler::Resolution::Status::Serve);
    QVERIFY(shell.isResource);
    QCOMPARE(shell.target, QStringLiteral("/preview/shell.html"));
    QCOMPARE(shell.mimeType, QByteArrayLiteral("text/html"));

    const auto script = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/preview/preview.js")), QString(), {});
    QVERIFY(script.status == PreviewSchemeHandler::Resolution::Status::Serve);
    QCOMPARE(script.mimeType, QByteArrayLiteral("application/javascript"));

    const auto channel = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/qtwebchannel/qwebchannel.js")), QString(), {});
    QVERIFY(channel.status == PreviewSchemeHandler::Resolution::Status::Serve);
}

// mvp-reader-2-preview AC-4: CSS URLs of registered preview assets are served.
void TestPreviewSchemeHandler::servesRegisteredAssetPaths()
{
    const auto denied = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/css/custom.css")), QString(), {});
    QVERIFY(denied.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto served = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/css/custom.css")), QString(),
        {QStringLiteral("/css/custom.css")});
    QVERIFY(served.status == PreviewSchemeHandler::Resolution::Status::Serve);
    QCOMPARE(served.mimeType, QByteArrayLiteral("text/css"));
}

// mvp-reader-2-preview AC-4: any other trimark://app path is refused.
void TestPreviewSchemeHandler::refusesUnlistedAppResources()
{
    const auto unknown = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/secret.txt")), QString(), {});
    QVERIFY(unknown.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-4: paths with .. or backslashes are refused.
void TestPreviewSchemeHandler::refusesTraversalAndBackslashes()
{
    const auto traversal = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/../preview/shell.html")), QString(), {});
    QVERIFY(traversal.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto backslash = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app/preview\\shell.html")), QString(), {});
    QVERIFY(backslash.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-4: trimark://app URLs with credentials or a port are refused.
void TestPreviewSchemeHandler::refusesAppCredentialsAndPorts()
{
    const auto port = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://app:8080/preview/shell.html")), QString(), {});
    QVERIFY(port.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto credentials = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://user:password@app/preview/shell.html")), QString(), {});
    QVERIFY(credentials.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-5: an image inside the current document directory is served.
void TestPreviewSchemeHandler::servesAllowedDocumentImage()
{
    const auto result =
        PreviewSchemeHandler::resolve(QUrl(PreviewUrl::image(image_)), docs_, {});
    QVERIFY(result.status == PreviewSchemeHandler::Resolution::Status::Serve);
    QVERIFY(!result.isResource);
    // The served target is the canonical path, not the raw query value.
    const QString canonical = QFileInfo(image_).canonicalFilePath();
    QVERIFY(!canonical.isEmpty());
    QCOMPARE(result.target, canonical);
    QCOMPARE(QFileInfo(result.target).canonicalFilePath(), canonical);
    QCOMPARE(result.mimeType, QByteArrayLiteral("image/png"));
}

// mvp-reader-2-preview AC-5: relative paths and file: URLs are refused as images.
void TestPreviewSchemeHandler::refusesRelativeAndFilePaths()
{
    const auto relative = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://doc/img?path=image.png")), docs_, {});
    QVERIFY(relative.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto fileUrl = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://doc/img?path=")
             + PreviewUrl::encodePath(QStringLiteral("file://") + image_)),
        docs_, {});
    QVERIFY(fileUrl.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto fileUrlWithHost = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://doc/img?path=")
             + PreviewUrl::encodePath(QStringLiteral("file://server/share/image.png"))),
        docs_, {});
    QVERIFY(fileUrlWithHost.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-5: an image outside the document directory is refused.
void TestPreviewSchemeHandler::refusesImageOutsideDocumentDirectory()
{
    const auto outside = PreviewSchemeHandler::resolve(
        QUrl(PreviewUrl::image(other_ + QStringLiteral("/outside.png"))), docs_, {});
    QVERIFY(outside.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto text = PreviewSchemeHandler::resolve(
        QUrl(PreviewUrl::image(docs_ + QStringLiteral("/text.txt"))), docs_, {});
    QVERIFY(text.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-5: the check always uses the current document directory.
void TestPreviewSchemeHandler::usesCurrentDocumentDirectory()
{
    const QUrl imageUrl(PreviewUrl::image(image_));

    const auto current = PreviewSchemeHandler::resolve(imageUrl, docs_, {});
    QVERIFY(current.status == PreviewSchemeHandler::Resolution::Status::Serve);

    const auto switched = PreviewSchemeHandler::resolve(imageUrl, other_, {});
    QVERIFY(switched.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-5: doc links and every other doc path are refused.
void TestPreviewSchemeHandler::refusesDocumentLinksAndOtherPaths()
{
    const auto link =
        PreviewSchemeHandler::resolve(QUrl(PreviewUrl::link(markdown_)), docs_, {});
    QVERIFY(link.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto other = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://doc/other?path=") + PreviewUrl::encodePath(image_)),
        docs_, {});
    QVERIFY(other.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto noPath =
        PreviewSchemeHandler::resolve(QUrl(QStringLiteral("trimark://doc/img")), docs_, {});
    QVERIFY(noPath.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

// mvp-reader-2-preview AC-4: unknown hosts and non-trimark schemes are refused.
void TestPreviewSchemeHandler::refusesUnknownHostsAndSchemes()
{
    const auto unknownHost = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("trimark://evil/preview/shell.html")), docs_, {});
    QVERIFY(unknownHost.status == PreviewSchemeHandler::Resolution::Status::Deny);

    const auto https = PreviewSchemeHandler::resolve(
        QUrl(QStringLiteral("https://example.com/preview/shell.html")), docs_, {});
    QVERIFY(https.status == PreviewSchemeHandler::Resolution::Status::Deny);
}

QTEST_MAIN(TestPreviewSchemeHandler)
#include "tst_previewschemehandler.moc"
