/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_resourcepolicy.cpp
 * @brief Tests for the preview image resource policy (ADR 0003).
 */
#include "core/ResourcePolicy.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>

#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

using trimark::core::ResourcePolicy;

class TestResourcePolicy : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void allowsImageInSubdirectory();
    void allowsAbsoluteImageAndFileUrl();
    void allowsSvgImage();
    void resolvesRelativePathAgainstDocumentDir();
    void rejectsParentEscape();
    void rejectsRelativeParentEscape();
    void rejectsSymlinkEscape();
    void rejectsSiblingWithCommonPrefix();
    void rejectsUncForwardSlashes();
    void rejectsUncBackslashes();
    void rejectsMixedSlashUncPaths();
    void rejectsDriveRelativeAndDevicePaths();
    void rejectsFileUrlWithHost();
    void rejectsDirectory();
    void rejectsFifo();
    void rejectsNonImageFile();
    void rejectsSpoofedPng();
    void rejectsEmptyAndMissing();
    void rejectsDocumentDirectoryItself();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    QString root_;
    QString docs_;
    QString secret_;
    QString docsSecret_;
};

void TestResourcePolicy::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    root_ = dir_->path();
    docs_ = root_ + QStringLiteral("/docs");
    secret_ = root_ + QStringLiteral("/secret");
    docsSecret_ = root_ + QStringLiteral("/docs-secret");
    QVERIFY(QDir().mkpath(docs_ + QStringLiteral("/images")));
    QVERIFY(QDir().mkpath(secret_));
    QVERIFY(QDir().mkpath(docsSecret_));

    QVERIFY(trimark::test::writePng(docs_ + QStringLiteral("/images/logo.png")));
    QVERIFY(trimark::test::writePng(secret_ + QStringLiteral("/outside.png")));
    QVERIFY(trimark::test::writePng(docsSecret_ + QStringLiteral("/x.png")));
    QVERIFY(trimark::test::writeFile(docs_ + QStringLiteral("/text.txt"),
                                     QByteArray("not an image\n")));
    QVERIFY(trimark::test::writeFile(
        docs_ + QStringLiteral("/images/fake.png"),
        QByteArray("<html><body>not an image</body></html>\n")));
    QVERIFY(trimark::test::writeFile(
        docs_ + QStringLiteral("/image.svg"),
        QByteArray("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1\" height=\"1\"></svg>")));

#ifndef Q_OS_WIN
    QVERIFY(QFile::link(secret_ + QStringLiteral("/outside.png"),
                        docs_ + QStringLiteral("/images/escape.png")));
    const QByteArray fifoPath = (docs_ + QStringLiteral("/pipe")).toLocal8Bit();
    QCOMPARE(::mkfifo(fifoPath.constData(), 0600), 0);
#endif
}

void TestResourcePolicy::cleanup()
{
    dir_.reset();
}

// mvp-reader-1-core AC-5: an image in a sub-directory of the document directory is allowed.
void TestResourcePolicy::allowsImageInSubdirectory()
{
    QVERIFY(ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/images/logo.png")));
}

// mvp-reader-1-core AC-5: absolute paths and file: URLs without host are allowed.
void TestResourcePolicy::allowsAbsoluteImageAndFileUrl()
{
    const QString imagePath = docs_ + QStringLiteral("/images/logo.png");
    QVERIFY(ResourcePolicy::isAllowed(docs_, imagePath));
    QVERIFY(ResourcePolicy::isAllowed(docs_, QUrl::fromLocalFile(imagePath).toString()));
}

// mvp-reader-1-core AC-5: SVG images are in the MIME allowlist.
void TestResourcePolicy::allowsSvgImage()
{
    QVERIFY(ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/image.svg")));
}

// mvp-reader-1-core AC-5: relative paths resolve against the document directory, not the CWD.
void TestResourcePolicy::resolvesRelativePathAgainstDocumentDir()
{
    QVERIFY(ResourcePolicy::isAllowed(docs_, QStringLiteral("images/logo.png")));
}

// mvp-reader-1-core AC-5: a relative escape above the document directory is rejected.
void TestResourcePolicy::rejectsParentEscape()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/../secret/outside.png")));
}

// mvp-reader-1-core AC-5: a relative parent escape is rejected after resolving against the document dir.
void TestResourcePolicy::rejectsRelativeParentEscape()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("../secret/outside.png")));
}

// mvp-reader-1-core AC-5: a symlink that resolves outside the document directory is rejected.
void TestResourcePolicy::rejectsSymlinkEscape()
{
#ifdef Q_OS_WIN
    QSKIP("Symlinks are not created on Windows in this test.");
#else
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/images/escape.png")));
#endif
}

// mvp-reader-1-core AC-5: /docs and /docs-secret are compared component-wise, not by prefix.
void TestResourcePolicy::rejectsSiblingWithCommonPrefix()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docsSecret_ + QStringLiteral("/x.png")));
}

// mvp-reader-1-core AC-5: forward-slash UNC paths are rejected without file-system access.
void TestResourcePolicy::rejectsUncForwardSlashes()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("//host/share/x.png")));
}

// mvp-reader-1-core AC-5: backslash UNC paths are rejected without file-system access.
void TestResourcePolicy::rejectsUncBackslashes()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("\\\\host\\share\\x.png")));
}

// mvp-reader-1-core AC-5: mixed-slash UNC prefixes are rejected in every combination.
void TestResourcePolicy::rejectsMixedSlashUncPaths()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("/\\host/share/x.png")));
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("\\/host/share/x.png")));
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("file:////host/share/x.png")));
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("file:%2F%2Fhost/share/x.png")));
}

// mvp-reader-1-core AC-5: drive-relative and device/extended-length paths are rejected lexically.
void TestResourcePolicy::rejectsDriveRelativeAndDevicePaths()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("C:images/logo.png")));
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("\\\\?\\C:\\docs\\logo.png")));
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("\\\\.\\pipe\\x.png")));
}

// mvp-reader-1-core AC-5: file: URLs with a host are rejected.
void TestResourcePolicy::rejectsFileUrlWithHost()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QStringLiteral("file://host/share/x.png")));
}

// mvp-reader-1-core AC-5: a directory is not a regular file and is rejected.
void TestResourcePolicy::rejectsDirectory()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/images")));
}

// mvp-reader-1-core AC-5: a FIFO is rejected before any content probe that could block.
void TestResourcePolicy::rejectsFifo()
{
#ifdef Q_OS_WIN
    QSKIP("FIFOs are not available on Windows.");
#else
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/pipe")));
#endif
}

// mvp-reader-1-core AC-5: a non-image file inside the document directory is rejected.
void TestResourcePolicy::rejectsNonImageFile()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/text.txt")));
}

// mvp-reader-1-core AC-5: a .png whose content is text is refused by the content MIME check.
void TestResourcePolicy::rejectsSpoofedPng()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/images/fake.png")));
}

// mvp-reader-1-core AC-5: empty and missing paths are rejected.
void TestResourcePolicy::rejectsEmptyAndMissing()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, QString()));
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_ + QStringLiteral("/missing.png")));
}

// mvp-reader-1-core AC-5: the document directory itself is not a file and is rejected.
void TestResourcePolicy::rejectsDocumentDirectoryItself()
{
    QVERIFY(!ResourcePolicy::isAllowed(docs_, docs_));
}

QTEST_MAIN(TestResourcePolicy)
#include "tst_resourcepolicy.moc"
