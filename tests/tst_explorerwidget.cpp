/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_explorerwidget.cpp
 * @brief Tests for the explorer selection API used by File -> New Markdown File.
 */
#include "widgets/ExplorerWidget.hpp"

#include "widgets/MarkdownFileFilterProxy.hpp"

#include "TestFiles.hpp"

#include <QAction>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QList>
#include <QMenu>
#include <QModelIndex>
#include <QPoint>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>

#include <memory>

using trimark::widgets::ExplorerWidget;

class TestExplorerWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void selectedPathIsEmptyWithoutSelection();
    void selectedPathFollowsTheCurrentIndex();
    void setActivePathSelectsAKnownFile();
    void setActivePathSelectsAFileCreatedAfterTheFolderLoaded();
    void aNewerPendingPathReplacesTheOlderOne();
    void userSelectionDropsAStalePendingPath();
    void fileActivationDropsAStalePendingPath();

    void folderAtResolvesFolderFileAndRoot();
    void createContextMenuNeedsAnOpenFolder();
    void contextMenuEmitsNewFileRequestedWithoutActivating();
    void rightClickDoesNotActivateAFile();
    void contextMenuOffersTrashForFilesOnly();
    void contextMenuTrashEmitsTheFileWithoutActivating();
    void clearActivePathDeselectsWithoutActivating();
    void activatingActivePathInAnotherSpellingEmitsNoSignal();

private:
    [[nodiscard]] QModelIndex indexOfFile(const QString& fileName) const;
    void waitForRows();

    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<ExplorerWidget> explorer_;
};

void TestExplorerWidget::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    QVERIFY(trimark::test::writeFile(dir_->path() + QStringLiteral("/a.md"),
                                     QByteArray("# A\n")));
    QVERIFY(trimark::test::writeFile(dir_->path() + QStringLiteral("/b.md"),
                                     QByteArray("# B\n")));
    QVERIFY(QDir().mkpath(dir_->path() + QStringLiteral("/section")));
    explorer_ = std::make_unique<ExplorerWidget>();
    explorer_->resize(400, 600);
}

void TestExplorerWidget::cleanup()
{
    explorer_.reset();
    dir_.reset();
}

QModelIndex TestExplorerWidget::indexOfFile(const QString& fileName) const
{
    const QModelIndex root = explorer_->view()->rootIndex();
    for (int row = 0; row < explorer_->proxyModel()->rowCount(root); ++row) {
        const QModelIndex index = explorer_->proxyModel()->index(row, 0, root);
        if (index.data().toString() == fileName) {
            return index;
        }
    }
    return {};
}

void TestExplorerWidget::waitForRows()
{
    QTRY_VERIFY_WITH_TIMEOUT(
        explorer_->proxyModel()->rowCount(explorer_->view()->rootIndex()) >= 2, 20000);
}

// file-creation AC-1: without a selection there is no target folder.
void TestExplorerWidget::selectedPathIsEmptyWithoutSelection()
{
    QVERIFY(explorer_->selectedPath().isEmpty());
}

// file-creation AC-1: the selected path is the source-model path of the
// current index.
void TestExplorerWidget::selectedPathFollowsTheCurrentIndex()
{
    explorer_->openFolder(dir_->path());
    waitForRows();

    const QModelIndex index = indexOfFile(QStringLiteral("a.md"));
    QVERIFY(index.isValid());
    explorer_->view()->setCurrentIndex(index);

    QCOMPARE(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/a.md")).canonicalFilePath());
}

// file-creation AC-1: the window marks the open document as selected without
// announcing it as a click.
void TestExplorerWidget::setActivePathSelectsAKnownFile()
{
    explorer_->openFolder(dir_->path());
    waitForRows();

    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);
    const QString path = QFileInfo(dir_->path() + QStringLiteral("/b.md")).absoluteFilePath();
    explorer_->setActivePath(path);

    QCOMPARE(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
             QFileInfo(path).canonicalFilePath());
    QCOMPARE(activated.count(), 0);
}

// file-creation AC-1: a file that was created after the folder was loaded is
// selected as soon as the model reports it.
void TestExplorerWidget::setActivePathSelectsAFileCreatedAfterTheFolderLoaded()
{
    explorer_->openFolder(dir_->path());
    waitForRows();

    const QString fresh = dir_->path() + QStringLiteral("/fresh.md");
    QVERIFY(trimark::test::writeFile(fresh, QByteArray()));
    explorer_->setActivePath(fresh);

    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
                              QFileInfo(fresh).canonicalFilePath(), 20000);
}

// file-creation AC-1: only the newest setActivePath is selected; an older
// pending path never wins.
void TestExplorerWidget::aNewerPendingPathReplacesTheOlderOne()
{
    explorer_->openFolder(dir_->path());

    // No event loop in between: both paths are unknown to the model here.
    explorer_->setActivePath(dir_->path() + QStringLiteral("/never.md"));
    const QString real = QFileInfo(dir_->path() + QStringLiteral("/a.md")).absoluteFilePath();
    explorer_->setActivePath(real);

    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
                              QFileInfo(real).canonicalFilePath(), 20000);
}

// file-creation AC-1: a path still waiting for the model never moves the
// selection away from an entry the user picked in the meantime.
void TestExplorerWidget::userSelectionDropsAStalePendingPath()
{
    explorer_->openFolder(dir_->path());
    waitForRows();

    // The window remembers a file that does not exist yet.
    const QString later = dir_->path() + QStringLiteral("/later.md");
    explorer_->setActivePath(later);

    // The user selects another row before the model reports the new file.
    const QModelIndex chosen = indexOfFile(QStringLiteral("b.md"));
    QVERIFY(chosen.isValid());
    explorer_->view()->setCurrentIndex(chosen);

    QVERIFY(trimark::test::writeFile(later, QByteArray()));
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("later.md")).isValid(), 20000);

    QCOMPARE(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/b.md")).canonicalFilePath());
}

// file-creation AC-1: activating a file also drops a pending path, even when
// the current row does not change.
void TestExplorerWidget::fileActivationDropsAStalePendingPath()
{
    explorer_->openFolder(dir_->path());
    waitForRows();

    const QModelIndex chosen = indexOfFile(QStringLiteral("a.md"));
    QVERIFY(chosen.isValid());
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));
    explorer_->view()->setFocus();
    QTRY_VERIFY(explorer_->view()->hasFocus());
    explorer_->view()->setCurrentIndex(chosen);

    // The window remembers a file that does not exist yet, then the user
    // activates the row that is already current.
    const QString later = dir_->path() + QStringLiteral("/activated-later.md");
    explorer_->setActivePath(later);
    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);
    const QRect row = explorer_->view()->visualRect(chosen);
    QVERIFY(row.isValid());
    QTest::mouseClick(explorer_->view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      row.center());
    QCOMPARE(activated.count(), 1);

    QVERIFY(trimark::test::writeFile(later, QByteArray()));
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("activated-later.md")).isValid(), 20000);

    QCOMPARE(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/a.md")).canonicalFilePath());
}

// new-file-access AC-2: a folder row resolves to that folder, a file row to its
// folder and a position without a row to the opened root; without a folder the
// result is empty.
void TestExplorerWidget::folderAtResolvesFolderFileAndRoot()
{
    QVERIFY(explorer_->folderAt(QPoint(5, 5)).isEmpty());

    explorer_->openFolder(dir_->path());
    waitForRows();
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));

    const QModelIndex section = indexOfFile(QStringLiteral("section"));
    QVERIFY(section.isValid());
    const QRect sectionRect = explorer_->view()->visualRect(section);
    QVERIFY(sectionRect.isValid());
    QCOMPARE(QFileInfo(explorer_->folderAt(sectionRect.center())).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/section")).canonicalFilePath());

    const QModelIndex file = indexOfFile(QStringLiteral("a.md"));
    QVERIFY(file.isValid());
    const QRect fileRect = explorer_->view()->visualRect(file);
    QVERIFY(fileRect.isValid());
    QCOMPARE(QFileInfo(explorer_->folderAt(fileRect.center())).canonicalFilePath(),
             QFileInfo(dir_->path()).canonicalFilePath());

    const QPoint below(5, explorer_->view()->viewport()->height() - 2);
    QVERIFY(!explorer_->view()->indexAt(below).isValid());
    QCOMPARE(QFileInfo(explorer_->folderAt(below)).canonicalFilePath(),
             QFileInfo(dir_->path()).canonicalFilePath());
}

// new-file-access AC-2: the context menu needs an open folder and carries only
// the "New Markdown File…" entry; the tree uses a custom context menu.
void TestExplorerWidget::createContextMenuNeedsAnOpenFolder()
{
    QCOMPARE(explorer_->view()->contextMenuPolicy(), Qt::CustomContextMenu);
    QVERIFY(explorer_->createContextMenu(QPoint(5, 5)) == nullptr);

    explorer_->openFolder(dir_->path());
    waitForRows();
    const std::unique_ptr<QMenu> menu = explorer_->createContextMenu(QPoint(5, 5));
    QVERIFY(menu != nullptr);
    const QList<QAction*> actions = menu->actions();
    QCOMPARE(actions.size(), 1);
    QAction* action = actions.first();
    QVERIFY(action != nullptr);
    QCOMPARE(action->objectName(), QStringLiteral("explorerNewFileAction"));
    QCOMPARE(action->text(), QStringLiteral("New Markdown File…"));
}

// new-file-access AC-2: triggering the context entry announces the folder of
// the clicked row and never opens a file.
void TestExplorerWidget::contextMenuEmitsNewFileRequestedWithoutActivating()
{
    explorer_->openFolder(dir_->path());
    waitForRows();
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));

    QSignalSpy requested(explorer_.get(), &ExplorerWidget::newFileRequested);
    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);

    const QModelIndex section = indexOfFile(QStringLiteral("section"));
    QVERIFY(section.isValid());
    const std::unique_ptr<QMenu> menu =
        explorer_->createContextMenu(explorer_->view()->visualRect(section).center());
    QVERIFY(menu != nullptr);
    const QList<QAction*> actions = menu->actions();
    actions.first()->trigger();

    QCOMPARE(requested.count(), 1);
    QCOMPARE(QFileInfo(requested.at(0).at(0).toString()).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/section")).canonicalFilePath());
    QCOMPARE(activated.count(), 0);

    const QModelIndex file = indexOfFile(QStringLiteral("b.md"));
    QVERIFY(file.isValid());
    const std::unique_ptr<QMenu> fileMenu =
        explorer_->createContextMenu(explorer_->view()->visualRect(file).center());
    QVERIFY(fileMenu != nullptr);
    const QList<QAction*> fileActions = fileMenu->actions();
    fileActions.first()->trigger();

    QCOMPARE(requested.count(), 2);
    QCOMPARE(QFileInfo(requested.at(1).at(0).toString()).canonicalFilePath(),
             QFileInfo(dir_->path()).canonicalFilePath());
    QCOMPARE(activated.count(), 0);
}

// new-file-access AC-2: a right click on a file does not open it.
void TestExplorerWidget::rightClickDoesNotActivateAFile()
{
    explorer_->openFolder(dir_->path());
    waitForRows();
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));

    const QModelIndex file = indexOfFile(QStringLiteral("b.md"));
    QVERIFY(file.isValid());
    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);
    QTest::mouseClick(explorer_->view()->viewport(), Qt::RightButton, Qt::NoModifier,
                      explorer_->view()->visualRect(file).center());
    QCOMPARE(activated.count(), 0);
}

// file-deletion AC-1: "Move to Trash" appears behind a separator for a file
// row only; a folder row and empty space keep the folder-only menu.
void TestExplorerWidget::contextMenuOffersTrashForFilesOnly()
{
    explorer_->openFolder(dir_->path());
    waitForRows();
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));

    const QModelIndex file = indexOfFile(QStringLiteral("a.md"));
    QVERIFY(file.isValid());
    const std::unique_ptr<QMenu> fileMenu =
        explorer_->createContextMenu(explorer_->view()->visualRect(file).center());
    QVERIFY(fileMenu != nullptr);
    const QList<QAction*> fileActions = fileMenu->actions();
    QCOMPARE(fileActions.size(), 3);
    QCOMPARE(fileActions.at(0)->objectName(), QStringLiteral("explorerNewFileAction"));
    QVERIFY(fileActions.at(1)->isSeparator());
    QCOMPARE(fileActions.at(2)->objectName(), QStringLiteral("explorerTrashAction"));
    QCOMPARE(fileActions.at(2)->text(), QStringLiteral("Move to Trash"));

    const QModelIndex folder = indexOfFile(QStringLiteral("section"));
    QVERIFY(folder.isValid());
    const std::unique_ptr<QMenu> folderMenu =
        explorer_->createContextMenu(explorer_->view()->visualRect(folder).center());
    QVERIFY(folderMenu != nullptr);
    const QList<QAction*> folderActions = folderMenu->actions();
    QCOMPARE(folderActions.size(), 1);
    QCOMPARE(folderActions.first()->objectName(), QStringLiteral("explorerNewFileAction"));

    const QPoint below(5, explorer_->view()->viewport()->height() - 2);
    QVERIFY(!explorer_->view()->indexAt(below).isValid());
    const std::unique_ptr<QMenu> emptyMenu = explorer_->createContextMenu(below);
    QVERIFY(emptyMenu != nullptr);
    const QList<QAction*> emptyActions = emptyMenu->actions();
    QCOMPARE(emptyActions.size(), 1);
    QCOMPARE(emptyActions.first()->objectName(), QStringLiteral("explorerNewFileAction"));
}

// file-deletion AC-1: the entry announces the file it was opened for and never
// opens it.
void TestExplorerWidget::contextMenuTrashEmitsTheFileWithoutActivating()
{
    explorer_->openFolder(dir_->path());
    waitForRows();
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));

    QSignalSpy requested(explorer_.get(), &ExplorerWidget::trashRequested);
    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);

    const QModelIndex file = indexOfFile(QStringLiteral("b.md"));
    QVERIFY(file.isValid());
    const std::unique_ptr<QMenu> menu =
        explorer_->createContextMenu(explorer_->view()->visualRect(file).center());
    QVERIFY(menu != nullptr);
    const QList<QAction*> actions = menu->actions();
    QCOMPARE(actions.size(), 3);
    actions.last()->trigger();

    QCOMPARE(requested.count(), 1);
    QCOMPARE(QFileInfo(requested.at(0).at(0).toString()).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/b.md")).canonicalFilePath());
    QCOMPARE(activated.count(), 0);
}

// file-deletion AC-4: clearActivePath() deselects without opening a file.
void TestExplorerWidget::clearActivePathDeselectsWithoutActivating()
{
    explorer_->openFolder(dir_->path());
    waitForRows();
    const QString path = QFileInfo(dir_->path() + QStringLiteral("/a.md")).absoluteFilePath();
    explorer_->setActivePath(path);
    QCOMPARE(QFileInfo(explorer_->selectedPath()).canonicalFilePath(),
             QFileInfo(path).canonicalFilePath());

    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);
    explorer_->clearActivePath();
    QVERIFY(explorer_->selectedPath().isEmpty());
    QCOMPARE(activated.count(), 0);
}

// windows-path-case AC-4: activating the row whose active path differs only in spelling emits nothing; another file still activates.
void TestExplorerWidget::activatingActivePathInAnotherSpellingEmitsNoSignal()
{
    const QString note = dir_->path() + QStringLiteral("/note.md");
    QVERIFY(trimark::test::writeFile(note, QByteArrayLiteral("# Note\n")));
    const QString otherCase = dir_->path() + QStringLiteral("/NOTE.md");
    if (!QFileInfo::exists(otherCase)) {
        QSKIP("the temporary folder is on a case-sensitive volume");
    }
    explorer_->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    explorer_->show();
    QVERIFY(QTest::qWaitForWindowExposed(explorer_.get()));
    explorer_->view()->setFocus();
    QTRY_VERIFY(explorer_->view()->hasFocus());

    explorer_->setActivePath(otherCase);
    QSignalSpy activated(explorer_.get(), &ExplorerWidget::fileActivated);

    const QModelIndex activeRow = indexOfFile(QStringLiteral("note.md"));
    QVERIFY(activeRow.isValid());
    const QRect activeRect = explorer_->view()->visualRect(activeRow);
    QVERIFY(activeRect.isValid());
    QTest::mouseClick(explorer_->view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      activeRect.center());
    QCOMPARE(activated.count(), 0);

    const QModelIndex otherRow = indexOfFile(QStringLiteral("b.md"));
    QVERIFY(otherRow.isValid());
    const QRect otherRect = explorer_->view()->visualRect(otherRow);
    QVERIFY(otherRect.isValid());
    QTest::mouseClick(explorer_->view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      otherRect.center());
    QCOMPARE(activated.count(), 1);
    QCOMPARE(QFileInfo(activated.at(0).at(0).toString()).canonicalFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/b.md")).canonicalFilePath());
}

QTEST_MAIN(TestExplorerWidget)
#include "tst_explorerwidget.moc"
