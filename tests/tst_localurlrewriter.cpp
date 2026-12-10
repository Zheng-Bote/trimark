/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_localurlrewriter.cpp
 * @brief Tests for the mandatory image and link URL rewrite table.
 */
#include "core/LocalUrlRewriter.hpp"

#include "TestFiles.hpp"

#include "core/PreviewUrl.hpp"

#include <QDir>
#include <QString>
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
    void removesFileUrlWithHostImage();
    void removesRemoteImage();
    void keepsExternalLink();
    void rewritesLocalMarkdownLink();
    void keepsFragmentOnRewrittenLink();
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
    QVERIFY(trimark::test::writePng(docs_ + QStringLiteral("/images/logo.png")));
    QVERIFY(trimark::test::writePng(root_ + QStringLiteral("/top.png")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/other.md"),
                                     QByteArray("# other\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/note.txt"),
                                     QByteArray("text\n")));
    QVERIFY(trimark::test::writeFile(base + QStringLiteral("/outside.md"),
                                     QByteArray("# outside\n")));
    context_ = LocalUrlRewriter::Context{docs_, root_};
}

void TestLocalUrlRewriter::cleanup()
{
    dir_.reset();
}

// mvp-reader AC-7: an image target that is only a fragment is removed.
void TestLocalUrlRewriter::removesFragmentImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("#top"), context_).isEmpty());
}

// mvp-reader AC-15: a fragment-only link stays unchanged for in-page navigation.
void TestLocalUrlRewriter::keepsFragmentLink()
{
    QCOMPARE(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("#top"), context_),
             QStringLiteral("#top"));
}

// mvp-reader AC-7: a relative image inside the document directory becomes trimark://doc/img.
void TestLocalUrlRewriter::rewritesAllowedRelativeImage()
{
    const QString rewritten =
        LocalUrlRewriter::rewriteImageUrl(QStringLiteral("images/logo.png"), context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/img?path=")));
    QCOMPARE(PreviewUrl::parse(rewritten).path, docs_ + QStringLiteral("/images/logo.png"));
}

// mvp-reader AC-7: an absolute image path inside the document directory is allowed.
void TestLocalUrlRewriter::rewritesAllowedAbsoluteImage()
{
    const QString imagePath = docs_ + QStringLiteral("/images/logo.png");
    const QString rewritten = LocalUrlRewriter::rewriteImageUrl(imagePath, context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/img?path=")));
    QCOMPARE(PreviewUrl::parse(rewritten).path, imagePath);
}

// mvp-reader AC-7: a file: URL without host is resolved and allowed.
void TestLocalUrlRewriter::rewritesFileUrlImage()
{
    const QString imagePath = docs_ + QStringLiteral("/images/logo.png");
    const QString fileUrl = QUrl::fromLocalFile(imagePath).toString();
    const QString rewritten = LocalUrlRewriter::rewriteImageUrl(fileUrl, context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/img?path=")));
}

// mvp-reader AC-7: an image above the document directory is removed.
void TestLocalUrlRewriter::removesParentEscapeImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("../top.png"), context_).isEmpty());
}

// mvp-reader AC-7: UNC images are refused lexically without any file-system access.
void TestLocalUrlRewriter::removesUncImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("//host/share/x.png"), context_)
                .isEmpty());
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("\\\\host\\share\\x.png"), context_)
                .isEmpty());
}

// mvp-reader AC-7: file: URLs with a host are refused.
void TestLocalUrlRewriter::removesFileUrlWithHostImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("file://host/share/x.png"), context_)
                .isEmpty());
}

// mvp-reader AC-7: remote images are always removed.
void TestLocalUrlRewriter::removesRemoteImage()
{
    QVERIFY(LocalUrlRewriter::rewriteImageUrl(QStringLiteral("https://example.com/x.png"),
                                              context_)
                .isEmpty());
}

// mvp-reader AC-15: external links stay unchanged and open in the system browser.
void TestLocalUrlRewriter::keepsExternalLink()
{
    QCOMPARE(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("https://example.com"), context_),
             QStringLiteral("https://example.com"));
    QCOMPARE(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("mailto:user@example.com"), context_),
             QStringLiteral("mailto:user@example.com"));
}

// mvp-reader AC-15: a Markdown file inside the opened root becomes trimark://doc/link.
void TestLocalUrlRewriter::rewritesLocalMarkdownLink()
{
    const QString rewritten = LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md"), context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/link?path=")));
}

// mvp-reader AC-15: the fragment of a rewritten local link is preserved.
void TestLocalUrlRewriter::keepsFragmentOnRewrittenLink()
{
    const QString rewritten =
        LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("other.md#section"), context_);
    QVERIFY(rewritten.startsWith(QStringLiteral("trimark://doc/link?path=")));
    QVERIFY(rewritten.endsWith(QStringLiteral("#section")));
}

// mvp-reader AC-15: local non-Markdown links are emptied.
void TestLocalUrlRewriter::removesLocalNonMarkdownLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("note.txt"), context_).isEmpty());
}

// mvp-reader AC-15: a link that leaves the opened root is emptied.
void TestLocalUrlRewriter::removesEscapingLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("../../outside.md"), context_)
                .isEmpty());
}

// mvp-reader AC-15: javascript: links are emptied.
void TestLocalUrlRewriter::removesJavascriptLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("javascript:alert(1)"), context_)
                .isEmpty());
}

// mvp-reader AC-15: UNC links are emptied.
void TestLocalUrlRewriter::removesUncLink()
{
    QVERIFY(LocalUrlRewriter::rewriteLinkUrl(QStringLiteral("//host/share/a.md"), context_)
                .isEmpty());
}

QTEST_MAIN(TestLocalUrlRewriter)
#include "tst_localurlrewriter.moc"
