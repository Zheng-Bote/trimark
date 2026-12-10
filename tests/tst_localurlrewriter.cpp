/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_localurlrewriter.cpp
 * @brief Tests for the mandatory image and link URL rewrite table.
 */
#include "core/LocalUrlRewriter.hpp"

#include "TestFiles.hpp"

#include "core/PreviewUrl.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>

using trimark::core::LocalUrlRewriter;
using trimark::core::PreviewUrl;

class TestLocalUrlRewriter : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void removesFragmentImage();
    void keepsFragmentLink();
    void rewritesAllowedRelativeImage();
    void rewritesAllowedAbsoluteImage();
    void rewritesFileUrlImage();
    void removesParentEscapeImage();
    void removesUncImage();
    void removesDoubleSlashFileUrlImage();
    void removesFileUrlWithHostImage();
    void removesRemoteImage();
    void refusesLocalUrlsWithoutDocumentDir();
    void keepsImageThroughSymlinkedParent();
    void keepsExternalLink();
    void rewritesLocalMarkdownLink();
    void keepsFragmentOnRewrittenLink();
    void percentEncodesFragmentOnRewrittenLink();
    void rewritesLinkWithHashInPath();
    void rewritesLinkWithPercentLiteralInPath();
    void removesLocalNonMarkdownLink();
    void removesEscapingLink();
    void removesJavascriptLink();
    void removesUncLink();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    QString root_;
    QString docs_;
    LocalUrlRewriter::Context context_;
};

void TestLocalUrlRewriter::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    const QString base = dir_->path();
    root_ = base + QStringLiteral("/root");
    docs_ = root_ + QStringLiteral("/docs");
    QVERIFY(QDir().mkpath(docs_ + QStringLiteral("/images")));
    QVERIFY(QDir().mkpath(docs_ + QStringLiteral("/a/b")));
    QVERIFY(trimark::test::writePng(docs_ + QStringLiteral("/images/logo.png")));
    QVERIFY(trimark::test::writePng(docs_ + QStringLiteral("/a/pic.png")));
    QVERIFY(trimark::test::writePng(root_ + QStringLiteral("/top.png")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/other.md"),
                                     QByteArray("# other\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/c#.md"),
                                     QByteArray("# hash\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/100%20done.md"),
                                     QByteArray("# percent\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/note.txt"),
                                     QByteArray("text\n")));
    QVERIFY(trimark::test::writeFile(base + QStringLiteral("/outside.md"),
                                     QByteArray("# outside\n")));
#ifndef Q_OS_WIN
    QVERIFY(QFile::link(docs_ + QStringLiteral("/a/b"), docs_ + QStringLiteral("/link")));
#endif
    context_ = LocalUrlRewriter::Context{docs_, root_};
}

void TestLocalUrlRewriter::cleanup()
{
    dir_.reset();
}

// mvp-reader-1-core AC-5: an image target that is only a fragment is removed.
void TestLocalUrlRewriter::removesFragmentImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("#top"), context_).isEmpty());
}

// mvp-reader-1-core AC-6: a fragment-only link stays unchanged for in-page navigation.
void TestLocalUrlRewriter::keepsFragmentLink()
{
    QCOMPARE(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("#top"), context_),
             QStringLiteral("#top"));
}

// mvp-reader-1-core AC-5: a relative image inside the document directory becomes trimark://doc/img.
void TestLocalUrlRewriter::rewritesAllowedRelativeImage()
{
    const QString rewritten =
        LocalUrlRewriter::rewriteImageUrl(QStringLiteral("images/logo.png"), context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/img?path=")));
    QCOMPARE(PreviewUrl::parse(rewritten).path,
             QFileInfo(docs_ + QStringLiteral("/images/logo.png")).canonicalFilePath());
}

// mvp-reader-1-core AC-5: an absolute image path inside the document directory is allowed.
void TestLocalUrlRewriter::rewritesAllowedAbsoluteImage()
{
    const QString imagePath = docs_ + QStringLiteral("/images/logo.png");
    const QString rewritten = LocalUrlRewriter::rewriteImageUrl(imagePath, context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/img?path=")));
    QCOMPARE(PreviewUrl::parse(rewritten).path, QFileInfo(imagePath).canonicalFilePath());
}

// mvp-reader-1-core AC-5: a file: URL without host is resolved and allowed.
void TestLocalUrlRewriter::rewritesFileUrlImage()
{
    const QString imagePath = docs_ + QStringLiteral("/images/logo.png");
    const QString fileUrl = QUrl::fromLocalFile(imagePath).toString();
    const QString rewritten = LocalUrlRewriter::rewriteImageUrl(fileUrl, context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/img?path=")));
}

// mvp-reader-1-core AC-5: an image above the document directory is removed.
void TestLocalUrlRewriter::removesParentEscapeImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("../top.png"), context_).isEmpty());
}

// mvp-reader-1-core AC-5: UNC images are refused lexically without any file-system access.
void TestLocalUrlRewriter::removesUncImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("//host/share/x.png"), context_)
                .isEmpty());
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("\\\\host\\share\\x.png"), context_)
                .isEmpty());
}

// mvp-reader-1-core AC-5: file: URLs with a host are refused.
void TestLocalUrlRewriter::removesFileUrlWithHostImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("file://host/share/x.png"), context_)
                .isEmpty());
}

// mvp-reader-1-core AC-5: a file: URL that decodes to a double-slash path is refused before cleaning.
void TestLocalUrlRewriter::removesDoubleSlashFileUrlImage()
{
    // Platform-independent double-slash and mixed-slash inputs.
    const QStringList rejected{
        QStringLiteral("file:////host/share/x.png"),
        QStringLiteral("%2F%2Fhost/share/x.png"),
        QStringLiteral("/\\host/share/x.png"),
        QStringLiteral("\\/host/share/x.png"),
    };
    for (const QString& url : rejected) {
        QVERIFY2(LocalUrlRewriter::rewriteImageUrl(url, context_).isEmpty(), qPrintable(url));
    }

#ifndef Q_OS_WIN
    // On POSIX docs_ starts with '/', so these decode to a double-slash path.
    const QString doubleSlashUrl =
        QStringLiteral("file:///") + docs_ + QStringLiteral("/images/logo.png");
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(doubleSlashUrl, context_).isEmpty());

    const QString encodedDoubleSlash =
        QStringLiteral("%2F") + docs_ + QStringLiteral("/images/logo.png");
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(encodedDoubleSlash, context_).isEmpty());
#endif
}

// mvp-reader-1-core AC-5: without a document directory no relative URL resolves against the CWD.
void TestLocalUrlRewriter::refusesLocalUrlsWithoutDocumentDir()
{
    const LocalUrlRewriter::Context withoutDocument{QString(), root_};
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("images/logo.png"), withoutDocument)
                .isEmpty());
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(docs_ + QStringLiteral("/images/logo.png"),
                                              withoutDocument)
                .isEmpty());
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md"), withoutDocument).isEmpty());
}

// mvp-reader-1-core AC-5: canonicalisation resolves symlinks before '..', so this image stays inside.
void TestLocalUrlRewriter::keepsImageThroughSymlinkedParent()
{
#ifdef Q_OS_WIN
    QSKIP("Symlinks are not created on Windows in this test.");
#else
    const QString rewritten =
        LocalUrlRewriter::rewriteImageUrl(QStringLiteral("link/../pic.png"), context_);
    QVERIFY(!rewritten.isEmpty());
    QCOMPARE(PreviewUrl::parse(rewritten).path,
             QFileInfo(docs_ + QStringLiteral("/a/pic.png")).canonicalFilePath());
#endif
}

// mvp-reader-1-core AC-5: remote images are always removed.
void TestLocalUrlRewriter::removesRemoteImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("https://example.com/x.png"),
                                              context_)
                .isEmpty());
}

// mvp-reader-1-core AC-6: external links stay unchanged and open in the system browser.
void TestLocalUrlRewriter::keepsExternalLink()
{
    QCOMPARE(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("https://example.com"), context_),
             QStringLiteral("https://example.com"));
    QCOMPARE(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("mailto:user@example.com"), context_),
             QStringLiteral("mailto:user@example.com"));
}

// mvp-reader-1-core AC-6: a Markdown file inside the opened root becomes trimark://doc/link.
void TestLocalUrlRewriter::rewritesLocalMarkdownLink()
{
    const QString rewritten = LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md"), context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/link?path=")));
}

// mvp-reader-1-core AC-6: the fragment of a rewritten local link is preserved.
void TestLocalUrlRewriter::keepsFragmentOnRewrittenLink()
{
    const QString rewritten =
        LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md#section"), context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/link?path=")));
    QVERIFY(rewritten.endsWith(QStringLiteral("#section")));
}

// mvp-reader-1-core AC-6: the fragment stays percent-encoded in the URL and decodes once on parse.
void TestLocalUrlRewriter::percentEncodesFragmentOnRewrittenLink()
{
    const QString spaced =
        LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md#a%20b"), context_);
    QVERIFY(spaced.endsWith(QStringLiteral("#a%20b")));
    QCOMPARE(PreviewUrl::parse(spaced).fragment, QStringLiteral("a b"));

    const QString percent =
        LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md#100%25"), context_);
    QVERIFY(percent.endsWith(QStringLiteral("#100%25")));
    QCOMPARE(PreviewUrl::parse(percent).fragment, QStringLiteral("100%"));
}

// mvp-reader-1-core AC-6: a literal '#' in the file name is not treated as a URL fragment.
void TestLocalUrlRewriter::rewritesLinkWithHashInPath()
{
    const QString rewritten = LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("c%23.md"), context_);
    QVERIFY(!rewritten.isEmpty());
    QCOMPARE(PreviewUrl::parse(rewritten).path,
             QFileInfo(docs_ + QStringLiteral("/c#.md")).canonicalFilePath());
}

// mvp-reader-1-core AC-6: a literal '%20' in the file name is not percent-decoded a second time.
void TestLocalUrlRewriter::rewritesLinkWithPercentLiteralInPath()
{
    const QString rewritten =
        LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("100%2520done.md"), context_);
    QVERIFY(!rewritten.isEmpty());
    QCOMPARE(PreviewUrl::parse(rewritten).path,
             QFileInfo(docs_ + QStringLiteral("/100%20done.md")).canonicalFilePath());
}

// mvp-reader-1-core AC-6: local non-Markdown links are emptied.
void TestLocalUrlRewriter::removesLocalNonMarkdownLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("note.txt"), context_).isEmpty());
}

// mvp-reader-1-core AC-6: a link that leaves the opened root is emptied.
void TestLocalUrlRewriter::removesEscapingLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("../../outside.md"), context_)
                .isEmpty());
}

// mvp-reader-1-core AC-6: javascript: links are emptied.
void TestLocalUrlRewriter::removesJavascriptLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("javascript:alert(1)"), context_)
                .isEmpty());
}

// mvp-reader-1-core AC-6: UNC links are emptied.
void TestLocalUrlRewriter::removesUncLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("//host/share/a.md"), context_)
                .isEmpty());
}

QTEST_MAIN(TestLocalUrlRewriter)
#include "tst_localurlrewriter.moc"
