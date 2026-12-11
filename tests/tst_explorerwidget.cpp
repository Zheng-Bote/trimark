/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_explorerwidget.cpp
 * @brief Tests for the explorer selection API used by File -> New Markdown File.
 */
#include "widgets/ExplorerWidget.hpp"

#include "widgets/MarkdownFileFilterProxy.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QModelIndex>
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

QTEST_MAIN(TestExplorerWidget)

#include "tst_explorerwidget.moc"
