/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_filecreation.cpp
 * @brief Tests for the new-file name rules and the empty-file creation.
 */
#include "core/FileCreation.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using trimark::core::createEmptyFile;
using trimark::core::NewFileError;
using trimark::core::newMarkdownFilePath;

namespace {

/** @brief Restores a folder's permissions, also when an assertion returns early. */
class PermissionsGuard {
public:
    PermissionsGuard(QString path, QFileDevice::Permissions original)
        : path_(std::move(path))
        , original_(original)
    {
    }
    ~PermissionsGuard() { QFile::setPermissions(path_, original_); }

    PermissionsGuard(const PermissionsGuard&) = delete;
    PermissionsGuard& operator=(const PermissionsGuard&) = delete;

private:
    QString path_;
    QFileDevice::Permissions original_;
};

/** @brief Canonical path of an existing @p path, as the name rules return it. */
[[nodiscard]] QString canonical(const QString& path)
{
    return QFileInfo(path).canonicalFilePath();
}

} // namespace

class TestFileCreation : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void appendsTheMarkdownSuffix();
    void keepsKnownMarkdownSuffixes();
    void keepsSpacesAsTyped();
    void rejectsEmptyAndWhitespaceOnlyNames();
    void rejectsDotNames();
    void rejectsAnEmptyMarkdownStem();
    void rejectsWindowsReservedDeviceNames();
    void acceptsNamesThatOnlyLookReserved();
    void rejectsForbiddenCharacters();
    void acceptsASubfolderInsideTheRoot();
    void rejectsPathsOutsideTheRoot();

    void createsAnEmptyFile();
    void refusesToOverwriteAnExistingFile();
    void reportsAReadOnlyFolder();
    void reportsAMissingFolder();

private:
    std::unique_ptr<QTemporaryDir> dir_;
};

void TestFileCreation::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
}

void TestFileCreation::cleanup()
{
    dir_.reset();
}

// file-creation AC-2: a name without a Markdown suffix gets ".md".
void TestFileCreation::appendsTheMarkdownSuffix()
{
    const QString root = dir_->path();
    const auto path = newMarkdownFilePath(root, root, QStringLiteral("note"));
    QVERIFY(path.has_value());
    QCOMPARE(*path, canonical(root) + QStringLiteral("/note.md"));

    const auto other = newMarkdownFilePath(root, root, QStringLiteral("notes.mdown"));
    QVERIFY(other.has_value());
    QCOMPARE(*other, canonical(root) + QStringLiteral("/notes.mdown.md"));
}

// file-creation AC-2: ".md" and ".markdown" are kept, case-insensitively.
void TestFileCreation::keepsKnownMarkdownSuffixes()
{
    const QString root = dir_->path();
    const QStringList names{QStringLiteral("note.md"), QStringLiteral("NOTE.MD"),
                            QStringLiteral("a.markdown"), QStringLiteral("a.MarkDown")};
    for (const QString& name : names) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY2(path.has_value(), qPrintable(name));
        QCOMPARE(*path, canonical(root) + QLatin1Char('/') + name);
    }
}

// file-creation AC-2: spaces are kept as typed, only a blank name is empty.
void TestFileCreation::keepsSpacesAsTyped()
{
    const QString root = dir_->path();
    const auto path = newMarkdownFilePath(root, root, QStringLiteral(" note "));
    QVERIFY(path.has_value());
    QCOMPARE(*path, canonical(root) + QStringLiteral("/ note .md"));
}

// file-creation AC-2: an empty or all-whitespace name is reported as EmptyName.
void TestFileCreation::rejectsEmptyAndWhitespaceOnlyNames()
{
    const QString root = dir_->path();
    const QStringList names{QString(), QStringLiteral("   "), QStringLiteral("\t")};
    for (const QString& name : names) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY(!path.has_value());
        QCOMPARE(path.error(), NewFileError::EmptyName);
    }
}

// file-creation AC-2: "." and ".." are invalid names.
void TestFileCreation::rejectsDotNames()
{
    const QString root = dir_->path();
    for (const QString& name : {QStringLiteral("."), QStringLiteral("..")}) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY(!path.has_value());
        QCOMPARE(path.error(), NewFileError::InvalidName);
    }
}

// file-creation AC-2: a name that is only a Markdown suffix has no stem and
// would be a hidden file, so it is refused.
void TestFileCreation::rejectsAnEmptyMarkdownStem()
{
    const QString root = dir_->path();
    for (const QString& name :
         {QStringLiteral(".md"), QStringLiteral(".markdown"), QStringLiteral(".MD")}) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY2(!path.has_value(), qPrintable(name));
        QCOMPARE(path.error(), NewFileError::InvalidName);
    }
}

// file-creation AC-2: Windows reserved device names are refused on every
// platform, with or without a Markdown suffix, regardless of case and also
// before a further dot ("COM1.txt.md" names the device COM1 on Windows).
// trash-symlinks AC-4: the part before the first dot, without trailing spaces, is checked.
void TestFileCreation::rejectsWindowsReservedDeviceNames()
{
    const QString root = dir_->path();
    const QStringList names{QStringLiteral("CON"),  QStringLiteral("con"),
                            QStringLiteral("Nul.md"), QStringLiteral("prn"),
                            QStringLiteral("AUX.markdown"), QStringLiteral("COM1"),
                            QStringLiteral("com9.md"), QStringLiteral("LPT1.markdown"),
                            QStringLiteral("lpt9"), QStringLiteral("COM1.txt.md"),
                            QStringLiteral("nul.tar.gz"), QStringLiteral("Aux.notes"),
                            QStringLiteral("CON .md"), QStringLiteral("NUL..md")};
    for (const QString& name : names) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY2(!path.has_value(), qPrintable(name));
        QCOMPARE(path.error(), NewFileError::InvalidName);
    }
}

// file-creation AC-2: names that only start like a device name stay valid.
void TestFileCreation::acceptsNamesThatOnlyLookReserved()
{
    const QString root = dir_->path();
    for (const QString& name : {QStringLiteral("console.md"), QStringLiteral("com10.md"),
                                QStringLiteral("aux-notes.md"), QStringLiteral("notes.con.md"),
                                QStringLiteral("notes .md")}) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY2(path.has_value(), qPrintable(name));
        QCOMPARE(*path, canonical(root) + QLatin1Char('/') + name);
    }
}

// file-creation AC-2: path separators, the Windows-invalid characters and
// control characters are rejected.
void TestFileCreation::rejectsForbiddenCharacters()
{
    const QString root = dir_->path();
    QStringList names;
    const QString forbidden = QStringLiteral("/\\:*?\"<>|");
    for (const QChar character : forbidden) {
        names.append(QStringLiteral("no") + character + QStringLiteral("te"));
    }
    names.append(QStringLiteral("no") + QChar(0x01) + QStringLiteral("te"));
    names.append(QStringLiteral("no") + QChar(0x1f) + QStringLiteral("te"));

    for (const QString& name : names) {
        const auto path = newMarkdownFilePath(root, root, name);
        QVERIFY2(!path.has_value(), qPrintable(name));
        QCOMPARE(path.error(), NewFileError::InvalidName);
    }
}

// file-creation AC-2: a target folder inside the root is accepted.
void TestFileCreation::acceptsASubfolderInsideTheRoot()
{
    const QString root = dir_->path();
    const QString chapter = root + QStringLiteral("/chapter");
    QVERIFY(QDir().mkpath(chapter));

    const auto path = newMarkdownFilePath(root, chapter, QStringLiteral("note"));
    QVERIFY(path.has_value());
    QCOMPARE(*path, canonical(chapter) + QStringLiteral("/note.md"));
}

// file-creation AC-2: a target folder outside the opened root is refused.
void TestFileCreation::rejectsPathsOutsideTheRoot()
{
    const QString root = dir_->path();
    const QString parent = QFileInfo(root).absolutePath();
    const auto outside = newMarkdownFilePath(root, parent, QStringLiteral("note"));
    QVERIFY(!outside.has_value());
    QCOMPARE(outside.error(), NewFileError::OutsideRoot);

    // A relative folder would be resolved against the working directory.
    const auto relative = newMarkdownFilePath(root, QStringLiteral("chapter"),
                                              QStringLiteral("note"));
    QVERIFY(!relative.has_value());
    QCOMPARE(relative.error(), NewFileError::OutsideRoot);
}

// file-creation AC-3: the new file is created and is empty.
void TestFileCreation::createsAnEmptyFile()
{
    const QString path = dir_->path() + QStringLiteral("/fresh.md");
    const auto created = createEmptyFile(path);
    QVERIFY(created.has_value());
    QVERIFY(QFileInfo(path).isFile());
    QCOMPARE(QFileInfo(path).size(), 0);
}

// file-creation AC-3: an existing file keeps its content and is reported.
void TestFileCreation::refusesToOverwriteAnExistingFile()
{
    const QString path = dir_->path() + QStringLiteral("/taken.md");
    QVERIFY(trimark::test::writeFile(path, QByteArray("keep me\n")));

    const auto created = createEmptyFile(path);
    QVERIFY(!created.has_value());
    QCOMPARE(created.error().error, NewFileError::AlreadyExists);
    QVERIFY(!created.error().systemMessage.isEmpty());
    QCOMPARE(QFileInfo(path).size(), 8);
}

// file-creation AC-3: a read-only folder reports the system message; skipped
// where the platform or user cannot make a folder read-only.
void TestFileCreation::reportsAReadOnlyFolder()
{
    const QString folder = dir_->path() + QStringLiteral("/readonly");
    QVERIFY(QDir().mkpath(folder));
    const QFileDevice::Permissions original = QFileInfo(folder).permissions();
    const PermissionsGuard guard(folder, original);
    QVERIFY(QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner));

    QFile probe(folder + QStringLiteral("/probe.md"));
    if (probe.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        probe.close();
        probe.remove();
        QSKIP("cannot make a folder read-only for this user on this platform");
    }

    const auto created = createEmptyFile(folder + QStringLiteral("/note.md"));
    QVERIFY(!created.has_value());
    QCOMPARE(created.error().error, NewFileError::IoError);
    QVERIFY(!created.error().systemMessage.isEmpty());
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/note.md")));
}

// file-creation AC-3: a missing target folder is an I/O error with the system
// message and creates nothing.
void TestFileCreation::reportsAMissingFolder()
{
    const QString path = dir_->path() + QStringLiteral("/missing/note.md");
    const auto created = createEmptyFile(path);
    QVERIFY(!created.has_value());
    QCOMPARE(created.error().error, NewFileError::IoError);
    QVERIFY(!created.error().systemMessage.isEmpty());
    QVERIFY(!QFileInfo::exists(path));
}

QTEST_MAIN(TestFileCreation)

#include "tst_filecreation.moc"
