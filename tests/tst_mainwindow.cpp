/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_mainwindow.cpp
 * @brief Tests for the MVP wiring of explorer, source and preview.
 */
#include "app/Application.hpp"
#include "core/DocumentManager.hpp"
#include "ui/MainWindow.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/MarkdownFileFilterProxy.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include "TestFiles.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QModelIndex>
#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QStatusBar>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTreeView>
#include <QWebEngineUrlScheme>

#include <memory>

class TestMainWindow : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void opensFolderAndFiltersMarkdown();
    void selectingFileLoadsSourceAndPreview();
    void reselectingOpenFileKeepsUnsavedEdits();
    void reopeningFileAfterPreviewLinkLoadsItAgain();
    void failedLoadRetriesOnSameFile();

private:
    [[nodiscard]] QModelIndex indexOfFile(const QString& fileName) const;
    void clickFile(const QString& fileName);

    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<trimark::app::Application> application_;
    QString markdown_;
};

void TestMainWindow::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    const QString root = dir_->path();
    QVERIFY(QDir().mkpath(root + QStringLiteral("/chapter")));
    markdown_ = root + QStringLiteral("/note.md");
    QVERIFY(trimark::test::writeFile(markdown_,
                                     QByteArray("# Hello\n\nWorld\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/a.md"),
                                     QByteArray("# A\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/b.md"),
                                     QByteArray("# B\n")));
    QVERIFY(trimark::test::writeFile(root + QStringLiteral("/ignore.txt"),
                                     QByteArray("text\n")));

    application_ = std::make_unique<trimark::app::Application>();
    QVERIFY(application_->mainWindow() != nullptr);
    application_->show();
}

void TestMainWindow::cleanup()
{
    application_.reset();
    dir_.reset();
}

QModelIndex TestMainWindow::indexOfFile(const QString& fileName) const
{
    trimark::widgets::ExplorerWidget* explorer = application_->mainWindow()->explorer();
    const QModelIndex root = explorer->view()->rootIndex();
    for (int row = 0; row < explorer->proxyModel()->rowCount(root); ++row) {
        const QModelIndex index = explorer->proxyModel()->index(row, 0, root);
        const QString name = index.data().toString();
        if (name == fileName) {
            return index;
        }
    }
    return {};
}

void TestMainWindow::clickFile(const QString& fileName)
{
    trimark::widgets::ExplorerWidget* explorer = application_->mainWindow()->explorer();
    const QModelIndex index = indexOfFile(fileName);
    QVERIFY(index.isValid());
    const QRect rect = explorer->view()->visualRect(index);
    QVERIFY(rect.isValid());
    QTest::mouseClick(explorer->view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      rect.center());
}

// mvp-reader-2-preview AC-1: Open Folder shows sub-directories and Markdown files only.
void TestMainWindow::opensFolderAndFiltersMarkdown()
{
    trimark::app::Application& application = *application_;
    trimark::ui::MainWindow* window = application.mainWindow();

    window->openFolder(dir_->path());

    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    QVERIFY(indexOfFile(QStringLiteral("chapter")).isValid());
    QVERIFY(!indexOfFile(QStringLiteral("ignore.txt")).isValid());
}

// mvp-reader-2-preview AC-2: selecting a Markdown file loads the source and renders the preview.
void TestMainWindow::selectingFileLoadsSourceAndPreview()
{
    trimark::app::Application& application = *application_;
    trimark::ui::MainWindow* window = application.mainWindow();

    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(
        window->explorer()->proxyModel()->rowCount(window->explorer()->view()->rootIndex()) >= 2,
        20000);
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

    const QModelIndex index = indexOfFile(QStringLiteral("note.md"));
    QSignalSpy activated(window->explorer(), &trimark::widgets::ExplorerWidget::fileActivated);
    const QRect rect = window->explorer()->view()->visualRect(index);
    QVERIFY(rect.isValid());
    QTest::mouseClick(window->explorer()->view()->viewport(), Qt::LeftButton, Qt::NoModifier,
                      rect.center());

    QTRY_COMPARE(activated.count(), 1);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QTRY_VERIFY_WITH_TIMEOUT(
        window->previewWidget()->contentHtml().contains(QStringLiteral("<h1>Hello</h1>")),
        20000);
    QCOMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());
}

// mvp-reader-2-preview AC-2: re-selecting the open file does not discard unsaved edits.
void TestMainWindow::reselectingOpenFileKeepsUnsavedEdits()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

    const QModelIndex index = indexOfFile(QStringLiteral("note.md"));
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\nunsaved"));
    const QString edited = window->sourceEditor()->text();
    QVERIFY(edited.endsWith(QStringLiteral("unsaved")));

    // Neither a direct open nor an explorer activation reloads the open file.
    QSignalSpy loaded(&application_->documentManager(),
                      &trimark::core::DocumentManager::documentLoaded);
    window->openFile(markdown_);
    Q_EMIT window->explorer()->view()->activated(index);
    QCoreApplication::processEvents();
    QCOMPARE(loaded.count(), 0);
    QCOMPARE(window->sourceEditor()->text(), edited);
}

// mvp-reader-2-preview AC-2: after a preview link, the explorer still opens the previous file.
void TestMainWindow::reopeningFileAfterPreviewLinkLoadsItAgain()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("a.md")).isValid(), 20000);

    clickFile(QStringLiteral("a.md"));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));

    // A preview link goes through MainWindow::openFile, not through the explorer.
    window->openFile(dir_->path() + QStringLiteral("/b.md"));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));

    // Clicking a.md again must announce it even though that path was opened before.
    QSignalSpy activated(window->explorer(), &trimark::widgets::ExplorerWidget::fileActivated);
    clickFile(QStringLiteral("a.md"));
    QTRY_COMPARE(activated.count(), 1);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
}

// mvp-reader-2-preview AC-2: a failed load does not block retrying the same file.
void TestMainWindow::failedLoadRetriesOnSameFile()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    const QString locked = dir_->path() + QStringLiteral("/locked.md");
    QVERIFY(trimark::test::writeFile(locked, QByteArray("# locked\n")));

    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("locked.md")).isValid(), 20000);

    QVERIFY(QFile::setPermissions(locked, QFileDevice::Permissions()));
    QFile probe(locked);
    if (probe.open(QIODevice::ReadOnly)) {
        probe.close();
        QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QSKIP("cannot make the fixture unreadable on this platform");
    }

    QSignalSpy activated(window->explorer(), &trimark::widgets::ExplorerWidget::fileActivated);
    clickFile(QStringLiteral("locked.md"));
    QTRY_COMPARE(activated.count(), 1);

    // loadFailed resets the explorer's active path to the document that is
    // still open (none here), so clicking the same file retries the load.
    QTRY_VERIFY_WITH_TIMEOUT(
        window->statusBar()->currentMessage().contains(QStringLiteral("locked.md")), 10000);
    clickFile(QStringLiteral("locked.md"));
    QTRY_COMPARE(activated.count(), 2);

    QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}

int main(int argc, char* argv[])
{
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);

    QApplication app(argc, argv);
    TestMainWindow test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_mainwindow.moc"
