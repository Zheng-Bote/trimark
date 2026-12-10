/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_markdownfilefilterproxy.cpp
 * @brief Tests for the explorer Markdown filter and asynchronous folder open.
 */
#include "widgets/ExplorerWidget.hpp"
#include "widgets/MarkdownFileFilterProxy.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QElapsedTimer>
#include <QFileSystemModel>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>

#include <memory>

using trimark::widgets::ExplorerWidget;
using trimark::widgets::MarkdownFileFilterProxy;

class TestMarkdownFileFilterProxy : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void acceptsDirectoriesAndMarkdownExtensions();
    void rejectsOtherFiles();
    void sortsDirectoriesFirst();
    void opensLargeFolderWithoutBlocking();
    void opensOnSingleClick();
    void doubleClickEmitsOnce();
    void arrowNavigationEmitsNothing();

private:
    [[nodiscard]] QModelIndex rootIndex(const ExplorerWidget& explorer) const;
    [[nodiscard]] QString nameAt(const ExplorerWidget& explorer, int row) const;

    std::unique_ptr<QTemporaryDir> dir_;
};

void TestMarkdownFileFilterProxy::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    const QString root = dir_->path();
    QVERIFY(QDir().mkpath(root + QStringLiteral("/sub folder")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/a.md"), QByteArray("# a\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/B.MD"), QByteArray("# b\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/c.markdown"),
                                     QByteArray("# c\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/d.MDOWN"),
                                     QByteArray("# d\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/note.txt"),
                                     QByteArray("text\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/image.png"),
                                     QByteArray("not an image\n")));
}

void TestMarkdownFileFilterProxy::cleanup()
{
    dir_.reset();
}

QModelIndex TestMarkdownFileFilterProxy::rootIndex(const ExplorerWidget& explorer) const
{
    return explorer.view()->rootIndex();
}

QString TestMarkdownFileFilterProxy::nameAt(const ExplorerWidget& explorer, int row) const
{
    return explorer.proxyModel()->index(row, 0, rootIndex(explorer)).data().toString();
}

// mvp-reader-2-preview AC-1: directories and md/markdown/mdown files (any case) are accepted.
void TestMarkdownFileFilterProxy::acceptsDirectoriesAndMarkdownExtensions()
{
    ExplorerWidget explorer;
    explorer.openFolder(dir_->path());

    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) >= 5, 20000);
    QVERIFY(MarkdownFileFilterProxy::isMarkdownFile(QStringLiteral("README.MD")));
    QVERIFY(MarkdownFileFilterProxy::isMarkdownFile(QStringLiteral("x.markdown")));
    QVERIFY(MarkdownFileFilterProxy::isMarkdownFile(QStringLiteral("x.mdown")));
    QVERIFY(!MarkdownFileFilterProxy::isMarkdownFile(QStringLiteral("x.txt")));
}

// mvp-reader-2-preview AC-1: non-Markdown files are filtered out.
void TestMarkdownFileFilterProxy::rejectsOtherFiles()
{
    ExplorerWidget explorer;
    explorer.openFolder(dir_->path());

    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) >= 5, 20000);
    for (int row = 0; row < explorer.proxyModel()->rowCount(rootIndex(explorer)); ++row) {
        const QString name = nameAt(explorer, row);
        QVERIFY(name != QStringLiteral("note.txt"));
        QVERIFY(name != QStringLiteral("image.png"));
    }
}

// mvp-reader-2-preview AC-1: directories sort before files.
void TestMarkdownFileFilterProxy::sortsDirectoriesFirst()
{
    ExplorerWidget explorer;
    explorer.openFolder(dir_->path());

    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) >= 5, 20000);
    const QModelIndex first =
        explorer.proxyModel()->mapToSource(explorer.proxyModel()->index(0, 0, rootIndex(explorer)));
    QVERIFY(explorer.fileSystemModel()->isDir(first));
    QCOMPARE(explorer.fileSystemModel()->fileName(first), QStringLiteral("sub folder"));
}

// mvp-reader-2-preview AC-1: opening a folder with 5,000 Markdown files does not block.
void TestMarkdownFileFilterProxy::opensLargeFolderWithoutBlocking()
{
    QTemporaryDir large;
    QVERIFY(large.isValid());
    for (int index = 0; index < 5000; ++index) {
        const QString path =
            large.path() + QStringLiteral("/file-%1.md").arg(index, 5, 10, QLatin1Char('0'));
        QVERIFY(trimark::test::writeFile(path, QByteArray("# x\n")));
    }

    ExplorerWidget explorer;
    QElapsedTimer timer;
    timer.start();
    explorer.openFolder(large.path());
    const qint64 elapsed = timer.elapsed();

    QVERIFY2(elapsed < 2000, "openFolder must only set the model root, not scan synchronously");
    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) > 0, 60000);
}

// mvp-reader-2-preview AC-1: a single click opens the file, clicking it again does not.
void TestMarkdownFileFilterProxy::opensOnSingleClick()
{
    ExplorerWidget explorer;
    explorer.show();
    explorer.openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) >= 5, 20000);

    QModelIndex fileIndex;
    for (int row = 0; row < explorer.proxyModel()->rowCount(rootIndex(explorer)); ++row) {
        const QModelIndex candidate = explorer.proxyModel()->index(row, 0, rootIndex(explorer));
        if (candidate.data().toString() == QStringLiteral("a.md")) {
            fileIndex = candidate;
        }
    }
    QVERIFY(fileIndex.isValid());

    QSignalSpy activated(&explorer, &ExplorerWidget::fileActivated);
    QTest::mouseClick(explorer.view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      explorer.view()->visualRect(fileIndex).center());
    QCOMPARE(activated.count(), 1);
    QCOMPARE(activated.at(0).at(0).toString(),
             explorer.fileSystemModel()->filePath(explorer.proxyModel()->mapToSource(fileIndex)));

    // The same path is not announced again.
    QTest::mouseClick(explorer.view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      explorer.view()->visualRect(fileIndex).center());
    QCOMPARE(activated.count(), 1);
}

// mvp-reader-2-preview AC-1: a double click emits fileActivated exactly once.
void TestMarkdownFileFilterProxy::doubleClickEmitsOnce()
{
    ExplorerWidget explorer;
    explorer.show();
    explorer.openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) >= 5, 20000);

    QModelIndex fileIndex;
    for (int row = 0; row < explorer.proxyModel()->rowCount(rootIndex(explorer)); ++row) {
        const QModelIndex candidate = explorer.proxyModel()->index(row, 0, rootIndex(explorer));
        if (candidate.data().toString() == QStringLiteral("c.markdown")) {
            fileIndex = candidate;
        }
    }
    QVERIFY(fileIndex.isValid());

    const QPoint center = explorer.view()->visualRect(fileIndex).center();
    QSignalSpy activated(&explorer, &ExplorerWidget::fileActivated);
    // A real double click starts with a click; the second press/release is the
    // double-click event. The file must be announced exactly once.
    QTest::mouseClick(explorer.view()->viewport(), Qt::LeftButton, Qt::NoModifier, center);
    QTest::mouseDClick(explorer.view()->viewport(), Qt::LeftButton, Qt::NoModifier, center);
    QCoreApplication::processEvents();
    QCOMPARE(activated.count(), 1);
}

// mvp-reader-2-preview AC-1: arrow-key navigation alone never opens a file.
void TestMarkdownFileFilterProxy::arrowNavigationEmitsNothing()
{
    ExplorerWidget explorer;
    explorer.show();
    explorer.openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(explorer.proxyModel()->rowCount(rootIndex(explorer)) >= 5, 20000);

    explorer.view()->setCurrentIndex(explorer.proxyModel()->index(0, 0, rootIndex(explorer)));
    QSignalSpy activated(&explorer, &ExplorerWidget::fileActivated);

    explorer.view()->setFocus();
    QTest::keyClick(explorer.view(), Qt::Key_Down);
    QTest::keyClick(explorer.view(), Qt::Key_Down);
    QTest::keyClick(explorer.view(), Qt::Key_Up);
    QTRY_VERIFY_WITH_TIMEOUT(explorer.view()->currentIndex().isValid(), 5000);
    QCOMPARE(activated.count(), 0);
}

QTEST_MAIN(TestMarkdownFileFilterProxy)
#include "tst_markdownfilefilterproxy.moc"
