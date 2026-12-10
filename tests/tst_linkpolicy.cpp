/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_linkpolicy.cpp
 * @brief Tests for preview link classification.
 */
#include "core/LinkPolicy.hpp"

#include "core/PreviewUrl.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>

using trimark::core::LinkPolicy;
using trimark::core::PreviewUrl;

class TestLinkPolicy : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void classifiesExternalUrls();
    void classifiesInPageFragment();
    void classifiesLocalMarkdownAbsolutePath();
    void classifiesAllMarkdownExtensions();
    void classifiesCaseInsensitiveExtension();
    void classifiesTrimarkLinkUrl();
    void classifiesFileUrl();
    void classifiesRelativePathAgainstRoot();
    void classifiesLocalPathDirectly();
    void classifiesLocalPathWithHashAndPercent();
    void rejectsPathOutsideRoot();
    void rejectsParentEscape();
    void rejectsSymlinkEscape();
    void rejectsSiblingRootWithCommonPrefix();
    void rejectsNonMarkdown();
    void rejectsUncAndFileHost();
    void rejectsUncInsideTrimarkUrl();
    void rejectsDriveRelativeDeviceAndMixedSlashPaths();
    void rejectsLexicallyInvalidRoot();
    void rejectsJavascriptAndData();
    void rejectsMissingFile();
    void rejectsImageUrl();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    QString root_;
    QString rootSecret_;
    QString docs_;
};

void TestLinkPolicy::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    root_ = dir_->path() + QStringLiteral("/root");
    rootSecret_ = dir_->path() + QStringLiteral("/root-secret");
    docs_ = root_ + QStringLiteral("/docs");
    QVERIFY(QDir().mkpath(docs_ + QStringLiteral("/sub")));
    QVERIFY(QDir().mkpath(rootSecret_));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/a.md"), QByteArray("# a\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/b.markdown"),
                                     QByteArray("# b\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/c.mdown"), QByteArray("# c\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/UPPER.MD"),
                                     QByteArray("# upper\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/sub/d.md"),
                                     QByteArray("# d\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/C# notes.md"),
                                     QByteArray("# hash\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/100%20done.md"),
                                     QByteArray("# percent\n")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/note.txt"),
                                     QByteArray("text\n")));
    QVERIFY(trimark::test::writeFile(dir_->path() + QStringLiteral("/outside.md"),
                                     QByteArray("# outside\n")));
    QVERIFY(trimark::test::writeFile(rootSecret_ + QStringLiteral("/x.md"),
                                     QByteArray("# sibling\n")));

#ifndef Q_OS_WIN
    QVERIFY(QFile::link(dir_->path() + QStringLiteral("/outside.md"),
                        docs_ + QStringLiteral("/escape.md")));
#endif
}

void TestLinkPolicy::cleanup()
{
    dir_.reset();
}

// mvp-reader-1-core AC-6: http, https and mailto links are classified as External.
void TestLinkPolicy::classifiesExternalUrls()
{
    QCOMPARE(LinkPolicy::classify(QStringLiteral("https://example.com"), root_).kind,
             LinkPolicy::Kind::External);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("http://example.com"), root_).kind,
             LinkPolicy::Kind::External);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("mailto:user@example.com"), root_).kind,
             LinkPolicy::Kind::External);
}

// mvp-reader-1-core AC-6: a #fragment is an in-page navigation.
void TestLinkPolicy::classifiesInPageFragment()
{
    QCOMPARE(LinkPolicy::classify(QStringLiteral("#section"), root_).kind,
             LinkPolicy::Kind::InPage);
}

// mvp-reader-1-core AC-6: a Markdown file inside the root is a LocalMarkdown link.
void TestLinkPolicy::classifiesLocalMarkdownAbsolutePath()
{
    const LinkPolicy::Result result = LinkPolicy::classify(docs_ + QStringLiteral("/a.md"), root_);
    QCOMPARE(result.kind, LinkPolicy::Kind::LocalMarkdown);
    QCOMPARE(result.path, QFileInfo(docs_ + QStringLiteral("/a.md")).canonicalFilePath());
}

// mvp-reader-1-core AC-6: .markdown and .mdown count as Markdown files.
void TestLinkPolicy::classifiesAllMarkdownExtensions()
{
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/b.markdown"), root_).kind,
             LinkPolicy::Kind::LocalMarkdown);
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/c.mdown"), root_).kind,
             LinkPolicy::Kind::LocalMarkdown);
}

// mvp-reader-1-core AC-6: the Markdown extension check is case-insensitive.
void TestLinkPolicy::classifiesCaseInsensitiveExtension()
{
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/UPPER.MD"), root_).kind,
             LinkPolicy::Kind::LocalMarkdown);
}

// mvp-reader-1-core AC-6: a trimark://doc/link URL is classified as LocalMarkdown.
void TestLinkPolicy::classifiesTrimarkLinkUrl()
{
    const LinkPolicy::Result result =
        LinkPolicy::classify(PreviewUrl::link(docs_ + QStringLiteral("/a.md")), root_);
    QCOMPARE(result.kind, LinkPolicy::Kind::LocalMarkdown);
}

// mvp-reader-1-core AC-6: a file: URL without host is a LocalMarkdown link.
void TestLinkPolicy::classifiesFileUrl()
{
    const QString fileUrl = QUrl::fromLocalFile(docs_ + QStringLiteral("/a.md")).toString();
    QCOMPARE(LinkPolicy::classify(fileUrl, root_).kind, LinkPolicy::Kind::LocalMarkdown);
}

// mvp-reader-1-core AC-6: a relative path is resolved against the opened root.
void TestLinkPolicy::classifiesRelativePathAgainstRoot()
{
    QCOMPARE(LinkPolicy::classify(QStringLiteral("a.md"), docs_).kind,
             LinkPolicy::Kind::LocalMarkdown);
}

// mvp-reader-1-core AC-6: classifyLocalPath classifies a decoded file-system path directly.
void TestLinkPolicy::classifiesLocalPathDirectly()
{
    const LinkPolicy::Result result = LinkPolicy::classifyLocalPath(docs_ + QStringLiteral("/a.md"),
                                                                    root_);
    QCOMPARE(result.kind, LinkPolicy::Kind::LocalMarkdown);
    QCOMPARE(result.path, QFileInfo(docs_ + QStringLiteral("/a.md")).canonicalFilePath());

    QCOMPARE(LinkPolicy::classifyLocalPath(QStringLiteral("a.md"), docs_).kind,
             LinkPolicy::Kind::LocalMarkdown);
}

// mvp-reader-1-core AC-6: '#' and literal '%20' in a file-system path are not truncated or re-decoded.
void TestLinkPolicy::classifiesLocalPathWithHashAndPercent()
{
    const QString hashPath = docs_ + QStringLiteral("/C# notes.md");
    const LinkPolicy::Result hashResult = LinkPolicy::classifyLocalPath(hashPath, root_);
    QCOMPARE(hashResult.kind, LinkPolicy::Kind::LocalMarkdown);
    QCOMPARE(hashResult.path, QFileInfo(hashPath).canonicalFilePath());

    const QString percentPath = docs_ + QStringLiteral("/100%20done.md");
    const LinkPolicy::Result percentResult = LinkPolicy::classifyLocalPath(percentPath, root_);
    QCOMPARE(percentResult.kind, LinkPolicy::Kind::LocalMarkdown);
    QCOMPARE(percentResult.path, QFileInfo(percentPath).canonicalFilePath());
}

// mvp-reader-1-core AC-6: a Markdown file outside the opened root is blocked.
void TestLinkPolicy::rejectsPathOutsideRoot()
{
    QCOMPARE(LinkPolicy::classify(dir_->path() + QStringLiteral("/outside.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: a parent escape is blocked even though the file exists.
void TestLinkPolicy::rejectsParentEscape()
{
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/../outside.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: a symlink that resolves outside the root is blocked.
void TestLinkPolicy::rejectsSymlinkEscape()
{
#ifdef Q_OS_WIN
    QSKIP("Symlinks are not created on Windows in this test.");
#else
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/escape.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classifyLocalPath(docs_ + QStringLiteral("/escape.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
#endif
}

// mvp-reader-1-core AC-6: /root and /root-secret are compared component-wise, not by prefix.
void TestLinkPolicy::rejectsSiblingRootWithCommonPrefix()
{
    QCOMPARE(LinkPolicy::classifyLocalPath(rootSecret_ + QStringLiteral("/x.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: non-Markdown files inside the root are blocked.
void TestLinkPolicy::rejectsNonMarkdown()
{
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/note.txt"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: UNC paths and file: URLs with a host are blocked.
void TestLinkPolicy::rejectsUncAndFileHost()
{
    QCOMPARE(LinkPolicy::classify(QStringLiteral("//host/share/a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("\\\\host\\share\\a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("file://host/share/a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: a UNC path hidden in a trimark link query is blocked before file access.
void TestLinkPolicy::rejectsUncInsideTrimarkUrl()
{
    const QString uncUrl =
        QStringLiteral("trimark://doc/link?path=%2F%2Fhost%2Fshare%2Fa.md");
    QCOMPARE(LinkPolicy::classify(uncUrl, root_).kind, LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("trimark://doc/link?path=%5C%5Chost%5Cshare%5Ca.md"),
                                  root_)
                 .kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("trimark://doc/link?path=%2F%5Cevil%5Cshare%5Ca.md"),
                                  root_)
                 .kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: drive-relative, device and mixed-slash paths are blocked lexically.
void TestLinkPolicy::rejectsDriveRelativeDeviceAndMixedSlashPaths()
{
    QCOMPARE(LinkPolicy::classifyLocalPath(QStringLiteral("C:a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classifyLocalPath(QStringLiteral("\\\\?\\C:\\root\\docs\\a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classifyLocalPath(QStringLiteral("\\\\.\\pipe\\a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classifyLocalPath(QStringLiteral("/\\host/share/a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classifyLocalPath(QStringLiteral("\\/host/share/a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("/\\host/share/a.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: a lexically invalid root path blocks local links before file access.
void TestLinkPolicy::rejectsLexicallyInvalidRoot()
{
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/a.md"),
                                  QStringLiteral("\\\\host\\share"))
                 .kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: javascript: and data: URLs are blocked.
void TestLinkPolicy::rejectsJavascriptAndData()
{
    QCOMPARE(LinkPolicy::classify(QStringLiteral("javascript:alert(1)"), root_).kind,
             LinkPolicy::Kind::Blocked);
    QCOMPARE(LinkPolicy::classify(QStringLiteral("data:text/html,hello"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: a missing Markdown file cannot be a LocalMarkdown link.
void TestLinkPolicy::rejectsMissingFile()
{
    QCOMPARE(LinkPolicy::classify(docs_ + QStringLiteral("/missing.md"), root_).kind,
             LinkPolicy::Kind::Blocked);
}

// mvp-reader-1-core AC-6: image resource URLs are never navigation targets.
void TestLinkPolicy::rejectsImageUrl()
{
    const QString imageUrl = PreviewUrl::image(docs_ + QStringLiteral("/a.md"));
    QCOMPARE(LinkPolicy::classify(imageUrl, root_).kind, LinkPolicy::Kind::Blocked);
}

QTEST_MAIN(TestLinkPolicy)
#include "tst_linkpolicy.moc"
