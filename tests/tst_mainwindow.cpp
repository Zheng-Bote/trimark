/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_mainwindow.cpp
 * @brief Tests for the MVP wiring of explorer, source and preview.
 */
#include "app/Application.hpp"
#include "ui/MainWindow.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/MarkdownFileFilterProxy.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include "TestFiles.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QWebEngineUrlScheme>

#include <memory>

class TestMainWindow : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void opensFolderAndFiltersMarkdown();
    void selectingFileLoadsSourceAndPreview();

private:
    [[nodiscard]] QModelIndex indexOfFile(const QString& fileName) const;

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
    window->explorer()->view()->setCurrentIndex(QModelIndex());
    QCoreApplication::processEvents();
    window->explorer()->view()->setCurrentIndex(index);

    QTRY_COMPARE(activated.count(), 1);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QTRY_VERIFY_WITH_TIMEOUT(
        window->previewWidget()->contentHtml().contains(QStringLiteral("<h1>Hello</h1>")),
        20000);
    QCOMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());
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
