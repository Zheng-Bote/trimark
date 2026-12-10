/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_autosavecontroller.cpp
 * @brief Tests for the debounced auto save controller.
 */
#include "core/AutoSaveController.hpp"
#include "core/DocumentManager.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <memory>

using trimark::core::AutoSaveController;
using trimark::core::Document;
using trimark::core::DocumentManager;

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

class TestAutoSaveController : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void defaultsToTwoSeconds();
    void savesAfterInactivityDelay();
    void doesNothingWhilePaused();
    void restartsTimerOnEachEdit();
    void doesNotSaveReadOnlyDocument();
    void neverRecreatesDeletedFile();
    void savesAfterASaveThatOutlastsTheTimeout();

private:
    void openCurrent(const QString& path);

    std::unique_ptr<QTemporaryDir> dir_;
    QString path_;
    DocumentManager* manager_{nullptr};
    AutoSaveController* controller_{nullptr};
};

void TestAutoSaveController::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    path_ = dir_->filePath(QStringLiteral("note.md"));
    QVERIFY(trimark::test::writeFile(path_, QByteArray("# note\n")));

    manager_ = new DocumentManager();
    controller_ = new AutoSaveController(*manager_);
    openCurrent(path_);
}

void TestAutoSaveController::cleanup()
{
    delete controller_;
    controller_ = nullptr;
    delete manager_;
    manager_ = nullptr;
    dir_.reset();
}

void TestAutoSaveController::openCurrent(const QString& path)
{
    QSignalSpy loaded(manager_, &DocumentManager::documentLoaded);
    manager_->open(path);
    QTRY_COMPARE(loaded.count(), 1);
}

// mvp-reader-4-persistence AC-1: the inactivity delay defaults to 2000 ms.
void TestAutoSaveController::defaultsToTwoSeconds()
{
    QCOMPARE(controller_->interval(), AutoSaveController::kDefaultIntervalMs);
    QCOMPARE(controller_->interval(), 2000);
}

// mvp-reader-4-persistence AC-1: an edit is saved after the inactivity delay and
// the document is no longer dirty afterwards.
void TestAutoSaveController::savesAfterInactivityDelay()
{
    QSignalSpy saved(manager_, &DocumentManager::saved);
    controller_->setInterval(20);

    manager_->setText(QStringLiteral("# edited\n"));
    controller_->schedule();
    QTRY_COMPARE(saved.count(), 1);
    QVERIFY(!manager_->isDirty());
    QCOMPARE(readBytes(path_), QByteArray("# edited\n"));
}

// mvp-reader-4-persistence AC-2: while a conflict dialog holds auto save paused,
// no save is started, and the file is not touched.
void TestAutoSaveController::doesNothingWhilePaused()
{
    QSignalSpy saved(manager_, &DocumentManager::saved);
    controller_->setInterval(20);
    controller_->pause();
    QVERIFY(controller_->isPaused());

    manager_->setText(QStringLiteral("# paused\n"));
    controller_->schedule();
    drainEvents(150);
    QCOMPARE(saved.count(), 0);
    QVERIFY(manager_->isDirty());
    QCOMPARE(readBytes(path_), QByteArray("# note\n"));

    controller_->resume();
    QVERIFY(!controller_->isPaused());
    manager_->setText(QStringLiteral("# resumed\n"));
    controller_->schedule();
    QTRY_COMPARE(saved.count(), 1);
    QCOMPARE(readBytes(path_), QByteArray("# resumed\n"));
}

// mvp-reader-4-persistence AC-1: every edit restarts the timer, so a document
// that keeps changing is not written between the edits.
void TestAutoSaveController::restartsTimerOnEachEdit()
{
    QSignalSpy saved(manager_, &DocumentManager::saved);
    controller_->setInterval(500);

    manager_->setText(QStringLiteral("# first\n"));
    controller_->schedule();
    drainEvents(300);
    QCOMPARE(saved.count(), 0);

    manager_->setText(QStringLiteral("# second\n"));
    controller_->schedule();
    drainEvents(300);
    QCOMPARE(saved.count(), 0); // 300 ms after the second edit, still below 500

    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 1, 3000);
    QCOMPARE(readBytes(path_), QByteArray("# second\n"));
}

// mvp-reader-4-persistence AC-4: a read-only document (invalid UTF-8) is never
// written, even when it is marked dirty programmatically.
void TestAutoSaveController::doesNotSaveReadOnlyDocument()
{
    const QString invalid = dir_->filePath(QStringLiteral("invalid.md"));
    const QByteArray bytes("valid \xFF\n");
    QVERIFY(trimark::test::writeFile(invalid, bytes));
    openCurrent(invalid);
    QVERIFY(manager_->current().readOnly);

    QSignalSpy saved(manager_, &DocumentManager::saved);
    controller_->setInterval(20);
    manager_->setText(QStringLiteral("changed\n"));
    controller_->schedule();
    drainEvents(150);
    QCOMPARE(saved.count(), 0);
    QCOMPARE(readBytes(invalid), bytes);
}

// mvp-reader-4-persistence AC-2: auto save never recreates a deleted file.
void TestAutoSaveController::neverRecreatesDeletedFile()
{
    QVERIFY(QFile::remove(path_));
    QSignalSpy removed(manager_, &DocumentManager::fileRemoved);
    QTRY_COMPARE_WITH_TIMEOUT(removed.count(), 1, 10000);
    QVERIFY(manager_->isFileRemoved());

    QSignalSpy saved(manager_, &DocumentManager::saved);
    controller_->setInterval(20);
    manager_->setText(QStringLiteral("# after delete\n"));
    controller_->schedule();
    drainEvents(150);
    QCOMPARE(saved.count(), 0);
    QVERIFY(!QFile::exists(path_));
}

// mvp-reader-4-persistence AC-1: a timeout that fires during a slow save
// restarts itself, so an edit made during the save is written afterwards.
void TestAutoSaveController::savesAfterASaveThatOutlastsTheTimeout()
{
    constexpr qsizetype kSize = 16 * 1024 * 1024;
    const QString large = dir_->filePath(QStringLiteral("large.md"));
    QVERIFY(trimark::test::writeFile(large, QByteArray(kSize, 'a')));
    openCurrent(large);

    QSignalSpy saved(manager_, &DocumentManager::saved);
    controller_->setInterval(1);

    manager_->setText(QString(kSize, QLatin1Char('a')));
    manager_->save(trimark::core::SaveMode::Auto); // runs while the timer fires
    QVERIFY(manager_->isSaveInFlight());
    manager_->setText(QString(kSize, QLatin1Char('b')));
    controller_->schedule();

    // The first save finishes, but the edit made during it is still dirty: the
    // restarted timer saves it without another schedule() call.
    QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 30000);
    QVERIFY(!manager_->isDirty());
    QCOMPARE(readBytes(large), QByteArray(kSize, 'b'));
}

QTEST_MAIN(TestAutoSaveController)
#include "tst_autosavecontroller.moc"
