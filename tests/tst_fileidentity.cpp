/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_fileidentity.cpp
 * @brief Tests for comparing paths and directory entries (feature windows-path-case).
 */
#include "core/FileIdentity.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <filesystem>
#include <system_error>

using trimark::core::sameEntry;
using trimark::core::samePath;

namespace {

/** @brief Creates a symlink at @p link pointing to @p target; returns false on error. */
[[nodiscard]] bool createSymlink(const QString& target, const QString& link)
{
    std::error_code error;
    std::filesystem::create_symlink(QFileInfo(target).filesystemFilePath(),
                                    QFileInfo(link).filesystemFilePath(), error);
    return !error;
}

} // namespace

class TestFileIdentity : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void samePathAcceptsIdenticalRelativeAndSymlinkedPaths();
    void samePathRejectsEmptyMissingAndDifferentFiles();
    void samePathKeepsHardLinksWithDifferentNamesApart();
    void samePathIgnoresCaseOnCaseInsensitiveVolume();
    void caseDifferentFilesStayDistinctOnCaseSensitiveVolume();
    void sameEntryDistinguishesLinksFromTargetsAndEachOther();
    void sameEntryIgnoresCaseForLinksOnCaseInsensitiveVolume();
    void sameEntryKeepsLinkAndMissingOtherCaseApart();
};

// windows-path-case AC-1: identical paths, a relative detour and a symlink to the target name the same file.
void TestFileIdentity::samePathAcceptsIdenticalRelativeAndSymlinkedPaths()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString note = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(note, QByteArrayLiteral("# Note\n")));
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("sub")));

    QVERIFY(samePath(note, note));
    QVERIFY(samePath(note, dir.filePath(QStringLiteral("sub/../note.md"))));

    const QString link = dir.filePath(QStringLiteral("link.md"));
    if (!createSymlink(note, link)) {
        QSKIP("symlinks are not available on this volume");
    }
    QVERIFY(samePath(link, note));
}

// windows-path-case AC-1: empty paths, missing paths and two different files are not the same file.
void TestFileIdentity::samePathRejectsEmptyMissingAndDifferentFiles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString note = dir.filePath(QStringLiteral("note.md"));
    const QString other = dir.filePath(QStringLiteral("other.md"));
    const QString missing = dir.filePath(QStringLiteral("missing.md"));
    const QString otherMissing = dir.filePath(QStringLiteral("other-missing.md"));
    QVERIFY(trimark::test::writeFile(note, QByteArrayLiteral("# Note\n")));
    QVERIFY(trimark::test::writeFile(other, QByteArrayLiteral("# Other\n")));

    QVERIFY(!samePath(QString(), note));
    QVERIFY(!samePath(note, QString()));
    QVERIFY(!samePath(QString(), QString()));
    QVERIFY(!samePath(note, missing));
    QVERIFY(!samePath(missing, note));
    QVERIFY(!samePath(missing, otherMissing));
    QVERIFY(!samePath(note, other));
}

// windows-path-case AC-1: two hard links with different names are not the same file.
void TestFileIdentity::samePathKeepsHardLinksWithDifferentNamesApart()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString note = dir.filePath(QStringLiteral("note.md"));
    const QString hardLink = dir.filePath(QStringLiteral("hard.md"));
    QVERIFY(trimark::test::writeFile(note, QByteArrayLiteral("# Note\n")));

    std::error_code error;
    std::filesystem::create_hard_link(QFileInfo(note).filesystemFilePath(),
                                      QFileInfo(hardLink).filesystemFilePath(), error);
    if (error) {
        QSKIP("hard links are not available on this volume");
    }
    QVERIFY(!samePath(note, hardLink));
}

// windows-path-case AC-1: on a case-insensitive volume another spelling names the same file.
void TestFileIdentity::samePathIgnoresCaseOnCaseInsensitiveVolume()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString note = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(note, QByteArrayLiteral("# Note\n")));
    const QString otherCase = dir.filePath(QStringLiteral("NOTE.md"));
    if (!QFileInfo::exists(otherCase)) {
        QSKIP("the temporary folder is on a case-sensitive volume");
    }

    QVERIFY(samePath(note, otherCase));
}

// windows-path-case AC-2: on a case-sensitive volume a.md and A.md are two files and two entries.
void TestFileIdentity::caseDifferentFilesStayDistinctOnCaseSensitiveVolume()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString probe = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(probe, QByteArrayLiteral("# Note\n")));
    if (QFileInfo::exists(dir.filePath(QStringLiteral("NOTE.md")))) {
        QSKIP("the temporary folder is on a case-insensitive volume");
    }
    const QString lower = dir.filePath(QStringLiteral("a.md"));
    const QString upper = dir.filePath(QStringLiteral("A.md"));
    QVERIFY(trimark::test::writeFile(lower, QByteArrayLiteral("# lower\n")));
    QVERIFY(trimark::test::writeFile(upper, QByteArrayLiteral("# upper\n")));

    QVERIFY(!samePath(lower, upper));
    QVERIFY(!sameEntry(lower, upper));
}

// windows-path-case AC-3: a link is different from its target and two links to one target are different entries.
void TestFileIdentity::sameEntryDistinguishesLinksFromTargetsAndEachOther()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("target.md"));
    const QString firstLink = dir.filePath(QStringLiteral("first-link.md"));
    const QString secondLink = dir.filePath(QStringLiteral("second-link.md"));
    QVERIFY(trimark::test::writeFile(target, QByteArrayLiteral("# Target\n")));
    if (!createSymlink(target, firstLink) || !createSymlink(target, secondLink)) {
        QSKIP("symlinks are not available on this volume");
    }

    QVERIFY(!sameEntry(firstLink, target));
    QVERIFY(!sameEntry(target, firstLink));
    QVERIFY(!sameEntry(firstLink, secondLink));
}

// windows-path-case AC-3: on a case-insensitive volume a link in another spelling is the same entry.
void TestFileIdentity::sameEntryIgnoresCaseForLinksOnCaseInsensitiveVolume()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("target.md"));
    const QString link = dir.filePath(QStringLiteral("link.md"));
    QVERIFY(trimark::test::writeFile(target, QByteArrayLiteral("# Target\n")));
    if (!createSymlink(target, link)) {
        QSKIP("symlinks are not available on this volume");
    }
    const QString otherCase = dir.filePath(QStringLiteral("LINK.md"));
    if (!QFileInfo::exists(otherCase)) {
        QSKIP("the temporary folder is on a case-sensitive volume");
    }

    QVERIFY(sameEntry(link, otherCase));
}

// windows-path-case AC-3: on a case-sensitive volume a link and a missing other spelling are different entries.
void TestFileIdentity::sameEntryKeepsLinkAndMissingOtherCaseApart()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString target = dir.filePath(QStringLiteral("target.md"));
    const QString link = dir.filePath(QStringLiteral("link.md"));
    const QString missingOtherCase = dir.filePath(QStringLiteral("LINK.md"));
    QVERIFY(trimark::test::writeFile(target, QByteArrayLiteral("# Target\n")));
    if (!createSymlink(target, link)) {
        QSKIP("symlinks are not available on this volume");
    }
    if (QFileInfo::exists(missingOtherCase)) {
        QSKIP("the temporary folder is on a case-insensitive volume");
    }

    QVERIFY(!sameEntry(link, missingOtherCase));
}

QTEST_MAIN(TestFileIdentity)
#include "tst_fileidentity.moc"
