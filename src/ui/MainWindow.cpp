/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MainWindow.cpp
 * @brief Implementation of the main window: layout, menus, toolbar and close handling.
 */
#include "ui/MainWindow.hpp"

#include "core/DocumentManager.hpp"
#include "core/RenderScheduler.hpp"
#include "core/SettingsManager.hpp"
#include "core/ThemeManager.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "ui/AboutDialog.hpp"
#include "ui/IconProvider.hpp"
#include "ui/LayoutManager.hpp"
#include "ui/PreferencesDialog.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QToolBar>

#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace trimark::ui {

namespace {

/** @brief Platform standard key, with @p fallback where the key is empty. */
[[nodiscard]] QKeySequence standardShortcut(QKeySequence::StandardKey key,
                                            const QKeySequence& fallback)
{
    const QList<QKeySequence> bindings = QKeySequence::keyBindings(key);
    if (!bindings.isEmpty() && !bindings.first().isEmpty()) {
        return bindings.first();
    }
    return fallback;
}

/** @brief Refresh plus Ctrl+R where Refresh is not already Ctrl+R. */
[[nodiscard]] QList<QKeySequence> reloadShortcuts()
{
    QList<QKeySequence> shortcuts = QKeySequence::keyBindings(QKeySequence::Refresh);
    const QKeySequence ctrlR(QStringLiteral("Ctrl+R"));
    if (!shortcuts.contains(ctrlR)) {
        shortcuts.append(ctrlR);
    }
    return shortcuts;
}

} // namespace

MainWindow::MainWindow(core::DocumentManager& documentManager,
                       core::RenderScheduler& renderScheduler,
                       core::ThemeManager& themeManager,
                       core::ExtensionRegistry& extensionRegistry,
                       core::SettingsManager& settingsManager, QWidget* parent)
    : QMainWindow(parent)
    , documentManager_(documentManager)
    , renderScheduler_(renderScheduler)
    , themeManager_(themeManager)
    , extensionRegistry_(extensionRegistry)
    , settingsManager_(settingsManager)
    , explorer_(nullptr)
    , sourceEditor_(nullptr)
    , previewWidget_(nullptr)
    , splitter_(nullptr)
    , layoutManager_(nullptr)
    , layoutActionGroup_(new QActionGroup(this))
    , openFolderAction_(nullptr)
    , reloadAction_(nullptr)
    , exitAction_(nullptr)
    , explorerOnlyAction_(nullptr)
    , previewOnlyAction_(nullptr)
    , sourceOnlyAction_(nullptr)
    , twoPanelAction_(nullptr)
    , threePanelAction_(nullptr)
    , swapAction_(nullptr)
    , resetLayoutAction_(nullptr)
    , preferencesAction_(nullptr)
    , aboutAction_(nullptr)
    , extensionsMenu_(nullptr)
{
    createPanels();
    createActions();
    createMenus();
    createToolBar();
    createExtensionMenu();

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
                updateDocumentActions();
                statusBar()->showMessage(message, 5000);
            });
    connect(&renderScheduler_, &core::RenderScheduler::rendered, this,
            &MainWindow::handleRendered);
    connect(&themeManager_, &core::ThemeManager::themeChanged, this,
            [this](core::Theme theme) { previewWidget_->applyTheme(theme); });

    // The default layout is applied without persisting it: Application restores
    // the stored layout after the window exists and stores it back then.
    layoutManager_->apply(core::defaultLayout());
    updateLayoutActions();
    updateDocumentActions();

    resize(1200, 800);
    setWindowTitle(tr("TriMark"));
}

MainWindow::~MainWindow() = default;

void MainWindow::createPanels()
{
    explorer_ = new widgets::ExplorerWidget(this);
    sourceEditor_ = new widgets::SourceEditorWidget(this);
    previewWidget_ = new widgets::PreviewWidget(this);

    splitter_ = new QSplitter(Qt::Horizontal, this);
    splitter_->setChildrenCollapsible(false);
    setCentralWidget(splitter_);

    layoutManager_ = new LayoutManager(
        splitter_, std::array<QWidget*, 3>{explorer_, previewWidget_, sourceEditor_}, this);
}

void MainWindow::createActions()
{
    openFolderAction_ = new QAction(IconProvider::icon(IconId::OpenFolder), tr("&Open Folder…"),
                                    this);
    openFolderAction_->setObjectName(QStringLiteral("actionOpenFolder"));
    openFolderAction_->setShortcut(
        standardShortcut(QKeySequence::Open, QKeySequence(QStringLiteral("Ctrl+O"))));
    connect(openFolderAction_, &QAction::triggered, this, &MainWindow::chooseFolder);

    reloadAction_ = new QAction(IconProvider::icon(IconId::Reload), tr("&Reload"), this);
    reloadAction_->setObjectName(QStringLiteral("actionReload"));
    reloadAction_->setShortcuts(reloadShortcuts());
    connect(reloadAction_, &QAction::triggered, this, &MainWindow::reloadCurrentDocument);

    exitAction_ = new QAction(tr("E&xit"), this);
    exitAction_->setObjectName(QStringLiteral("actionExit"));
    exitAction_->setMenuRole(QAction::QuitRole);
    exitAction_->setShortcut(
        standardShortcut(QKeySequence::Quit, QKeySequence(QStringLiteral("Ctrl+Q"))));
    connect(exitAction_, &QAction::triggered, this, &QWidget::close);

    const auto makeModeAction = [this](core::LayoutMode mode, IconId icon, const QString& text,
                                       const QString& objectName,
                                       const QKeySequence& shortcut) {
        auto* action = new QAction(IconProvider::icon(icon), text, this);
        action->setObjectName(objectName);
        action->setCheckable(true);
        action->setShortcut(shortcut);
        connect(action, &QAction::triggered, this, [this, mode] { setLayoutMode(mode); });
        layoutActionGroup_->addAction(action);
        return action;
    };

    explorerOnlyAction_ = makeModeAction(core::LayoutMode::ExplorerOnly, IconId::ExplorerOnly,
                                         tr("&Explorer only"), QStringLiteral("actionExplorerOnly"),
                                         QKeySequence(QStringLiteral("Ctrl+1")));
    previewOnlyAction_ = makeModeAction(core::LayoutMode::PreviewOnly, IconId::PreviewOnly,
                                        tr("&Preview only"), QStringLiteral("actionPreviewOnly"),
                                        QKeySequence(QStringLiteral("Ctrl+2")));
    sourceOnlyAction_ = makeModeAction(core::LayoutMode::SourceOnly, IconId::SourceOnly,
                                       tr("&Source only"), QStringLiteral("actionSourceOnly"),
                                       QKeySequence(QStringLiteral("Ctrl+3")));
    twoPanelAction_ = makeModeAction(core::LayoutMode::PreviewSource, IconId::TwoPanel,
                                     tr("&Two Panel"), QStringLiteral("actionTwoPanel"),
                                     QKeySequence(QStringLiteral("Ctrl+4")));
    threePanelAction_ = makeModeAction(core::LayoutMode::All, IconId::ThreePanel,
                                       tr("T&hree Panel"), QStringLiteral("actionThreePanel"),
                                       QKeySequence(QStringLiteral("Ctrl+5")));

    swapAction_ = new QAction(IconProvider::icon(IconId::Swap), tr("&Swap Preview and Source"),
                              this);
    swapAction_->setObjectName(QStringLiteral("actionSwap"));
    swapAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+6")));
    connect(swapAction_, &QAction::triggered, this, &MainWindow::swapPanels);

    resetLayoutAction_ = new QAction(tr("&Reset Layout"), this);
    resetLayoutAction_->setObjectName(QStringLiteral("actionResetLayout"));
    connect(resetLayoutAction_, &QAction::triggered, this, &MainWindow::resetLayout);

    preferencesAction_ = new QAction(IconProvider::icon(IconId::Settings), tr("&Preferences…"),
                                     this);
    preferencesAction_->setObjectName(QStringLiteral("actionPreferences"));
    preferencesAction_->setMenuRole(QAction::PreferencesRole);
    preferencesAction_->setShortcut(standardShortcut(QKeySequence::Preferences,
                                                     QKeySequence(QStringLiteral("Ctrl+,"))));
    connect(preferencesAction_, &QAction::triggered, this, &MainWindow::showPreferences);

    aboutAction_ = new QAction(tr("&About TriMark"), this);
    aboutAction_->setObjectName(QStringLiteral("actionAbout"));
    aboutAction_->setMenuRole(QAction::AboutRole);
    connect(aboutAction_, &QAction::triggered, this, [this] {
        AboutDialog dialog(this);
        dialog.exec();
    });
}

void MainWindow::createMenus()
{
    QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
    fileMenu->setObjectName(QStringLiteral("menuFile"));
    fileMenu->addAction(openFolderAction_);
    fileMenu->addAction(reloadAction_);
    fileMenu->addSeparator();
    fileMenu->addAction(exitAction_);

    QMenu* viewMenu = menuBar()->addMenu(tr("&View"));
    viewMenu->setObjectName(QStringLiteral("menuView"));
    auto* singlePanelMenu = new QMenu(tr("&Single Panel"), viewMenu);
    singlePanelMenu->setObjectName(QStringLiteral("menuSinglePanel"));
    singlePanelMenu->addAction(explorerOnlyAction_);
    singlePanelMenu->addAction(previewOnlyAction_);
    singlePanelMenu->addAction(sourceOnlyAction_);
    viewMenu->addMenu(singlePanelMenu);
    viewMenu->addAction(twoPanelAction_);
    viewMenu->addAction(threePanelAction_);
    viewMenu->addSeparator();
    viewMenu->addAction(swapAction_);
    viewMenu->addAction(resetLayoutAction_);

    QMenu* settingsMenu = menuBar()->addMenu(tr("&Settings"));
    settingsMenu->setObjectName(QStringLiteral("menuSettings"));
    settingsMenu->addAction(preferencesAction_);

    QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
    helpMenu->setObjectName(QStringLiteral("menuHelp"));
    helpMenu->addAction(aboutAction_);
}

void MainWindow::createToolBar()
{
    QToolBar* toolBar = addToolBar(tr("Main"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);

    toolBar->addAction(openFolderAction_);
    toolBar->addSeparator();
    toolBar->addAction(explorerOnlyAction_);
    toolBar->addAction(previewOnlyAction_);
    toolBar->addAction(sourceOnlyAction_);
    toolBar->addAction(twoPanelAction_);
    toolBar->addAction(threePanelAction_);
    toolBar->addAction(swapAction_);
    toolBar->addSeparator();
    toolBar->addAction(reloadAction_);
    toolBar->addSeparator();
    toolBar->addAction(preferencesAction_);
}

void MainWindow::createExtensionMenu()
{
    const std::vector<ext::Command> commands = extensionRegistry_.commands();
    if (commands.empty()) {
        return;
    }

    extensionsMenu_ = menuBar()->addMenu(tr("E&xtensions"));
    extensionsMenu_->setObjectName(QStringLiteral("menuExtensions"));
    for (const ext::Command& command : commands) {
        QAction* action = extensionsMenu_->addAction(command.text);
        action->setObjectName(QStringLiteral("extensionAction_") + command.id);
        if (const std::optional<IconId> icon = IconProvider::iconIdFromName(command.iconName);
            icon.has_value()) {
            action->setIcon(IconProvider::icon(*icon));
        }
        if (!command.shortcut.isEmpty()) {
            action->setShortcut(command.shortcut);
        }
        const std::function<void()> trigger = command.trigger;
        if (trigger) {
            connect(action, &QAction::triggered, this, [trigger] { trigger(); });
        }
    }
}

void MainWindow::applyLayout(const core::LayoutState& state)
{
    layoutManager_->apply(state);
    updateLayoutActions();
    settingsManager_.setLayout(layoutManager_->state());
}

core::LayoutState MainWindow::layoutState() const
{
    return layoutManager_->state();
}

QSplitter* MainWindow::splitter() const noexcept
{
    return splitter_;
}

LayoutManager* MainWindow::layoutManager() const noexcept
{
    return layoutManager_;
}

void MainWindow::setLayoutMode(core::LayoutMode mode)
{
    applyLayout(core::withMode(layoutManager_->state(), mode));
}

void MainWindow::swapPanels()
{
    applyLayout(core::swapPreviewSource(layoutManager_->state()));
}

void MainWindow::resetLayout()
{
    applyLayout(core::defaultLayout());
}

void MainWindow::updateLayoutActions()
{
    QAction* action = actionForMode(layoutManager_->state().mode);
    if (action == nullptr) {
        return;
    }
    const QSignalBlocker blocker(action);
    action->setChecked(true);
}

QAction* MainWindow::actionForMode(core::LayoutMode mode) const
{
    switch (mode) {
    case core::LayoutMode::ExplorerOnly:
        return explorerOnlyAction_;
    case core::LayoutMode::PreviewOnly:
        return previewOnlyAction_;
    case core::LayoutMode::SourceOnly:
        return sourceOnlyAction_;
    case core::LayoutMode::PreviewSource:
        return twoPanelAction_;
    case core::LayoutMode::All:
        return threePanelAction_;
    }
    return nullptr;
}

void MainWindow::setConfirmationHandler(ConfirmationHandler handler)
{
    confirmationHandler_ = std::move(handler);
}

bool MainWindow::confirmDiscardIfDirty(const QString& question, const QString& confirmLabel)
{
    if (!documentManager_.isDirty()) {
        return true;
    }
    if (confirmationHandler_) {
        return confirmationHandler_(question, confirmLabel);
    }

    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(tr("Unsaved changes"));
    box.setText(question);
    QPushButton* confirmButton = box.addButton(confirmLabel, QMessageBox::DestructiveRole);
    QPushButton* cancelButton = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancelButton);
    box.exec();
    return box.clickedButton() == confirmButton;
}

void MainWindow::reloadCurrentDocument()
{
    const QString path = documentManager_.currentPath();
    if (path.isEmpty()) {
        return;
    }
    if (!confirmDiscardIfDirty(tr("Discard unsaved changes and reload?"), tr("Reload"))) {
        return;
    }
    documentManager_.open(path);
}

void MainWindow::persistSession()
{
    settingsManager_.setWindowGeometry(saveGeometry());
    settingsManager_.setWindowMaximized(isMaximized());
    settingsManager_.setLayout(layoutManager_->state());
    settingsManager_.setLastFolder(rootPath_);
    settingsManager_.sync();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (!confirmDiscardIfDirty(tr("Discard unsaved changes and quit?"), tr("Quit"))) {
        event->ignore();
        return;
    }
    persistSession();
    QMainWindow::closeEvent(event);
}

PreferencesDialog* MainWindow::createPreferencesDialog()
{
    auto* dialog =
        new PreferencesDialog(layoutState(), themeManager_.preference(),
                              settingsManager_.autoSaveDelayMs(), renderScheduler_.debounceInterval(),
                              this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    // Escape/reject hides the dialog without a close event, so WA_DeleteOnClose
    // alone would leak one instance per cancelled Preferences.
    connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);

    connect(dialog, &PreferencesDialog::panelOrderChanged, this,
            [this](const QStringList& names) {
                const std::optional<std::array<core::PanelId, 3>> order =
                    core::orderFromStrings(names);
                if (!order.has_value()) {
                    return;
                }
                core::LayoutState state = layoutManager_->state();
                state.order = *order;
                applyLayout(state);
            });
    connect(dialog, &PreferencesDialog::themePreferenceChanged, this,
            [this](core::ThemePreference preference) {
                themeManager_.setPreference(preference);
                settingsManager_.setThemePreference(preference);
            });
    connect(dialog, &PreferencesDialog::autoSaveDelayChanged, this,
            [this](int milliseconds) { settingsManager_.setAutoSaveDelayMs(milliseconds); });
    connect(dialog, &PreferencesDialog::previewDebounceChanged, this,
            [this](int milliseconds) {
                renderScheduler_.setDebounceInterval(milliseconds);
                settingsManager_.setPreviewDebounceMs(milliseconds);
            });
    return dialog;
}

void MainWindow::showPreferences()
{
    PreferencesDialog* dialog = createPreferencesDialog();
    dialog->exec();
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

QMenu* MainWindow::extensionsMenu() const noexcept
{
    return extensionsMenu_;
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
    settingsManager_.setLastFolder(rootPath_);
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

void MainWindow::updateDocumentActions()
{
    if (reloadAction_ != nullptr) {
        reloadAction_->setEnabled(!documentManager_.currentPath().isEmpty());
    }
}

void MainWindow::handleDocumentLoaded(const core::Document& document)
{
    sourceEditor_->setText(document.text);
    sourceEditor_->setReadOnly(document.readOnly);
    explorer_->setActivePath(document.path);
    updateDocumentActions();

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
