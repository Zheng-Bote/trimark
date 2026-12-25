/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_documentmanager.cpp
 * @brief Tests for asynchronous document loading and dirty state.
 */
#include "core/DocumentManager.hpp"

#include "TestFiles.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <atomic>
#include <chrono>

using trimark::core::Document;
using trimark::core::DocumentManager;
using trimark::core::LineEnding;
using trimark::core::SaveMode;

namespace {

/** @brief Processes events for at least @p milliseconds without a blocking sleep. */
void drainEvents(int milliseconds)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(milliseconds);
    loop.exec();
}

[[nodiscard]] QByteArray readBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

} // namespace

class TestDocumentManager : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void loadsFileAsynchronously();
    void loadFailureEmitsMessage();
    void rejectsDirectoryAsNonRegularFile();
    void rejectsEmptyPath();
    void preservesBomAndCrLf();
    void loadsInvalidUtf8AsReadOnly();
    void staleLoadForNonCurrentPathIsDropped();
    void setTextMarksDocumentDirty();
    void loadsFiveMegabytesUnderFiveSeconds();

    void savesExplicitlyAndClearsDirty();
    void savesAsANewPath();
    void refusesSaveWithoutDocument();
    void readOnlyDocumentIsNeverWritten();
    void preservesBomAndCrLfOnSave();
    void autoSaveDoesNotRecreateRemovedFile();
    void explicitSaveRecreatesRemovedFile();
    void conflictAbortsSaveAndKeepsDiskContent();
    void lateWatcherNotificationIsCaughtByPreSaveCheck();
    void keepMineIsAuthorisedOnlyForObservedHash();
    void ownSaveIsNotReportedAsExternalChange();
    void saveRetriesWhenTheFileCannotBeReplaced();
    void saveRetryKeepsAnExternalChange();
    void saveFailsAfterTheLastRetry();
    void externalChangeMarksLocalChanges();
    void emptyingAFileBeforeWritingItIsOneExternalChange();
    void deletionIsReportedAsFileRemoved();
    void readFailureIsNotReportedAsDeletion();
    void openDropsQueuedSaveAndKeepsNewDocument();
    void saveIsIgnoredWhileALoadIsPending();
    void saveAsLeavesTheTargetUnread();
    void saveAsToTheSameFileKeepsThePreSaveCheck();
    void saveAsToTheOtherSpellingKeepsThePreSaveCheck();
    void saveAsToCaseDifferentFileWritesTheTarget();
    void openStoresTheAbsoluteCleanedPath();
    void savesFiveMegabytesOffTheGuiThread();
    void failedSaveDropsAQueuedPlainSave();
    void closeRefusesWhileADocumentIsBusy();
    void closeClearsTheDocumentAndDropsLateOutcomes();

private:
    void openPath(DocumentManager& manager, const QString& path);
};

// mvp-reader-1-core AC-7: loading records the text, BOM/line-ending format and SHA-256 disk hash.
void TestDocumentManager::loadsFileAsynchronously()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    const QByteArray bytes("hello\nworld\n");
    QVERIFY(trimark::test::writeFile(path, bytes));

    DocumentManager manager;
    QSignalSpy spy(&manager, &DocumentManager::documentLoaded);
    manager.open(path);
    QTRY_COMPARE(spy.count(), 1);

    const Document document = spy.at(0).at(0).value<Document>();
    QCOMPARE(document.path, path);
    QCOMPARE(document.text, QStringLiteral("hello\nworld\n"));
    QCOMPARE(document.format.hasBom, false);
    QCOMPARE(document.format.lineEnding, LineEnding::Lf);
    QCOMPARE(document.readOnly, false);
    QCOMPARE(document.diskHash, QCryptographicHash::hash(bytes, QCryptographicHash::Sha256));
    QCOMPARE(manager.currentPath(), path);
}

// mvp-reader-1-core AC-7: a missing file reports a non-empty load error.
void TestDocumentManager::loadFailureEmitsMessage()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("missing.md"));

    DocumentManager manager;
    QSignalSpy spy(&manager, &DocumentManager::loadFailed);
    manager.open(path);
    QTRY_COMPARE(spy.count(), 1);
    const QString message = spy.at(0).at(0).toString();
    QVERIFY(!message.isEmpty());
}

// mvp-reader-1-core AC-7: a directory is not a regular file and reports loadFailed, never empty text.
void TestDocumentManager::rejectsDirectoryAsNonRegularFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    DocumentManager manager;
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    QSignalSpy failed(&manager, &DocumentManager::loadFailed);
    manager.open(dir.path());
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(loaded.count(), 0);
    QVERIFY(!failed.at(0).at(0).toString().isEmpty());
}

// mvp-reader-1-core AC-7: an empty path reports loadFailed.
void TestDocumentManager::rejectsEmptyPath()
{
    DocumentManager manager;
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    QSignalSpy failed(&manager, &DocumentManager::loadFailed);
    manager.open(QString());
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(loaded.count(), 0);
    QVERIFY(!failed.at(0).at(0).toString().isEmpty());
}

// mvp-reader-1-core AC-7: BOM and CRLF are preserved in the document format.
void TestDocumentManager::preservesBomAndCrLf()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("crlf.md"));
    QByteArray bytes("\xEF\xBB\xBF", 3);
    bytes.append("a\r\nb\r\n");
    QVERIFY(trimark::test::writeFile(path, bytes));

    DocumentManager manager;
    QSignalSpy spy(&manager, &DocumentManager::documentLoaded);
    manager.open(path);
    QTRY_COMPARE(spy.count(), 1);

    const Document document = spy.at(0).at(0).value<Document>();
    QCOMPARE(document.format.hasBom, true);
    QCOMPARE(document.format.lineEnding, LineEnding::CrLf);
    QCOMPARE(document.text, QStringLiteral("a\nb\n"));
}

// mvp-reader-1-core AC-7: invalid UTF-8 loads as read-only with replacement characters.
void TestDocumentManager::loadsInvalidUtf8AsReadOnly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("invalid.md"));
    const QByteArray bytes("valid text \xFF\n");
    QVERIFY(trimark::test::writeFile(path, bytes));

    DocumentManager manager;
    QSignalSpy spy(&manager, &DocumentManager::documentLoaded);
    manager.open(path);
    QTRY_COMPARE(spy.count(), 1);

    const Document document = spy.at(0).at(0).value<Document>();
    QCOMPARE(document.readOnly, true);
    QVERIFY(!document.text.isEmpty());
    QVERIFY(document.text.contains(QChar(0xFFFD)));
}

// mvp-reader-1-core AC-8: a result for a path that is no longer current is dropped.
void TestDocumentManager::staleLoadForNonCurrentPathIsDropped()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString slowPath = dir.filePath(QStringLiteral("a-large.md"));
    const QString fastPath = dir.filePath(QStringLiteral("b-small.md"));
    QVERIFY(trimark::test::writeFile(slowPath, QByteArray(256 * 1024, 'a')));
    QVERIFY(trimark::test::writeFile(fastPath, QByteArray("small\n")));

    DocumentManager manager;
    QSignalSpy spy(&manager, &DocumentManager::documentLoaded);
    manager.open(slowPath);
    manager.open(fastPath);

    QTRY_COMPARE(spy.count(), 1);
    QTest::qWait(200);
    QCOMPARE(spy.count(), 1);
    const Document document = spy.at(0).at(0).value<Document>();
    QCOMPARE(document.path, fastPath);
}

// mvp-reader-1-core AC-7: setText marks the document dirty exactly once.
void TestDocumentManager::setTextMarksDocumentDirty()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    manager.open(path);
    QTRY_COMPARE(loaded.count(), 1);

    QSignalSpy dirty(&manager, &DocumentManager::dirtyChanged);
    QCOMPARE(manager.isDirty(), false);
    manager.setText(QStringLiteral("changed\n"));
    QCOMPARE(manager.isDirty(), true);
    QCOMPARE(dirty.count(), 1);
    QCOMPARE(dirty.at(0).at(0).toBool(), true);
    QCOMPARE(manager.current().text, QStringLiteral("changed\n"));
}

// mvp-reader-1-core AC-8: a 5 MB file loads asynchronously and finishes well under 5 s.
void TestDocumentManager::loadsFiveMegabytesUnderFiveSeconds()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("large.md"));
    const QByteArray bytes(5 * 1024 * 1024, 'a');
    QVERIFY(trimark::test::writeFile(path, bytes));

    DocumentManager manager;
    QSignalSpy spy(&manager, &DocumentManager::documentLoaded);
    QElapsedTimer timer;
    timer.start();
    manager.open(path);
    const qint64 scheduleTime = timer.elapsed();
    QVERIFY2(scheduleTime < 500, "open() must not block on the 5 MB file");

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
    QVERIFY2(timer.elapsed() < 5000, "5 MB load must finish within 5 s");
    QCOMPARE(manager.current().text.size(), qsizetype(5 * 1024 * 1024));
}

// mvp-reader-4-persistence AC-1: an explicit save writes the text atomically,
// clears dirty and updates the recorded disk hash.
void TestDocumentManager::savesExplicitlyAndClearsDirty()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    manager.setText(QStringLiteral("changed\n"));

    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(saved.count(), 1);
    QVERIFY(!manager.isDirty());
    QCOMPARE(readBytes(path), QByteArray("changed\n"));
    QCOMPARE(manager.current().diskHash,
             QCryptographicHash::hash(QByteArray("changed\n"), QCryptographicHash::Sha256));
}

// mvp-reader-4-persistence AC-5: Save As writes a new file, switches the current
// path and leaves the original file untouched; the document is no longer dirty.
void TestDocumentManager::savesAsANewPath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("old.md"));
    const QString target = dir.filePath(QStringLiteral("new.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    manager.setText(QStringLiteral("as new\n"));

    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.saveAs(target);
    QTRY_COMPARE(saved.count(), 1);
    QVERIFY(!manager.isDirty());
    QCOMPARE(readBytes(target), QByteArray("as new\n"));
    QCOMPARE(readBytes(path), QByteArray("original\n"));
    QCOMPARE(manager.currentPath(), target);
}

// mvp-reader-4-persistence AC-1: saving without an open document reports a
// failure instead of touching any path.
void TestDocumentManager::refusesSaveWithoutDocument()
{
    DocumentManager manager;
    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Explicit);
    QCOMPARE(failed.count(), 1);
    QVERIFY(!failed.at(0).at(0).toString().isEmpty());
}

// mvp-reader-4-persistence AC-4: a read-only document is never written, not even
// through Save As, and a new target file is not created.
void TestDocumentManager::readOnlyDocumentIsNeverWritten()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("invalid.md"));
    const QString target = dir.filePath(QStringLiteral("copy.md"));
    const QByteArray bytes("valid \xFF\n");
    QVERIFY(trimark::test::writeFile(path, bytes));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(manager.current().readOnly);
    manager.setText(QStringLiteral("changed\n"));

    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Explicit);
    QCOMPARE(failed.count(), 1);
    manager.saveAs(target);
    QCOMPARE(failed.count(), 2);
    QCOMPARE(readBytes(path), bytes);
    QVERIFY(!QFile::exists(target));
    QVERIFY(manager.isDirty());
}

// mvp-reader-4-persistence AC-4: saving keeps the UTF-8 BOM and the CRLF line
// endings of the decoded document.
void TestDocumentManager::preservesBomAndCrLfOnSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("crlf.md"));
    QByteArray bytes("\xEF\xBB\xBF", 3);
    bytes.append("a\r\nb\r\n");
    QVERIFY(trimark::test::writeFile(path, bytes));

    DocumentManager manager;
    openPath(manager, path);
    manager.setText(QStringLiteral("x\ny\n"));

    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(saved.count(), 1);

    QByteArray expected("\xEF\xBB\xBF", 3);
    expected.append("x\r\ny\r\n");
    QCOMPARE(readBytes(path), expected);
}

// mvp-reader-4-persistence AC-2: auto save never recreates a deleted file.
void TestDocumentManager::autoSaveDoesNotRecreateRemovedFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(QFile::remove(path));
    manager.setText(QStringLiteral("changed\n"));

    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Auto);
    QTRY_COMPARE(failed.count(), 1);
    QVERIFY(!QFile::exists(path));
    QVERIFY(manager.isDirty());
    QVERIFY(manager.isFileRemoved());
}

// mvp-reader-4-persistence AC-2: an explicit save recreates a deleted file.
void TestDocumentManager::explicitSaveRecreatesRemovedFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(QFile::remove(path));
    manager.setText(QStringLiteral("restored\n"));

    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("restored\n"));
    QVERIFY(!manager.isDirty());
    QVERIFY(!manager.isFileRemoved());
}

// mvp-reader-4-persistence AC-2: an external change aborts the save before it
// writes; the file on disk keeps the other program's content.
void TestDocumentManager::conflictAbortsSaveAndKeepsDiskContent()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(failed.count(), 1);
    QVERIFY(failed.at(0).at(0).toString().contains(QStringLiteral("doc.md")));
    QCOMPARE(readBytes(path), QByteArray("external\n"));
    QVERIFY(manager.isDirty());
}

// mvp-reader-4-persistence AC-2: the pre-save hash check catches a change whose
// watcher notification has not been delivered yet.
void TestDocumentManager::lateWatcherNotificationIsCaughtByPreSaveCheck()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);

    // No event processing between the external write and the save: the watcher
    // has not reported anything, only the hash check in the worker can notice.
    QVERIFY(trimark::test::writeFile(path, QByteArray("late external\n")));
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(changed.count(), 0); // the notification was still undelivered
    QCOMPARE(readBytes(path), QByteArray("late external\n"));
    QVERIFY(manager.isDirty());
}

// mvp-reader-4-persistence AC-2: "Keep my version" is authorised only for the
// hash the user was shown; a newer external write still aborts the save.
void TestDocumentManager::keepMineIsAuthorisedOnlyForObservedHash()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);

    QVERIFY(trimark::test::writeFile(path, QByteArray("observed\n")));
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 10000);
    manager.setText(QStringLiteral("mine\n"));

    // A second external write after the observation is not authorised.
    QVERIFY(trimark::test::writeFile(path, QByteArray("newer\n")));
    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::KeepMine);
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("newer\n"));
    QVERIFY(manager.isDirty());

    // Authorised for the hash the failed save just reported (newer): the next
    // "Keep my version" writes immediately.
    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::KeepMine);
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("mine\n"));
    QVERIFY(!manager.isDirty());
}

// mvp-reader-4-persistence AC-2: the watcher does not report the application's
// own write as an external change.
void TestDocumentManager::ownSaveIsNotReportedAsExternalChange()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy saved(&manager, &DocumentManager::saved);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(saved.count(), 1);
    drainEvents(400);
    QCOMPARE(changed.count(), 0);
}

// mvp-reader-4-persistence AC-1: a file that cannot be replaced for a moment is
// saved by a later attempt, without an error.
void TestDocumentManager::saveRetriesWhenTheFileCannotBeReplaced()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("original\n")));

    std::atomic_int attempts = 0; // outlives the manager that uses it
    DocumentManager manager;
    manager.setReplaceFunction(
        [&attempts](QSaveFile& file) { return ++attempts > 2 && file.commit(); });
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy savedSpy(&manager, &DocumentManager::saved);
    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Auto);
    QTRY_COMPARE(savedSpy.count(), 1);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(attempts.load(), 3);
    QVERIFY(!manager.isDirty());
    QCOMPARE(readBytes(path), QByteArrayLiteral("mine\n"));
}

// mvp-reader-4-persistence AC-2: a change by another program between two
// attempts is a conflict and is not overwritten.
void TestDocumentManager::saveRetryKeepsAnExternalChange()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("original\n")));

    std::atomic_int attempts = 0; // outlives the manager that uses it
    DocumentManager manager;
    manager.setReplaceFunction([&attempts, path](QSaveFile& file) {
        if (++attempts == 1) {
            return !trimark::test::writeFile(path, QByteArrayLiteral("external\n"));
        }
        return file.commit();
    });
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy savedSpy(&manager, &DocumentManager::saved);
    QSignalSpy conflict(&manager, &DocumentManager::saveConflict);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(conflict.count(), 1);
    QCOMPARE(savedSpy.count(), 0);
    QCOMPARE(attempts.load(), 1);
    QVERIFY(manager.isDirty());
    QCOMPARE(readBytes(path), QByteArrayLiteral("external\n"));
}

// mvp-reader-4-persistence AC-1: a file that stays blocked is reported once and
// keeps its old content; the edits stay in memory.
void TestDocumentManager::saveFailsAfterTheLastRetry()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("original\n")));

    std::atomic_int attempts = 0; // outlives the manager that uses it
    DocumentManager manager;
    manager.setReplaceFunction([&attempts](QSaveFile&) {
        ++attempts;
        return false;
    });
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy savedSpy(&manager, &DocumentManager::saved);
    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(savedSpy.count(), 0);
    QCOMPARE(attempts.load(), 4);
    QVERIFY(manager.isDirty());
    QCOMPARE(manager.current().text, QStringLiteral("mine\n"));
    QCOMPARE(readBytes(path), QByteArrayLiteral("original\n"));
}

// mvp-reader-4-persistence AC-2: a program that empties the file before it
// writes the new content causes one external change, about the final content.
void TestDocumentManager::emptyingAFileBeforeWritingItIsOneExternalChange()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("original\n")));

    DocumentManager manager;
    manager.setExternalChangeDelay(std::chrono::seconds(3));
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy changed(&manager, &DocumentManager::externalChange);
    // A second watcher shows when the system has reported the empty file.
    QFileSystemWatcher watcher({path});
    QSignalSpy emptied(&watcher, &QFileSystemWatcher::fileChanged);
    QVERIFY(trimark::test::writeFile(path, QByteArray()));
    QTRY_VERIFY(!emptied.isEmpty());
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("external\n")));

    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 10000);
    QCOMPARE(manager.observedExternalHash(),
             QCryptographicHash::hash(QByteArrayLiteral("external\n"),
                                      QCryptographicHash::Sha256));
    // No second report follows.
    QVERIFY(!changed.wait(1500));
    QCOMPARE(changed.count(), 1);
}

// mvp-reader-4-persistence AC-2: an external change reports whether the document
// has local unsaved changes.
void TestDocumentManager::externalChangeMarksLocalChanges()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy changed(&manager, &DocumentManager::externalChange);
    QVERIFY(trimark::test::writeFile(path, QByteArray("external dirty\n")));
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 10000);
    QCOMPARE(changed.at(0).at(0).toBool(), true);

    openPath(manager, path); // reload the external content, no local changes
    QSignalSpy changedClean(&manager, &DocumentManager::externalChange);
    QVERIFY(trimark::test::writeFile(path, QByteArray("external clean\n")));
    QTRY_COMPARE_WITH_TIMEOUT(changedClean.count(), 1, 10000);
    QCOMPARE(changedClean.at(0).at(0).toBool(), false);
}

// mvp-reader-4-persistence AC-2: a deleted file is reported and can be written
// again with an explicit save.
void TestDocumentManager::deletionIsReportedAsFileRemoved()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(QFile::remove(path));

    QSignalSpy removed(&manager, &DocumentManager::fileRemoved);
    QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 1, 10000);
    QVERIFY(manager.isFileRemoved());
    QCOMPARE(manager.current().text, QStringLiteral("original\n"));

    manager.setText(QStringLiteral("again\n"));
    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::Explicit);
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("again\n"));
    QVERIFY(!manager.isFileRemoved());
}

// mvp-reader-4-persistence AC-2: an existing but unreadable file is not a
// deletion; the watcher re-checks once and ignores the failure afterwards.
void TestDocumentManager::readFailureIsNotReportedAsDeletion()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QSignalSpy removed(&manager, &DocumentManager::fileRemoved);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);

    QVERIFY(QFile::setPermissions(path, QFileDevice::WriteOwner));
    QFile probe(path);
    if (probe.open(QIODevice::ReadOnly)) {
        probe.close();
        QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QSKIP("cannot make the fixture unreadable on this platform (root or Windows)");
    }

    // The external write triggers the watcher, but the hash task cannot read.
    QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
    QElapsedTimer waited;
    waited.start();
    QTRY_VERIFY_WITH_TIMEOUT(waited.elapsed() >= 350, 2000);
    QCOMPARE(removed.count(), 0);
    QVERIFY(!manager.isFileRemoved());
    QCOMPARE(manager.current().text, QStringLiteral("original\n"));

    // Once readable again the next external write is reported normally.
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    QVERIFY(trimark::test::writeFile(path, QByteArray("again\n")));
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 10000);
}

// mvp-reader-4-persistence AC-1: open() drops a queued save and keeps the new
// document; a save that already ran writes its own snapshot only.
void TestDocumentManager::openDropsQueuedSaveAndKeepsNewDocument()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("a.md"));
    const QString second = dir.filePath(QStringLiteral("b.md"));
    QVERIFY(trimark::test::writeFile(first, QByteArray("aaa\n")));
    QVERIFY(trimark::test::writeFile(second, QByteArray("bbb\n")));

    DocumentManager manager;
    openPath(manager, first);
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);

    manager.setText(QStringLiteral("first\n"));
    manager.save(SaveMode::Auto); // starts at once
    QVERIFY(manager.isSaveInFlight());
    manager.setText(QStringLiteral("discarded\n"));
    manager.save(SaveMode::Auto); // queued behind the running save

    manager.open(second);
    QVERIFY(manager.isLoadInFlight());
    manager.save(SaveMode::Explicit); // ignored while the load is pending

    QTRY_COMPARE(loaded.count(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(!manager.isSaveInFlight(), 5000);
    QCOMPARE(manager.currentPath(), QFileInfo(second).absoluteFilePath());
    QCOMPARE(manager.current().text, QStringLiteral("bbb\n"));
    // The running save wrote its own snapshot; the discarded queued save is gone.
    QCOMPARE(readBytes(first), QByteArray("first\n"));
    QCOMPARE(readBytes(second), QByteArray("bbb\n"));

    // The watcher and diskHash belong to the new document.
    QVERIFY(trimark::test::writeFile(first, QByteArray("aaa-external\n")));
    QElapsedTimer quiet;
    quiet.start();
    QTRY_VERIFY_WITH_TIMEOUT(quiet.elapsed() >= 300, 2000);
    QCOMPARE(changed.count(), 0);

    QVERIFY(trimark::test::writeFile(second, QByteArray("bbb-external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 10000);
}

// mvp-reader-4-persistence AC-1: a save requested while a load runs is refused,
// so it can never write the document that is being replaced.
void TestDocumentManager::saveIsIgnoredWhileALoadIsPending()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("a.md"));
    const QString second = dir.filePath(QStringLiteral("b.md"));
    QVERIFY(trimark::test::writeFile(first, QByteArray("aaa\n")));
    QVERIFY(trimark::test::writeFile(second, QByteArray("bbb\n")));

    DocumentManager manager;
    openPath(manager, first);
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);

    manager.open(second);
    manager.setText(QStringLiteral("must not reach a.md\n"));
    manager.save(SaveMode::Explicit);
    QVERIFY(!manager.isSaveInFlight());

    QTRY_COMPARE(loaded.count(), 1);
    QCOMPARE(manager.currentPath(), QFileInfo(second).absoluteFilePath());
    QCOMPARE(readBytes(first), QByteArray("aaa\n"));
}

// mvp-reader-4-persistence AC-5: Save As to another file neither reads nor
// hashes the target, so a write-only target is overwritten.
void TestDocumentManager::saveAsLeavesTheTargetUnread()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString source = dir.filePath(QStringLiteral("source.md"));
    const QString target = dir.filePath(QStringLiteral("target.md"));
    QVERIFY(trimark::test::writeFile(source, QByteArray("source\n")));
    QVERIFY(trimark::test::writeFile(target, QByteArray("target\n")));

    DocumentManager manager;
    openPath(manager, source);
    manager.setText(QStringLiteral("saved as\n"));

    QVERIFY(QFile::setPermissions(target, QFileDevice::WriteOwner));
    QFile probe(target);
    if (probe.open(QIODevice::ReadOnly)) {
        probe.close();
        QVERIFY(QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        QSKIP("cannot make the fixture unreadable on this platform (root or Windows)");
    }

    QSignalSpy saved(&manager, &DocumentManager::saved);
    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.saveAs(target);
    QTRY_VERIFY_WITH_TIMEOUT(saved.count() + failed.count() > 0, 5000);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(saved.count(), 1);
    // QSaveFile kept the target's write-only permissions; restore them to read.
    QVERIFY(QFile::setPermissions(target, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    QCOMPARE(readBytes(target), QByteArray("saved as\n"));
}

// mvp-reader-4-persistence AC-2: Save As to the same file keeps the pre-save
// check, so an external change still aborts it.
void TestDocumentManager::saveAsToTheSameFileKeepsThePreSaveCheck()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.saveAs(path);
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("external\n"));
}

// windows-path-case AC-1: Save As to the open document in another spelling still checks for external changes.
void TestDocumentManager::saveAsToTheOtherSpellingKeepsThePreSaveCheck()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("note.md"));
    const QString otherCase = dir.filePath(QStringLiteral("NOTE.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("original\n")));
    if (!QFileInfo::exists(otherCase)) {
        QSKIP("the temporary folder is on a case-sensitive volume");
    }

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(trimark::test::writeFile(path, QByteArrayLiteral("external\n")));
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy conflict(&manager, &DocumentManager::saveConflict);
    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.saveAs(otherCase);
    QTRY_COMPARE(conflict.count(), 1);
    QCOMPARE(saved.count(), 0);
    QCOMPARE(readBytes(path), QByteArrayLiteral("external\n"));
    QCOMPARE(readBytes(otherCase), QByteArrayLiteral("external\n"));
}

// windows-path-case AC-2: Save As from a.md to A.md on a case-sensitive volume writes the target and leaves the source unchanged.
void TestDocumentManager::saveAsToCaseDifferentFileWritesTheTarget()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString probe = dir.filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(probe, QByteArrayLiteral("# Note\n")));
    if (QFileInfo::exists(dir.filePath(QStringLiteral("NOTE.md")))) {
        QSKIP("the temporary folder is on a case-insensitive volume");
    }
    const QString source = dir.filePath(QStringLiteral("a.md"));
    const QString target = dir.filePath(QStringLiteral("A.md"));
    QVERIFY(trimark::test::writeFile(source, QByteArrayLiteral("source\n")));
    QVERIFY(trimark::test::writeFile(target, QByteArrayLiteral("target\n")));

    DocumentManager manager;
    openPath(manager, source);
    manager.setText(QStringLiteral("changed\n"));

    QSignalSpy conflict(&manager, &DocumentManager::saveConflict);
    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.saveAs(target);
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(conflict.count(), 0);
    QCOMPARE(readBytes(target), QByteArrayLiteral("changed\n"));
    QCOMPARE(readBytes(source), QByteArrayLiteral("source\n"));
}

// mvp-reader-4-persistence AC-2: open() stores the absolute, cleaned path so
// watcher notifications for the cleaned platform path still match.
void TestDocumentManager::openStoresTheAbsoluteCleanedPath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));
    const QString uncleaned = dir.path() + QStringLiteral("/./doc.md");

    DocumentManager manager;
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);
    manager.open(uncleaned);
    QTRY_COMPARE(loaded.count(), 1);

    QCOMPARE(manager.currentPath(), QFileInfo(path).absoluteFilePath());
    QVERIFY(!manager.currentPath().contains(QStringLiteral("/./")));

    QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 10000);
}

// mvp-reader-4-persistence AC-7: a 5 MB save returns to the caller immediately,
// runs off the GUI thread and lets the GUI thread keep processing events.
void TestDocumentManager::savesFiveMegabytesOffTheGuiThread()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("large.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray(5 * 1024 * 1024, 'a')));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(manager.current().text.size() == qsizetype(5 * 1024 * 1024));
    manager.setText(QString(5 * 1024 * 1024, QLatin1Char('b')));
    QVERIFY(manager.isDirty());

    int guiTicks = 0;
    QTimer ticker;
    ticker.setInterval(0);
    QObject::connect(&ticker, &QTimer::timeout, [&guiTicks] { ++guiTicks; });
    ticker.start();

    QElapsedTimer timer;
    timer.start();
    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::Explicit);
    const qint64 scheduleTime = timer.elapsed();
    QVERIFY2(scheduleTime < 500, "save() must not encode or write on the GUI thread");

    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 5000);
    ticker.stop();
    QVERIFY2(guiTicks > 0, "the GUI thread must keep processing events during the save");
    QVERIFY(!manager.isDirty());
    QCOMPARE(QFileInfo(path).size(), qint64(5 * 1024 * 1024));
}

// mvp-reader-4-persistence AC-1: a save that fails drops a queued plain save,
// so one failure shows one dialog; a queued Save As still runs afterwards.
void TestDocumentManager::failedSaveDropsAQueuedPlainSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    const QString target = dir.filePath(QStringLiteral("target.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
    manager.setText(QStringLiteral("mine\n"));

    QSignalSpy failed(&manager, &DocumentManager::saveFailed);
    manager.save(SaveMode::Explicit);
    manager.save(SaveMode::Explicit); // queued behind the failing save
    QTRY_COMPARE(failed.count(), 1);
    QElapsedTimer waited;
    waited.start();
    QTRY_VERIFY_WITH_TIMEOUT(waited.elapsed() >= 400, 2000);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("external\n"));
    QVERIFY(!manager.isSaveInFlight());

    // A Save As is not dropped by the failure and still runs.
    QSignalSpy saved(&manager, &DocumentManager::saved);
    manager.save(SaveMode::Explicit); // fails again, drops the plain queue
    manager.saveAs(target);
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(failed.count(), 2);
    QCOMPARE(readBytes(target), QByteArray("mine\n"));
    QCOMPARE(readBytes(path), QByteArray("external\n"));
}

// file-deletion AC-4: close() refuses while a save or a load is in flight and
// changes nothing; the running operation finishes normally.
void TestDocumentManager::closeRefusesWhileADocumentIsBusy()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    const QString second = dir.filePath(QStringLiteral("second.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));
    QVERIFY(trimark::test::writeFile(second, QByteArray("second\n")));

    DocumentManager manager;
    openPath(manager, path);
    QSignalSpy closed(&manager, &DocumentManager::documentClosed);
    QSignalSpy saved(&manager, &DocumentManager::saved);

    manager.setText(QStringLiteral("mine\n"));
    manager.save(SaveMode::Explicit);
    QVERIFY(manager.isSaveInFlight());
    QVERIFY(!manager.close());
    QCOMPARE(closed.count(), 0);
    QCOMPARE(manager.currentPath(), path);
    QCOMPARE(manager.current().text, QStringLiteral("mine\n"));
    // The save that was already running still reaches its own file.
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(readBytes(path), QByteArray("mine\n"));

    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    manager.open(second);
    QVERIFY(manager.isLoadInFlight());
    QVERIFY(!manager.close());
    QCOMPARE(closed.count(), 0);
    QTRY_COMPARE(loaded.count(), 1);
    QCOMPARE(manager.currentPath(), QFileInfo(second).absoluteFilePath());
}

// file-deletion AC-4: close() clears path, text, hash and dirty state, emits
// documentClosed once, and no later save or watcher result writes or reopens
// anything.
void TestDocumentManager::closeClearsTheDocumentAndDropsLateOutcomes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    const QString target = dir.filePath(QStringLiteral("target.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("original\n")));

    DocumentManager manager;
    openPath(manager, path);
    manager.setText(QStringLiteral("mine\n"));
    QSignalSpy dirty(&manager, &DocumentManager::dirtyChanged);
    QSignalSpy closed(&manager, &DocumentManager::documentClosed);
    QSignalSpy saved(&manager, &DocumentManager::saved);
    QSignalSpy changed(&manager, &DocumentManager::externalChange);
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);

    // A change on disk is pending for the watcher when the document closes.
    QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
    QVERIFY(manager.close());

    QCOMPARE(closed.count(), 1);
    QCOMPARE(manager.currentPath(), QString());
    QCOMPARE(manager.current().text, QString());
    QVERIFY(manager.current().diskHash.isEmpty());
    QVERIFY(!manager.isDirty());
    QVERIFY(!manager.isSaveInFlight());
    QVERIFY(!manager.isLoadInFlight());
    QVERIFY(dirty.count() >= 1);
    QCOMPARE(dirty.last().at(0).toBool(), false);

    // Without a document every save is refused and writes nothing.
    manager.save(SaveMode::Auto);
    manager.save(SaveMode::Explicit);
    manager.saveAs(target);
    drainEvents(400);
    QCOMPARE(saved.count(), 0);
    QCOMPARE(readBytes(path), QByteArray("external\n"));
    QVERIFY(!QFile::exists(target));

    // The watcher result for the closed path and any late load change nothing.
    QCOMPARE(changed.count(), 0);
    QCOMPARE(loaded.count(), 0);
    QCOMPARE(closed.count(), 1);
    QVERIFY(manager.currentPath().isEmpty());
}

void TestDocumentManager::openPath(DocumentManager& manager, const QString& path)
{
    QSignalSpy loaded(&manager, &DocumentManager::documentLoaded);
    manager.open(path);
    QTRY_COMPARE(loaded.count(), 1);
}

QTEST_MAIN(TestDocumentManager)
#include "tst_documentmanager.moc"
