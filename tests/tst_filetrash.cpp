/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_filetrash.cpp
 * @brief Tests for the validated move of a file to the system trash.
 */
#include "core/FileTrash.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using trimark::core::moveFileToTrash;

namespace {

/**
 * @brief Creates the folder @p path and a Markdown file inside it.
 *
 * Returns the canonical path of the file, so the checks also pass on macOS
 * where a temporary folder is reached through the /private symlink.
 */
[[nodiscard]] QString makeFile(const QString& path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!trimark::test::writeFile(path, QByteArray("# Trash\n"))) {
        return {};
    }
    return QFileInfo(path).absoluteFilePath();
}

} // namespace

class TestFileTrash : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void rejectsEmptyAndUnsafePaths();
    void rejectsRelativePaths();
    void rejectsMissingEntries();
    void rejectsDirectories();
    void rejectsPathsOutsideTheRoot();
    void movesAFileToTheSystemTrash();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QTemporaryDir> outside_;
};

void TestFileTrash::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    outside_ = std::make_unique<QTemporaryDir>();
    QVERIFY(outside_->isValid());
}

void TestFileTrash::cleanup()
{
    dir_.reset();
    outside_.reset();
}

// file-deletion AC-3: an empty, lexically unsafe or non-absolute root or path is
// refused with a message and no file-system access.
void TestFileTrash::rejectsEmptyAndUnsafePaths()
{
    const QString root = dir_->path();
    const QString file = makeFile(root + QStringLiteral("/note.md"));
    QVERIFY(!file.isEmpty());

    const QStringList empty{QString(), QStringLiteral("//server/share/note.md"),
                            QStringLiteral("\\\\server\\share\\note.md"),
                            QStringLiteral("C:note.md")};
    for (const QString& path : empty) {
        const auto moved = moveFileToTrash(root, path);
        QVERIFY2(!moved.has_value(), qPrintable(path));
        QVERIFY2(!moved.error().isEmpty(), qPrintable(path));
    }

    // An unusable root refuses every move, and the file is untouched.
    for (const QString& unusable : {QString(), QStringLiteral("."), QStringLiteral("notes")}) {
        const auto moved = moveFileToTrash(unusable, file);
        QVERIFY(!moved.has_value());
        QVERIFY(!moved.error().isEmpty());
    }
    QVERIFY(QFileInfo::exists(file));
}

// file-deletion AC-3: a relative path is resolved against the working directory,
// never against the opened folder, so it is refused.
void TestFileTrash::rejectsRelativePaths()
{
    const QString root = dir_->path();
    QVERIFY(!makeFile(root + QStringLiteral("/note.md")).isEmpty());

    for (const QString& path : {QStringLiteral("note.md"),
                                QStringLiteral("chapter/note.md")}) {
        const auto moved = moveFileToTrash(root, path);
        QVERIFY2(!moved.has_value(), qPrintable(path));
        QVERIFY(!moved.error().isEmpty());
    }
}

// file-deletion AC-3: an entry that does not exist (anymore) is refused.
void TestFileTrash::rejectsMissingEntries()
{
    const QString missing = dir_->path() + QStringLiteral("/gone.md");
    const auto moved = moveFileToTrash(dir_->path(), missing);
    QVERIFY(!moved.has_value());
    QVERIFY(!moved.error().isEmpty());
}

// file-deletion AC-3: deleting folders is out of scope, so a directory is
// refused, also one inside the opened folder.
void TestFileTrash::rejectsDirectories()
{
    const QString root = dir_->path();
    const QString chapter = root + QStringLiteral("/chapter");
    QVERIFY(QDir().mkpath(chapter));

    for (const QString& path : {root, chapter}) {
        const auto moved = moveFileToTrash(root, path);
        QVERIFY2(!moved.has_value(), qPrintable(path));
        QVERIFY(!moved.error().isEmpty());
    }
    QVERIFY(QFileInfo(chapter).isDir());
}

// file-deletion AC-3: a file outside the opened folder is refused, including
// one below a sibling folder that only shares the prefix of the root.
void TestFileTrash::rejectsPathsOutsideTheRoot()
{
    const QString root = dir_->path() + QStringLiteral("/docs");
    const QString sibling = dir_->path() + QStringLiteral("/docs-secret/secret.md");
    const QString other = outside_->path() + QStringLiteral("/other.md");
    const QString outsideSibling = makeFile(sibling);
    const QString outsideOther = makeFile(other);
    QVERIFY(!outsideSibling.isEmpty());
    QVERIFY(!outsideOther.isEmpty());
    QVERIFY(QDir().mkpath(root));

    for (const QString& path : {outsideSibling, outsideOther}) {
        const auto moved = moveFileToTrash(root, path);
        QVERIFY2(!moved.has_value(), qPrintable(path));
        QVERIFY(!moved.error().isEmpty());
    }
    QVERIFY(QFileInfo::exists(outsideSibling));
    QVERIFY(QFileInfo::exists(outsideOther));
}

// file-deletion AC-3: the real move puts the file into the system trash and
// never deletes it; a symlink is trashed itself, its target stays. Disabled by
// default, because a test never touches the user's real trash.
void TestFileTrash::movesAFileToTheSystemTrash()
{
    if (qEnvironmentVariable("TRIMARK_TEST_REAL_TRASH") != QLatin1String("1")) {
        QSKIP("set TRIMARK_TEST_REAL_TRASH=1 to exercise the real system trash");
    }

    const QString root = dir_->path();
    const QString path = makeFile(root + QStringLiteral("/trash-me.md"));
    QVERIFY(!path.isEmpty());

    const auto moved = moveFileToTrash(root, path);
    QVERIFY2(moved.has_value(), qPrintable(moved.error()));
    QVERIFY(!QFileInfo::exists(path));

#ifndef Q_OS_WIN
    // The link's own location counts: the link goes, the target stays.
    const QString target = makeFile(outside_->path() + QStringLiteral("/target.md"));
    const QString link = root + QStringLiteral("/link.md");
    QVERIFY(QFile::link(target, link));
    const auto linked = moveFileToTrash(root, link);
    QVERIFY2(linked.has_value(), qPrintable(linked.error()));
    QVERIFY(!QFileInfo(link).isSymLink());
    QVERIFY(QFileInfo::exists(target));
#endif
}

QTEST_MAIN(TestFileTrash)

#include "tst_filetrash.moc"
