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
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using trimark::core::Document;
using trimark::core::DocumentManager;
using trimark::core::LineEnding;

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

QTEST_MAIN(TestDocumentManager)
#include "tst_documentmanager.moc"
