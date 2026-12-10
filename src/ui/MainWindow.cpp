/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MainWindow.cpp
 * @brief Implementation of the minimal MVP main window.
 */
#include "ui/MainWindow.hpp"

#include "core/DocumentManager.hpp"
#include "core/RenderScheduler.hpp"
#include "core/ThemeManager.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QSplitter>
#include <QStatusBar>

namespace trimark::ui {

MainWindow::MainWindow(core::DocumentManager& documentManager,
                       core::RenderScheduler& renderScheduler,
                       core::ThemeManager& themeManager,
                       core::ExtensionRegistry& extensionRegistry,
                       QWidget* parent)
    : QMainWindow(parent)
    , documentManager_(documentManager)
    , renderScheduler_(renderScheduler)
    , themeManager_(themeManager)
    , extensionRegistry_(extensionRegistry)
    , explorer_(new widgets::ExplorerWidget(this))
    , sourceEditor_(new widgets::SourceEditorWidget(this))
    , previewWidget_(new widgets::PreviewWidget(this))
    , splitter_(new QSplitter(Qt::Horizontal, this))
{
    splitter_->addWidget(explorer_);
    splitter_->addWidget(previewWidget_);
    splitter_->addWidget(sourceEditor_);
    splitter_->setChildrenCollapsible(false);
    splitter_->setStretchFactor(0, 1);
    splitter_->setStretchFactor(1, 2);
    splitter_->setStretchFactor(2, 2);
    setCentralWidget(splitter_);

    createMenus();

    previewWidget_->setAssetProviders(extensionRegistry_.assetProviders());
    previewWidget_->applyTheme(themeManager_.theme());

    connect(explorer_, &widgets::ExplorerWidget::fileActivated, this, &MainWindow::openFile);
    connect(sourceEditor_, &widgets::SourceEditorWidget::textEdited, this,
            &MainWindow::handleTextEdited);
    connect(previewWidget_, &widgets::PreviewWidget::openFileRequested, this,
            &MainWindow::openFile);
    connect(&documentManager_, &core::DocumentManager::documentLoaded, this,
            &MainWindow::handleDocumentLoaded);
    connect(&documentManager_, &core::DocumentManager::loadFailed, this,
            [this](const QString& message) {
                // A failed load keeps the previous document (or none) current;
                // the explorer mirrors that so clicking the file again retries.
                explorer_->setActivePath(documentManager_.currentPath());
                statusBar()->showMessage(message, 5000);
            });
    connect(&renderScheduler_, &core::RenderScheduler::rendered, this,
            &MainWindow::handleRendered);
    connect(&themeManager_, &core::ThemeManager::themeChanged, this,
            [this](core::Theme theme) { previewWidget_->applyTheme(theme); });

    resize(1200, 800);
    setWindowTitle(tr("TriMark"));
}

MainWindow::~MainWindow() = default;

void MainWindow::openFolder(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isDir()) {
        statusBar()->showMessage(tr("Not a folder: %1").arg(path), 5000);
        return;
    }

    rootPath_ = info.absoluteFilePath();
    explorer_->openFolder(rootPath_);
    previewWidget_->setRootPath(rootPath_);
    setWindowTitle(tr("%1 — TriMark").arg(info.fileName()));
}

void MainWindow::openFile(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        return;
    }

    // Reopening the current document would discard unsaved edits; reloading is
    // an explicit action, never a side effect of selecting the open file again.
    const QString current = documentManager_.currentPath();
    if (!current.isEmpty()) {
        const QFileInfo currentInfo(current);
        const QString currentCanonical = currentInfo.canonicalFilePath();
        const QString requestedCanonical = info.canonicalFilePath();
        if (currentInfo.absoluteFilePath() == info.absoluteFilePath()
            || (!currentCanonical.isEmpty() && currentCanonical == requestedCanonical)) {
            return;
        }
    }

    if (rootPath_.isEmpty()) {
        rootPath_ = info.absolutePath();
        previewWidget_->setRootPath(rootPath_);
    }
    documentManager_.open(info.absoluteFilePath());
}

widgets::ExplorerWidget* MainWindow::explorer() const noexcept
{
    return explorer_;
}

widgets::SourceEditorWidget* MainWindow::sourceEditor() const noexcept
{
    return sourceEditor_;
}

widgets::PreviewWidget* MainWindow::previewWidget() const noexcept
{
    return previewWidget_;
}

QString MainWindow::rootPath() const
{
    return rootPath_;
}

void MainWindow::chooseFolder()
{
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Open Folder"));
    if (!folder.isEmpty()) {
        openFolder(folder);
    }
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));

    QAction* openFolderAction = fileMenu->addAction(tr("&Open Folder…"), this,
                                                    &MainWindow::chooseFolder);
    openFolderAction->setShortcut(QKeySequence::Open);

    fileMenu->addSeparator();

    QAction* quitAction = fileMenu->addAction(tr("&Quit"), qApp, &QApplication::quit);
    quitAction->setShortcut(QKeySequence::Quit);
}

void MainWindow::handleDocumentLoaded(const core::Document& document)
{
    sourceEditor_->setText(document.text);
    sourceEditor_->setReadOnly(document.readOnly);
    explorer_->setActivePath(document.path);

    if (rootPath_.isEmpty()) {
        rootPath_ = QFileInfo(document.path).absolutePath();
        previewWidget_->setRootPath(rootPath_);
    }

    renderScheduler_.requestRender(document.text, document.path, rootPath_, true);
    statusBar()->showMessage(tr("Loaded %1").arg(QFileInfo(document.path).fileName()), 3000);
}

void MainWindow::handleRendered(const core::RenderResult& result)
{
    previewWidget_->setContent(result);
}

void MainWindow::handleTextEdited(const QString& text)
{
    documentManager_.setText(text);
    renderScheduler_.requestRender(text, documentManager_.currentPath(), rootPath_);
}

} // namespace trimark::ui
