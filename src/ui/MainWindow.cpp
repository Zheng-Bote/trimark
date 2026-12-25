/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MainWindow.cpp
 * @brief Implementation of the main window: menus, saving, drops and close handling.
 */
#include "ui/MainWindow.hpp"

#include "core/AutoSaveController.hpp"
#include "core/BuildInfo.hpp"
#include "core/ColourScheme.hpp"
#include "core/DocumentManager.hpp"
#include "core/FileCreation.hpp"
#include "core/FileTrash.hpp"
#include "core/PathGuard.hpp"
#include "core/UpdateInfo.hpp"
#include "core/RenderScheduler.hpp"
#include "core/SettingsManager.hpp"
#include "core/ThemeManager.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "ui/AboutDialog.hpp"
#include "ui/ApplicationAppearance.hpp"
#include "ui/IconProvider.hpp"
#include "ui/LayoutManager.hpp"
#include "ui/PreferencesDialog.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/OutlineWidget.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SidePanelWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QStyleHints>
#include <QToolBar>
#include <QToolButton>

#include <array>
#include <filesystem>
#include <optional>
#include <system_error>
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

/** @brief The Markdown suffixes that Save As accepts without appending .md. */
[[nodiscard]] bool hasMarkdownSuffix(const QString& path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QStringLiteral("md") || suffix == QStringLiteral("markdown")
           || suffix == QStringLiteral("mdown");
}

/** @brief Appends .md to a Save As target that lacks a Markdown suffix. */
[[nodiscard]] QString withMarkdownSuffix(QString path)
{
    if (path.isEmpty() || hasMarkdownSuffix(path)) {
        return path;
    }
    return path + QStringLiteral(".md");
}

/** @brief True when the two paths name the same file. */
[[nodiscard]] bool samePath(const QString& first, const QString& second)
{
    if (first.isEmpty() || second.isEmpty()) {
        return false;
    }
    const QFileInfo firstInfo(first);
    const QFileInfo secondInfo(second);
    if (firstInfo.absoluteFilePath() == secondInfo.absoluteFilePath()) {
        return true;
    }
    const QString firstCanonical = firstInfo.canonicalFilePath();
    const QString secondCanonical = secondInfo.canonicalFilePath();
    if (firstCanonical.isEmpty() || secondCanonical.isEmpty()) {
        return false;
    }
    if (firstCanonical == secondCanonical) {
        return true;
    }
    // On Windows the canonical path keeps the case it was asked with. Paths that
    // differ only in case are the same file when the file system says so; on a
    // case-sensitive volume they are two files.
    if (firstCanonical.compare(secondCanonical, Qt::CaseInsensitive) != 0) {
        return false;
    }
    std::error_code error;
    return std::filesystem::equivalent(QFileInfo(firstCanonical).filesystemFilePath(),
                                       QFileInfo(secondCanonical).filesystemFilePath(), error)
           && !error;
}

/**
 * @brief The path of the entry itself, with only its folder canonicalised.
 *
 * A symlink keeps its own name: the final component is never resolved to the
 * target, matching core::moveFileToTrash, which moves the link itself.
 */
[[nodiscard]] QString entryPath(const QString& path)
{
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo info(path);
    const QString folder = QFileInfo(info.absolutePath()).canonicalFilePath();
    if (folder.isEmpty()) {
        return {}; // like core::moveFileToTrash: a vanished folder is refused
    }
    return QDir::cleanPath(folder + QLatin1Char('/') + info.fileName());
}

/**
 * @brief True when the two paths name the same directory entry.
 *
 * A symlink is never resolved: a link and its target are different entries.
 * Two paths without a link at the end are compared like samePath, so a
 * spelling that differs only in case on a case-insensitive volume still names
 * the same file.
 */
[[nodiscard]] bool sameEntry(const QString& first, const QString& second)
{
    const QString firstEntry = entryPath(first);
    if (firstEntry.isEmpty() || second.isEmpty()) {
        return false;
    }
    if (firstEntry == entryPath(second)) {
        return true;
    }
    return !QFileInfo(first).isSymLink() && !QFileInfo(second).isSymLink()
           && samePath(first, second);
}

/** @brief True when the entry @p path itself (not a link target) lies inside @p root. */
[[nodiscard]] bool entryInsideRoot(const QString& root, const QString& path)
{
    if (root.isEmpty() || path.isEmpty()) {
        return false;
    }
    const QString rootCanonical = QFileInfo(root).canonicalFilePath();
    const QDir directory(rootCanonical.isEmpty() ? QFileInfo(root).absoluteFilePath()
                                                 : rootCanonical);
    const QString relative = directory.relativeFilePath(entryPath(path));
    return !relative.isEmpty() && QDir::isRelativePath(relative)
           && relative != QStringLiteral("..") && !relative.startsWith(QStringLiteral("../"));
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
    , sidePanel_(nullptr)
    , sourceEditor_(nullptr)
    , previewWidget_(nullptr)
    , splitter_(nullptr)
    , layoutManager_(nullptr)
    , autoSaveController_(nullptr)
    , layoutActionGroup_(new QActionGroup(this))
    , sidePanelActionGroup_(new QActionGroup(this))
    , newFileAction_(nullptr)
    , openFolderAction_(nullptr)
    , saveAction_(nullptr)
    , saveAsAction_(nullptr)
    , reloadAction_(nullptr)
    , exitAction_(nullptr)
    , explorerOnlyAction_(nullptr)
    , previewOnlyAction_(nullptr)
    , sourceOnlyAction_(nullptr)
    , twoPanelAction_(nullptr)
    , threePanelAction_(nullptr)
    , swapAction_(nullptr)
    , resetLayoutAction_(nullptr)
    , actionShowFiles_(nullptr)
    , actionShowContents_(nullptr)
    , preferencesAction_(nullptr)
    , aboutAction_(nullptr)
    , extensionsMenu_(nullptr)
    , versionLabel_(nullptr)
    , updateButton_(nullptr)
{
    // The whole application follows the stored theme preference before the
    // panels exist, so they inherit the final palette and no restart is needed.
    applyAppearanceScheme(themeManager_.preference());
    // A platform that ignores the request reports the operating system scheme,
    // so a later system switch must be detected and turned into a fallback (or
    // removed again). The panel widgets exist before any such change arrives.
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
            &MainWindow::reapplyForcedColourScheme);
    createPanels();
    createActions();
    createMenus();
    createToolBar();
    createExtensionMenu();
    createStatusBar();

    autoSaveController_ = new core::AutoSaveController(documentManager_, this);
    autoSaveController_->setInterval(settingsManager_.autoSaveDelayMs());
    // Tests replace the function; the application always moves to the system
    // trash and never deletes a file permanently.
    trashFunction_ = [](const QString& root, const QString& path) {
        return core::moveFileToTrash(root, path);
    };
    urlOpener_ = [](const QUrl& url) { QDesktopServices::openUrl(url); };

    previewWidget_->setAssetProviders(extensionRegistry_.assetProviders());
    previewWidget_->applyTheme(themeManager_.theme());
    previewWidget_->setFontSize(settingsManager_.previewFontSize());
    previewWidget_->setShowFrontmatter(settingsManager_.frontmatterDisplay()
                                       == core::FrontmatterDisplay::Collapsed);
    previewWidget_->setCustomColours(
        settingsManager_.customColours(core::ColourTarget::Preview));
    sourceEditor_->setCustomColours(settingsManager_.customColours(core::ColourTarget::Editor));
    sourceEditor_->setFontSize(settingsManager_.editorFontSize());

    connect(explorer_, &widgets::ExplorerWidget::fileActivated, this,
            [this](const QString& path) { requestOpenFile(path, false); });
    connect(explorer_, &widgets::ExplorerWidget::newFileRequested, this,
            &MainWindow::createNewMarkdownFileIn);
    connect(explorer_, &widgets::ExplorerWidget::trashRequested, this,
            &MainWindow::moveFileToTrash);
    connect(sourceEditor_, &widgets::SourceEditorWidget::textEdited, this,
            &MainWindow::handleTextEdited);
    connect(sourceEditor_, &widgets::SourceEditorWidget::urlsDropped, this,
            &MainWindow::dropUrls);
    connect(previewWidget_, &widgets::PreviewWidget::openFileRequested, this,
            [this](const QString& path) { requestOpenFile(path, false); });
    connect(previewWidget_, &widgets::PreviewWidget::urlsDropped, this,
            &MainWindow::dropUrls);
    connect(&documentManager_, &core::DocumentManager::documentLoaded, this,
            &MainWindow::handleDocumentLoaded);
    connect(&documentManager_, &core::DocumentManager::loadFailed, this,
            [this](const QString& message) {
                // A failed load keeps the previous document (or none) current;
                // the explorer mirrors that so clicking the file again retries.
                sourceEditor_->setReadOnly(documentManager_.current().readOnly);
                explorer_->setActivePath(documentManager_.currentPath());
                updateDocumentActions();
                updateWindowTitle();
                statusBar()->showMessage(message, 5000);
            });
    connect(&documentManager_, &core::DocumentManager::dirtyChanged, this,
            [this](bool) {
                updateDocumentActions();
                updateWindowTitle();
            });
    connect(&documentManager_, &core::DocumentManager::saved, this, &MainWindow::handleSaved);
    connect(&documentManager_, &core::DocumentManager::saveConflict, this,
            &MainWindow::handleSaveConflict);
    connect(&documentManager_, &core::DocumentManager::saveFailed, this,
            &MainWindow::handleSaveFailed);
    connect(&documentManager_, &core::DocumentManager::externalChange, this,
            &MainWindow::handleExternalChange);
    connect(&documentManager_, &core::DocumentManager::fileRemoved, this,
            &MainWindow::handleFileRemoved);
    connect(&renderScheduler_, &core::RenderScheduler::rendered, this,
            &MainWindow::handleRendered);
    connect(&themeManager_, &core::ThemeManager::themeChanged, this,
            [this](core::Theme theme) { previewWidget_->applyTheme(theme); });

    // The stored tab is restored before the first render; the outline starts
    // with the "No document open" placeholder.
    sidePanel_->setCurrentTab(settingsManager_.sidePanelTab());
    updateSidePanelActions();
    connect(sidePanel_, &widgets::SidePanelWidget::currentTabChanged, this,
            [this](core::SidePanelTab tab) {
                settingsManager_.setSidePanelTab(tab);
                updateSidePanelActions();
            });
    connect(sidePanel_->outlineWidget(), &widgets::OutlineWidget::headingActivated, this,
            [this](const core::OutlineEntry& entry) {
                previewWidget_->scrollToAnchor(entry.anchor);
                sourceEditor_->revealLine(entry.line);
            });

    // The default layout is applied without persisting it: Application restores
    // the stored layout after the window exists and stores it back then.
    layoutManager_->apply(core::defaultLayout());
    updateLayoutActions();
    updateRootActions();
    // The state before the first file is opened is the state after the open
    // document was closed: empty panels and no file actions.
    showNoDocumentState();

    setAcceptDrops(true);
    resize(1200, 800);
}

MainWindow::~MainWindow() = default;


void MainWindow::createPanels()
{
    explorer_ = new widgets::ExplorerWidget(this);
    sidePanel_ = new widgets::SidePanelWidget(explorer_, this);
    sourceEditor_ = new widgets::SourceEditorWidget(this);
    previewWidget_ = new widgets::PreviewWidget(this);

    splitter_ = new QSplitter(Qt::Horizontal, this);
    splitter_->setChildrenCollapsible(false);
    setCentralWidget(splitter_);

    // The side panel is the "Explorer" panel of the layout model; its tab does
    // not change modes, order or sizes.
    layoutManager_ = new LayoutManager(
        splitter_, std::array<QWidget*, 3>{sidePanel_, previewWidget_, sourceEditor_}, this);
}

void MainWindow::createActions()
{
    newFileAction_ =
        new QAction(IconProvider::icon(IconId::NewFile), tr("&New Markdown File…"), this);
    newFileAction_->setObjectName(QStringLiteral("newFileAction"));
    newFileAction_->setShortcut(
        standardShortcut(QKeySequence::New, QKeySequence(QStringLiteral("Ctrl+N"))));
    connect(newFileAction_, &QAction::triggered, this,
            [this] { createNewMarkdownFileIn(newFileTargetFolder()); });

    openFolderAction_ = new QAction(IconProvider::icon(IconId::OpenFolder), tr("&Open Folder…"),
                                    this);
    openFolderAction_->setObjectName(QStringLiteral("actionOpenFolder"));
    openFolderAction_->setShortcut(
        standardShortcut(QKeySequence::Open, QKeySequence(QStringLiteral("Ctrl+O"))));
    connect(openFolderAction_, &QAction::triggered, this, &MainWindow::chooseFolder);

    saveAction_ = new QAction(tr("&Save"), this);
    saveAction_->setObjectName(QStringLiteral("actionSave"));
    saveAction_->setShortcut(
        standardShortcut(QKeySequence::Save, QKeySequence(QStringLiteral("Ctrl+S"))));
    connect(saveAction_, &QAction::triggered, this, &MainWindow::saveCurrentDocument);

    saveAsAction_ = new QAction(tr("Save &As…"), this);
    saveAsAction_->setObjectName(QStringLiteral("actionSaveAs"));
    saveAsAction_->setShortcut(
        standardShortcut(QKeySequence::SaveAs, QKeySequence(QStringLiteral("Ctrl+Shift+S"))));
    connect(saveAsAction_, &QAction::triggered, this, &MainWindow::saveCurrentDocumentAs);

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

    // Files and Contents select the Explorer panel's tab. They never change the
    // layout: if the panel is hidden, the tab is simply shown next time.
    sidePanelActionGroup_->setExclusive(true);
    actionShowFiles_ = new QAction(tr("&Files"), this);
    actionShowFiles_->setObjectName(QStringLiteral("actionShowFiles"));
    actionShowFiles_->setCheckable(true);
    actionShowFiles_->setShortcut(QKeySequence(QStringLiteral("Ctrl+7")));
    connect(actionShowFiles_, &QAction::triggered, this,
            [this] { selectSidePanelTab(core::SidePanelTab::Files); });
    sidePanelActionGroup_->addAction(actionShowFiles_);

    actionShowContents_ = new QAction(tr("&Contents"), this);
    actionShowContents_->setObjectName(QStringLiteral("actionShowContents"));
    actionShowContents_->setCheckable(true);
    actionShowContents_->setShortcut(QKeySequence(QStringLiteral("Ctrl+8")));
    connect(actionShowContents_, &QAction::triggered, this,
            [this] { selectSidePanelTab(core::SidePanelTab::Contents); });
    sidePanelActionGroup_->addAction(actionShowContents_);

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
    fileMenu->addAction(newFileAction_);
    fileMenu->addAction(openFolderAction_);
    fileMenu->addSeparator();
    fileMenu->addAction(saveAction_);
    fileMenu->addAction(saveAsAction_);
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
    viewMenu->addSeparator();
    viewMenu->addAction(actionShowFiles_);
    viewMenu->addAction(actionShowContents_);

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

    toolBar->addAction(newFileAction_);
    toolBar->addAction(openFolderAction_);
    toolBar->addAction(saveAction_);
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

void MainWindow::createStatusBar()
{
    // A permanent widget keeps its place when showMessage() texts appear on the
    // left, so the running version is always visible.
    versionLabel_ = new QLabel(this);
    versionLabel_->setObjectName(QStringLiteral("versionLabel"));
    versionLabel_->setText(tr("TriMark %1").arg(core::applicationVersion()));
    // Feature update-check: hidden until a newer release is known; a flat
    // button so it can be clicked and reached with the keyboard.
    updateButton_ = new QToolButton(this);
    updateButton_->setObjectName(QStringLiteral("updateButton"));
    updateButton_->setAutoRaise(true);
    updateButton_->setFocusPolicy(Qt::StrongFocus);
    updateButton_->setToolButtonStyle(Qt::ToolButtonTextOnly);
    updateButton_->setToolTip(tr("Open the latest release in the browser"));
    updateButton_->hide();
    connect(updateButton_, &QToolButton::clicked, this,
            [this] { urlOpener_(QUrl(QString::fromLatin1(core::kLatestReleasePageUrl))); });
    statusBar()->addPermanentWidget(updateButton_);
    statusBar()->addPermanentWidget(versionLabel_);
}

void MainWindow::setAvailableUpdate(const QString& version)
{
    if (version.isEmpty()) {
        updateButton_->hide();
        updateButton_->setText(QString());
        return;
    }
    updateButton_->setText(tr("Version %1 available").arg(version));
    updateButton_->show();
}

QToolButton* MainWindow::updateButton() const noexcept
{
    return updateButton_;
}

void MainWindow::setUrlOpener(UrlOpener opener)
{
    urlOpener_ = std::move(opener);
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

void MainWindow::selectSidePanelTab(core::SidePanelTab tab)
{
    settingsManager_.setSidePanelTab(tab);
    sidePanel_->setCurrentTab(tab);
    updateSidePanelActions();
}

void MainWindow::updateSidePanelActions()
{
    if (actionShowFiles_ == nullptr || actionShowContents_ == nullptr) {
        return;
    }
    const bool contents = sidePanel_->currentTab() == core::SidePanelTab::Contents;
    const QSignalBlocker filesBlocker(actionShowFiles_);
    const QSignalBlocker contentsBlocker(actionShowContents_);
    actionShowFiles_->setChecked(!contents);
    actionShowContents_->setChecked(contents);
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

void MainWindow::setConflictHandler(ConflictHandler handler)
{
    conflictHandler_ = std::move(handler);
}

void MainWindow::setSaveFailureHandler(SaveFailureHandler handler)
{
    saveFailureHandler_ = std::move(handler);
}

void MainWindow::setSaveAsHandler(SaveAsHandler handler)
{
    saveAsHandler_ = std::move(handler);
}

void MainWindow::setNewFileNameHandler(NewFileNameHandler handler)
{
    newFileNameHandler_ = std::move(handler);
}

void MainWindow::setTrashConfirmationHandler(TrashConfirmationHandler handler)
{
    trashConfirmationHandler_ = std::move(handler);
}

void MainWindow::setTrashFunction(TrashFunction function)
{
    trashFunction_ = std::move(function);
}

bool MainWindow::confirmDiscardIfDirty(const QString& question, const QString& confirmLabel)
{
    if (!documentManager_.isDirty()) {
        return true;
    }

    // Rule 12: the dialog never touches `this` after it may have been deleted.
    const QPointer<MainWindow> self(this);
    bool confirmed = false;
    modalDialogActive_ = true;
    if (confirmationHandler_) {
        confirmed = confirmationHandler_(question, confirmLabel);
    } else {
        const QPointer<QMessageBox> box(new QMessageBox(this));
        box->setIcon(QMessageBox::Warning);
        box->setWindowTitle(tr("Unsaved changes"));
        box->setText(question);
        QPushButton* confirmButton = box->addButton(confirmLabel, QMessageBox::DestructiveRole);
        QPushButton* cancelButton = box->addButton(QMessageBox::Cancel);
        box->setDefaultButton(cancelButton);
        box->exec();
        if (self.isNull() || box.isNull()) {
            return false;
        }
        confirmed = box->clickedButton() == confirmButton;
        delete box.data();
    }
    if (self.isNull()) {
        return false;
    }
    modalDialogActive_ = false;
    if (!confirmed) {
        // Rule 5: only a declined confirmation ends its flow here; a confirmed
        // reload cancels the watcher result it supersedes.
        finishModalDialogs();
    }
    return confirmed;
}

bool MainWindow::askTrashConfirmation(const QString& path, bool hasUnsavedChanges)
{
    // Rule 12: the dialog never touches `this` after it may have been deleted.
    const QPointer<MainWindow> self(this);
    bool confirmed = false;
    modalDialogActive_ = true;
    if (trashConfirmationHandler_) {
        confirmed = trashConfirmationHandler_(path, hasUnsavedChanges);
    } else {
        const QPointer<QMessageBox> box(createTrashDialog(this, path, hasUnsavedChanges));
        box->exec();
        if (self.isNull() || box.isNull()) {
            return false;
        }
        confirmed = box->clickedButton() != nullptr
                    && box->clickedButton()->objectName()
                           == QStringLiteral("trashConfirmButton");
        delete box.data();
    }
    if (self.isNull()) {
        return false;
    }
    modalDialogActive_ = false;
    if (!confirmed) {
        // Rule 5: a cancelled dialog still re-evaluates watcher results that
        // arrived while it was open.
        finishModalDialogs();
    }
    return confirmed;
}

QMessageBox* MainWindow::createTrashDialog(QWidget* parent, const QString& path,
                                           bool hasUnsavedChanges)
{
    QString question = tr("Move \"%1\" to the trash?").arg(QFileInfo(path).fileName());
    if (hasUnsavedChanges) {
        question += QStringLiteral("\n\n") + tr("Its unsaved changes will be lost.");
    }

    auto* box = new QMessageBox(parent);
    box->setObjectName(QStringLiteral("trashDialog"));
    box->setIcon(QMessageBox::Question);
    // QMessageBox hides setWindowTitle with a no-op; the base call sets the
    // title where the platform shows one (macOS uses the application name).
    box->QWidget::setWindowTitle(tr("Move to Trash"));
    box->setText(question);
    QPushButton* trashButton =
        box->addButton(tr("Move to Trash"), QMessageBox::DestructiveRole);
    trashButton->setObjectName(QStringLiteral("trashConfirmButton"));
    QPushButton* cancelButton = box->addButton(QMessageBox::Cancel);
    cancelButton->setObjectName(QStringLiteral("trashCancelButton"));
    // Moving the open document discards it: Enter and Escape keep it.
    box->setDefaultButton(cancelButton);
    box->setEscapeButton(cancelButton);
    return box;
}

QMessageBox* MainWindow::createConflictDialog(QWidget* parent, const QString& fileName){
    auto* box = new QMessageBox(parent);
    box->setObjectName(QStringLiteral("conflictDialog"));
    box->setIcon(QMessageBox::Warning);
    box->setWindowTitle(tr("File changed on disk"));
    box->setText(tr("%1 was changed on disk. Reloading discards your unsaved changes; "
                    "keeping your version overwrites the file on disk.")
                     .arg(fileName));
    QPushButton* reloadButton =
        box->addButton(tr("Reload from disk"), QMessageBox::AcceptRole);
    reloadButton->setObjectName(QStringLiteral("conflictReloadButton"));
    QPushButton* keepButton =
        box->addButton(tr("Keep my version"), QMessageBox::DestructiveRole);
    keepButton->setObjectName(QStringLiteral("conflictKeepButton"));
    QPushButton* cancelButton = box->addButton(QMessageBox::Cancel);
    cancelButton->setObjectName(QStringLiteral("conflictCancelButton"));
    // Both other choices are destructive: Enter and Escape keep everything.
    box->setDefaultButton(cancelButton);
    box->setEscapeButton(cancelButton);
    return box;
}

MainWindow::ConflictChoice MainWindow::askConflict()
{
    const QString path = documentManager_.currentPath();
    ConflictChoice choice = ConflictChoice::Cancel;
    // Rule 12: a dialog box is owned through a QPointer, never through a
    // unique_ptr next to a QObject parent (that would delete it twice).
    const QPointer<MainWindow> self(this);
    modalDialogActive_ = true;
    if (conflictHandler_) {
        choice = conflictHandler_();
    } else {
        const QPointer<QMessageBox> box(createConflictDialog(this, QFileInfo(path).fileName()));
        box->exec();
        if (self.isNull() || box.isNull()) {
            return ConflictChoice::Cancel;
        }
        const QString clicked =
            box->clickedButton() != nullptr ? box->clickedButton()->objectName() : QString();
        if (clicked == QStringLiteral("conflictReloadButton")) {
            choice = ConflictChoice::Reload;
        } else if (clicked == QStringLiteral("conflictKeepButton")) {
            choice = ConflictChoice::KeepMine;
        } else {
            choice = ConflictChoice::Cancel;
        }
        delete box.data();
    }
    if (self.isNull()) {
        return ConflictChoice::Cancel;
    }
    modalDialogActive_ = false;
    if (!path.isEmpty() && !samePath(path, documentManager_.currentPath())) {
        // The dialog was about another document; its answer must not act here.
        return ConflictChoice::Cancel;
    }
    return choice;
}

MainWindow::SaveFailureChoice MainWindow::askSaveFailure()
{
    if (saveFailureHandler_) {
        return saveFailureHandler_();
    }

    const QPointer<MainWindow> self(this);
    const QPointer<QMessageBox> box(new QMessageBox(this));
    box->setIcon(QMessageBox::Warning);
    box->setWindowTitle(tr("Saving failed"));
    box->setText(tr("%1 could not be saved.")
                     .arg(QFileInfo(documentManager_.currentPath()).fileName()));
    QPushButton* saveAsButton = box->addButton(tr("Save As…"), QMessageBox::AcceptRole);
    QPushButton* discardButton =
        box->addButton(tr("Discard changes"), QMessageBox::DestructiveRole);
    QPushButton* cancelButton = box->addButton(QMessageBox::Cancel);
    box->setDefaultButton(cancelButton);
    box->exec();
    if (self.isNull() || box.isNull()) {
        return SaveFailureChoice::Cancel;
    }
    SaveFailureChoice choice = SaveFailureChoice::Cancel;
    if (box->clickedButton() == saveAsButton) {
        choice = SaveFailureChoice::SaveAs;
    } else if (box->clickedButton() == discardButton) {
        choice = SaveFailureChoice::Discard;
    }
    delete box.data();
    return choice;
}

QString MainWindow::askSaveAsPath()
{
    QString suggested = documentManager_.currentPath();
    if (suggested.isEmpty()) {
        suggested = (rootPath_.isEmpty() ? QDir::homePath() : rootPath_)
                    + QStringLiteral("/untitled.md");
    }

    // Rule 12: the dialog never touches `this` after it may have been deleted.
    const QPointer<MainWindow> self(this);
    QString path;
    modalDialogActive_ = true;
    if (saveAsHandler_) {
        path = saveAsHandler_(suggested);
    } else {
        const QPointer<QFileDialog> dialog(
            new QFileDialog(this, tr("Save As"), suggested,
                            tr("Markdown files (*.md *.markdown *.mdown);;All files (*)")));
        dialog->setAcceptMode(QFileDialog::AcceptSave);
        dialog->setFileMode(QFileDialog::AnyFile);
        dialog->setDefaultSuffix(QStringLiteral("md"));
        dialog->selectFile(suggested);
        const int result = dialog->exec();
        if (self.isNull() || dialog.isNull()) {
            return {};
        }
        if (result == QDialog::Accepted) {
            const QStringList selected = dialog->selectedFiles();
            path = selected.isEmpty() ? QString() : selected.first();
        }
        delete dialog.data();
    }
    if (self.isNull()) {
        return {};
    }
    modalDialogActive_ = false;
    if (path.isEmpty()) {
        // Rule 5: a cancelled Save As is a closed dialog like any other and must
        // still re-evaluate watcher results that arrived while it was open. A
        // confirmed Save As is re-evaluated after saved/saveFailed instead, so
        // the save it authorises is never replaced by a reload.
        finishModalDialogs();
        return {};
    }

    const QString finalPath = withMarkdownSuffix(path);
    if (finalPath != path && QFileInfo::exists(finalPath)) {
        // Rule 6: the dialog only confirmed the name without the appended
        // suffix, so the existing file needs its own confirmation.
        bool replace = false;
        modalDialogActive_ = true;
        if (confirmationHandler_) {
            replace = confirmationHandler_(tr("Replace %1?").arg(
                                               QFileInfo(finalPath).fileName()),
                                           tr("Replace"));
        } else {
            const QPointer<QMessageBox> box(new QMessageBox(this));
            box->setIcon(QMessageBox::Warning);
            box->setWindowTitle(tr("Replace file"));
            box->setText(tr("Replace %1?").arg(QFileInfo(finalPath).fileName()));
            QPushButton* replaceButton =
                box->addButton(tr("Replace"), QMessageBox::DestructiveRole);
            QPushButton* cancelButton = box->addButton(QMessageBox::Cancel);
            box->setDefaultButton(cancelButton);
            box->setEscapeButton(cancelButton);
            box->exec();
            if (self.isNull() || box.isNull()) {
                return {};
            }
            replace = box->clickedButton() == replaceButton;
            delete box.data();
        }
        if (self.isNull()) {
            return {};
        }
        modalDialogActive_ = false;
        if (!replace) {
            // Rule 5: the declined Replace closes the dialog without a save, so
            // a deferred watcher result is re-evaluated right here.
            finishModalDialogs();
            return {};
        }
    }
    return finalPath;
}

void MainWindow::reloadCurrentDocument()
{
    const QString path = documentManager_.currentPath();
    if (path.isEmpty()) {
        return;
    }
    // Rule 12: the confirmation may delete the window; re-check before members.
    const QPointer<MainWindow> self(this);
    if (!confirmDiscardIfDirty(tr("Discard unsaved changes and reload?"), tr("Reload"))) {
        return;
    }
    if (self.isNull()) {
        return;
    }
    if (!samePath(path, documentManager_.currentPath())) {
        return; // the document changed while the confirmation was open
    }
    // Rule 3: a reload drops queued saves and stops the auto-save timer.
    autoSaveController_->cancelPending();
    // Rule 5: the confirmed reload replaces the document, so a deferred watcher
    // result for it is obsolete.
    deferredExternalChange_ = false;
    deferredExternalChangePath_.clear();
    startLoad(path);
}

void MainWindow::startLoad(const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    // Rule 11: a load owns the window. The editor holds the text that is about
    // to be replaced, so it is read-only, and Save/Save As wait until the new
    // document exists instead of being refused by the manager.
    sourceEditor_->setReadOnly(true);
    documentManager_.open(path);
    updateDocumentActions();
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
    if (discardOnClose_) {
        discardOnClose_ = false;
        pendingAction_ = PendingAction::None;
        pendingOpenPath_.clear();
        persistSession();
        QMainWindow::closeEvent(event);
        return;
    }

    if (documentManager_.isLoadInFlight()) {
        // Rule 11: the text of the document being replaced is already settled,
        // so quitting saves nothing and closes at once. No pending action is
        // left behind that could close the window later.
        pendingAction_ = PendingAction::None;
        pendingOpenPath_.clear();
        persistSession();
        QMainWindow::closeEvent(event);
        return;
    }

    if (documentManager_.isDirty() || documentManager_.isSaveInFlight()) {
        // Save first; the window closes only after the save succeeded. On
        // failure the three-way dialog holds the quit.
        event->ignore();
        pendingAction_ = PendingAction::Close;
        pendingOpenPath_.clear();
        if (!documentManager_.isSaveInFlight()) {
            // Rule 2: a switch or quit never recreates a removed file.
            startSave(core::SaveMode::Auto);
        }
        return;
    }

    persistSession();
    QMainWindow::closeEvent(event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData() != nullptr && event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        return;
    }
    QMainWindow::dragEnterEvent(event);
}

void MainWindow::dropEvent(QDropEvent* event)
{
    if (event->mimeData() != nullptr && event->mimeData()->hasUrls()) {
        const QList<QUrl> urls = event->mimeData()->urls();
        event->acceptProposedAction();
        dropUrls(urls);
        return;
    }
    QMainWindow::dropEvent(event);
}

void MainWindow::dropUrls(const QList<QUrl>& urls)
{
    if (urls.size() != 1) {
        statusBar()->showMessage(tr("Drop exactly one Markdown file."), 5000);
        return;
    }
    const QUrl& url = urls.first();
    if (!url.isLocalFile()) {
        statusBar()->showMessage(tr("Only a local Markdown file can be opened."), 5000);
        return;
    }
    const QString path = QFileInfo(url.toLocalFile()).absoluteFilePath();
    if (!canOpenExternally(path)) {
        statusBar()->showMessage(tr("Only a local Markdown file can be opened."), 5000);
        return;
    }
    requestOpenFile(path, true);
}

bool MainWindow::canOpenExternally(const QString& path)
{
    if (path.isEmpty() || !QDir::isAbsolutePath(path)
        || core::PathGuard::isLexicallyRejected(path)) {
        return false;
    }
    const QFileInfo info(path);
    return info.exists() && info.isFile() && hasMarkdownSuffix(info.fileName());
}

void MainWindow::openExternalFiles(const QStringList& paths)
{
    QString accepted;
    QString firstRejected;
    for (const QString& path : paths) {
        if (canOpenExternally(path)) {
            accepted = QFileInfo(path).absoluteFilePath();
            break;
        }
        if (firstRejected.isEmpty()) {
            firstRejected = path;
        }
    }
    if (!firstRejected.isEmpty()) {
        statusBar()->showMessage(
            tr("Cannot open \"%1\": not an existing Markdown file.").arg(firstRejected), 5000);
    }
    if (!accepted.isEmpty()) {
        requestOpenFile(accepted, true);
    }
}

void MainWindow::bringToFront()
{
    if (isMinimized()) {
        showNormal();
    } else if (!isVisible()) {
        show();
    }
    raise();
    activateWindow();
}

void MainWindow::openFolder(const QString& path)
{
    setRootFolder(path);
}

void MainWindow::setRootFolder(const QString& path)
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
    updateRootActions();
}

void MainWindow::createNewMarkdownFileIn(const QString& folder)
{
    if (rootPath_.isEmpty() || folder.isEmpty()) {
        return;
    }
    // A folder captured by the explorer context menu may have become stale
    // while the menu was open: the root can have changed in the meantime.
    if (!isInsideRoot(folder)) {
        return;
    }

    // Rule 12: the name dialog may delete the window; re-check before members.
    const QPointer<MainWindow> self(this);
    QString previousError;
    while (!self.isNull()) {
        const std::optional<QString> name = askNewFileName(folder, previousError);
        if (self.isNull() || !name.has_value()) {
            return;
        }
        const std::expected<QString, core::NewFileError> path =
            core::newMarkdownFilePath(rootPath_, folder, *name);
        if (!path.has_value()) {
            previousError = newFileErrorMessage(path.error());
            continue;
        }
        const std::expected<void, core::CreateFailure> created = core::createEmptyFile(*path);
        if (created.has_value()) {
            // The same path as an explorer click, so saving the previous
            // document and its conflicts behave as on every file switch.
            openFile(*path);
            explorer_->setActivePath(*path);
            return;
        }
        if (created.error().error == core::NewFileError::AlreadyExists) {
            previousError = tr("%1 already exists. Choose another name.")
                                .arg(QFileInfo(*path).fileName());
            continue;
        }
        statusBar()->showMessage(created.error().systemMessage, 8000);
        return;
    }
}

void MainWindow::moveFileToTrash(const QString& path)
{
    // The entry itself is judged, never a symlink's target: the trash moves the
    // link, so containment and "is this the open document" follow the link too.
    if (rootPath_.isEmpty() || path.isEmpty() || !entryInsideRoot(rootPath_, path)) {
        return;
    }

    const auto reportBusy = [this] {
        // AC-4: while a save or a load of the document runs, the entry only
        // says why it did nothing.
        statusBar()->showMessage(
            tr("The file is being saved or loaded. Try again in a moment."), 5000);
    };

    const QString dialogRoot = rootPath_;
    const bool isOpen = sameEntry(path, documentManager_.currentPath());
    if (isOpen
        && (documentManager_.isSaveInFlight() || documentManager_.isLoadInFlight())) {
        reportBusy();
        return;
    }

    // Rule 12: the confirmation may delete the window; re-check before members.
    const QPointer<MainWindow> self(this);
    if (!askTrashConfirmation(path, isOpen && documentManager_.isDirty())) {
        return; // cancelled, or the window is gone
    }
    if (self.isNull()) {
        return;
    }
    // The menu captured a path: the root or the document may have changed while
    // the dialog was open.
    if (rootPath_ != dialogRoot || !entryInsideRoot(rootPath_, path)
        || (isOpen
            && (!sameEntry(path, documentManager_.currentPath())
                || documentManager_.isSaveInFlight() || documentManager_.isLoadInFlight()))) {
        reportBusy();
        return;
    }

    const QString name = QFileInfo(path).fileName();
    const std::expected<void, QString> moved = trashFunction_(dialogRoot, path);
    if (!moved.has_value()) {
        // AC-3: a refused or failed move changes nothing; the file, the open
        // document and its unsaved text stay exactly as they were.
        statusBar()->showMessage(moved.error(), 8000);
        return;
    }

    if (isOpen) {
        // AC-4: nothing of the trashed document may write or reload it again.
        autoSaveController_->cancelPending();
        deferredExternalChange_ = false;
        deferredExternalChangePath_.clear();
        if (!documentManager_.close()) {
            reportBusy();
            return;
        }
        showNoDocumentState();
    }
    statusBar()->showMessage(tr("Moved \"%1\" to the trash.").arg(name), 5000);
}

void MainWindow::showNoDocumentState()
{
    // One state, used before the first file is opened and after the open
    // document was closed: empty panels, a read-only editor and no file actions.
    sourceEditor_->setText(QString());
    sourceEditor_->setReadOnly(true);
    previewWidget_->setContent(core::RenderResult{});
    sidePanel_->outlineWidget()->showNoDocument();
    explorer_->clearActivePath();
    updateDocumentActions();
    updateWindowTitle();
}

QString MainWindow::newFileTargetFolder() const{
    if (rootPath_.isEmpty()) {
        return {};
    }
    const QString selected = explorer_->selectedPath();
    if (selected.isEmpty()) {
        return rootPath_;
    }
    const QFileInfo info(selected);
    return info.isDir() ? info.absoluteFilePath() : info.absolutePath();
}

std::optional<QString> MainWindow::askNewFileName(const QString& folder, const QString& error)
{
    const QString relative = QDir(rootPath_).relativeFilePath(folder);
    const QString location = (relative.isEmpty() || relative == QStringLiteral("."))
                                 ? QDir(rootPath_).dirName()
                                 : relative;
    QString label = tr("Name of the new file in %1:").arg(location);
    if (!error.isEmpty()) {
        label = error + QStringLiteral("\n\n") + label;
    }

    // Rule 12: the dialog never touches `this` after it may have been deleted.
    const QPointer<MainWindow> self(this);
    std::optional<QString> name;
    modalDialogActive_ = true;
    if (newFileNameHandler_) {
        name = newFileNameHandler_(folder, error);
    } else {
        bool accepted = false;
        const QString text = QInputDialog::getText(this, tr("New Markdown File"), label,
                                                   QLineEdit::Normal, QString(), &accepted);
        if (self.isNull()) {
            return std::nullopt;
        }
        if (accepted) {
            name = text;
        }
    }
    if (self.isNull()) {
        return std::nullopt;
    }
    modalDialogActive_ = false;
    if (!name.has_value()) {
        // Rule 5: a cancelled dialog still re-evaluates watcher results that
        // arrived while it was open.
        finishModalDialogs();
    }
    return name;
}

QString MainWindow::newFileErrorMessage(core::NewFileError error) const
{
    switch (error) {
    case core::NewFileError::EmptyName:
        return tr("Enter a file name.");
    case core::NewFileError::InvalidName:
        return tr("The name must not contain / \\ : * ? \" < > | or control characters, "
                  "must not be \".\" or \"..\", and must not be a reserved name such as "
                  "CON or COM1.");
    case core::NewFileError::OutsideRoot:
        return tr("The file would be created outside the opened folder.");
    case core::NewFileError::AlreadyExists:
        return tr("The file already exists.");
    case core::NewFileError::IoError:
        return tr("The file could not be created.");
    }
    return {};
}

void MainWindow::openFile(const QString& path)
{
    requestOpenFile(path, false);
}

void MainWindow::requestOpenFile(const QString& path, bool switchRootIfOutside)
{
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        return;
    }
    const QString absolute = info.absoluteFilePath();

    // Reopening the current document would discard unsaved edits; reloading is
    // an explicit action, never a side effect of selecting the open file again.
    if (samePath(absolute, documentManager_.currentPath())) {
        return;
    }

    if (documentManager_.isLoadInFlight()) {
        // Rule 11: the switch supersedes the pending load; nothing of the
        // replaced document is saved because its text is already settled.
        pendingAction_ = PendingAction::None;
        pendingOpenPath_.clear();
        performOpen(absolute, switchRootIfOutside);
        return;
    }

    if (documentManager_.isDirty() || documentManager_.isSaveInFlight()) {
        pendingAction_ = PendingAction::Open;
        pendingOpenPath_ = absolute;
        pendingOpenSwitchRoot_ = switchRootIfOutside;
        if (!documentManager_.isSaveInFlight()) {
            // Rule 2: a switch never recreates a removed file.
            startSave(core::SaveMode::Auto);
        }
        return;
    }

    performOpen(absolute, switchRootIfOutside);
}

void MainWindow::performOpen(const QString& path, bool switchRootIfOutside)
{
    if (path.isEmpty()) {
        return;
    }
    if (switchRootIfOutside && !isInsideRoot(path)) {
        setRootFolder(QFileInfo(path).absolutePath());
    }
    // Rule 3: the switch stops the auto-save timer; the manager drops queued
    // saves and ignores saves while the load runs.
    autoSaveController_->cancelPending();
    deferredExternalChange_ = false;
    deferredExternalChangePath_.clear();
    startLoad(QFileInfo(path).absoluteFilePath());
}

bool MainWindow::isInsideRoot(const QString& path) const
{
    if (rootPath_.isEmpty() || path.isEmpty()) {
        return false;
    }
    // Rule 9: compare canonical paths, falling back to absolute ones for files
    // that do not exist. This keeps symlinked or /private-prefixed roots intact.
    const QFileInfo rootInfo(rootPath_);
    const QFileInfo targetInfo(path);
    const QString rootCanonical = rootInfo.canonicalFilePath();
    const QString targetCanonical = targetInfo.canonicalFilePath();
    const QString root =
        rootCanonical.isEmpty() ? rootInfo.absoluteFilePath() : rootCanonical;
    const QString target =
        targetCanonical.isEmpty() ? targetInfo.absoluteFilePath() : targetCanonical;
    const QDir directory(root);
    const QString relative = directory.relativeFilePath(target);
    // An empty relative path means the target is the root itself, which is
    // inside it too (used for a new file in the opened root folder).
    return (relative.isEmpty() || QDir::isRelativePath(relative))
           && relative != QStringLiteral("..")
           && !relative.startsWith(QStringLiteral("../"));
}

void MainWindow::startSave(core::SaveMode mode)
{
    documentManager_.save(mode);
}

void MainWindow::saveCurrentDocument()
{
    if (documentManager_.currentPath().isEmpty() || documentManager_.current().readOnly) {
        return;
    }
    documentManager_.save(core::SaveMode::Explicit);
}

void MainWindow::saveCurrentDocumentAs()
{
    if (documentManager_.currentPath().isEmpty() || documentManager_.current().readOnly) {
        return;
    }
    // Rule 12: the Save As dialog may delete the window.
    const QPointer<MainWindow> self(this);
    const QString dialogPath = documentManager_.currentPath();
    const QString path = askSaveAsPath();
    if (self.isNull() || path.isEmpty()) {
        return;
    }
    if (!samePath(dialogPath, documentManager_.currentPath())) {
        return; // the dialog was about a document that is no longer current
    }
    documentManager_.saveAs(path);
}

void MainWindow::handleSaved()
{
    // A save that was already in flight when a dialog opened must not resume
    // auto save while the dialog is still up.
    if (!modalDialogActive_) {
        autoSaveController_->resume();
    }
    const QString path = documentManager_.currentPath();
    if (!path.isEmpty() && (rootPath_.isEmpty() || !isInsideRoot(path))) {
        setRootFolder(QFileInfo(path).absolutePath());
    }
    explorer_->setActivePath(path);
    updateDocumentActions();
    updateWindowTitle();
    if (!path.isEmpty()) {
        statusBar()->showMessage(tr("Saved %1").arg(QFileInfo(path).fileName()), 3000);
    }
    finishPendingAction();
    finishModalDialogs();
}

void MainWindow::handleSaveFailed(const QString& message)
{
    const bool conflict = saveConflictNotified_;
    saveConflictNotified_ = false;
    updateDocumentActions();
    updateWindowTitle();
    if (!conflict) {
        // A conflict dialog already explained the cause and, after Cancel,
        // leaves a persistent note; do not overwrite it with a timed message.
        statusBar()->showMessage(message, 8000);
    }
    if (pendingAction_ == PendingAction::None) {
        // Rule 5: a confirmed Save As that fails ends here; a watcher result
        // that arrived while its dialog was open is re-evaluated now.
        finishModalDialogs();
        return;
    }
    if (modalDialogActive_) {
        // Rule 5: never nest dialogs; serve the three-way choice afterwards.
        deferredSaveFailure_ = true;
        return;
    }
    // Rule 12: the dialog may delete the window.
    const QPointer<MainWindow> self(this);
    showSaveFailureDialog();
    if (self.isNull()) {
        return;
    }
    finishModalDialogs();
}

void MainWindow::showSaveFailureDialog()
{
    if (pendingAction_ == PendingAction::None) {
        return;
    }
    const QString dialogPath = documentManager_.currentPath();
    // Rule 12: no member access after a dialog that may delete the window.
    const QPointer<MainWindow> self(this);
    modalDialogActive_ = true;
    const SaveFailureChoice choice = askSaveFailure();
    if (self.isNull()) {
        return;
    }
    modalDialogActive_ = false;
    if (!dialogPath.isEmpty() && !samePath(dialogPath, documentManager_.currentPath())) {
        // A different document is current now; the answer must not act on it.
        pendingAction_ = PendingAction::None;
        pendingOpenPath_.clear();
        return;
    }

    if (choice == SaveFailureChoice::SaveAs) {
        const QString path = askSaveAsPath();
        if (self.isNull()) {
            return;
        }
        if (path.isEmpty()) {
            pendingAction_ = PendingAction::None;
            pendingOpenPath_.clear();
            // Rule 10: a cancelled switch lets the user click the file again.
            explorer_->setActivePath(documentManager_.currentPath());
            return;
        }
        documentManager_.saveAs(path);
        return;
    }

    const PendingAction action = pendingAction_;
    const QString openPath = pendingOpenPath_;
    const bool switchRoot = pendingOpenSwitchRoot_;
    pendingAction_ = PendingAction::None;
    pendingOpenPath_.clear();

    if (choice == SaveFailureChoice::Discard) {
        if (action == PendingAction::Open) {
            performOpen(openPath, switchRoot);
        } else if (action == PendingAction::Close) {
            discardAndClose();
        }
        return;
    }

    // Cancel keeps the current document and lets the explorer retry it.
    explorer_->setActivePath(documentManager_.currentPath());
}

void MainWindow::finishPendingAction()
{
    if (pendingAction_ == PendingAction::None) {
        return;
    }
    // Rule 1: switch or quit only on a clean document. Text typed while a save
    // runs starts another save instead of being dropped by the switch.
    if (documentManager_.isDirty() || documentManager_.isSaveInFlight()) {
        if (!documentManager_.isSaveInFlight()) {
            startSave(core::SaveMode::Auto);
        }
        return;
    }
    const PendingAction action = pendingAction_;
    pendingAction_ = PendingAction::None;
    switch (action) {
    case PendingAction::None:
        return;
    case PendingAction::Open: {
        const QString path = pendingOpenPath_;
        const bool switchRoot = pendingOpenSwitchRoot_;
        pendingOpenPath_.clear();
        performOpen(path, switchRoot);
        return;
    }
    case PendingAction::Close:
        pendingOpenPath_.clear();
        close();
        return;
    }
}

void MainWindow::discardAndClose()
{
    discardOnClose_ = true;
    close();
}

void MainWindow::handleSaveConflict()
{
    // Rule 4: a pre-save conflict pauses auto save just like a watcher event.
    saveConflictNotified_ = true;
    autoSaveController_->pause();
    if (pendingAction_ != PendingAction::None) {
        return; // the three-way dialog of the switch or quit decides
    }
    if (modalDialogActive_) {
        // Rule 5: the open dialog decides; the manager has already recorded
        // the newest observed hash, so a later action uses current state.
        return;
    }
    showConflictDialog();
}

void MainWindow::showConflictDialog()
{
    if (modalDialogActive_) {
        return;
    }
    if (pendingAction_ != PendingAction::None) {
        return;
    }
    const QString dialogPath = documentManager_.currentPath();
    if (dialogPath.isEmpty()) {
        return;
    }

    // Rule 12: the dialog may delete the window; the observed hash it was
    // opened for tells a later re-evaluation whether it saw newer content.
    const QPointer<MainWindow> self(this);
    const QByteArray dialogHash = documentManager_.observedExternalHash();
    const ConflictChoice choice = askConflict();
    if (self.isNull()) {
        return;
    }
    if (!samePath(dialogPath, documentManager_.currentPath())) {
        // Rule 5: the current document changed while the dialog was open.
        finishModalDialogs();
        return;
    }
    switch (choice) {
    case ConflictChoice::Reload:
        deferredExternalChange_ = false;
        deferredExternalChangePath_.clear();
        autoSaveController_->cancelPending();
        startLoad(dialogPath);
        break;
    case ConflictChoice::KeepMine:
        // Rule 5: the answer resolves the observed content, even one that
        // arrived while the dialog was open; the save checks the newest hash.
        deferredExternalChange_ = false;
        deferredExternalChangePath_.clear();
        documentManager_.save(core::SaveMode::KeepMine);
        break;
    case ConflictChoice::Cancel:
        // Auto save stays paused and the content stays in the editor.
        autoSaveController_->pause();
        statusBar()->showMessage(
            tr("Auto save is paused: the file changed on disk. File → Save offers the "
               "conflict dialog again."));
        // Rule 5: a deferred result about exactly this content was not seen by
        // the user's answer and is not offered again; only a newer hash is.
        if (deferredExternalChange_
            && documentManager_.observedExternalHash() == dialogHash) {
            deferredExternalChange_ = false;
            deferredExternalChangePath_.clear();
        }
        break;
    }
    finishModalDialogs();
}

void MainWindow::finishModalDialogs()
{
    if (modalDialogActive_) {
        return; // the outermost dialog flow runs this again
    }
    // Rule 12: every dialog below may delete the window.
    const QPointer<MainWindow> self(this);
    if (pendingAction_ != PendingAction::None && deferredSaveFailure_) {
        deferredSaveFailure_ = false;
        showSaveFailureDialog();
        if (self.isNull()) {
            return;
        }
    }
    if (modalDialogActive_ || !deferredExternalChange_) {
        return;
    }
    // Rule 5: re-evaluate a watcher result that arrived while a dialog was open
    // as if it had just arrived, once the document is still the one it was
    // reported for and no load is about to replace it.
    const QString deferredPath = deferredExternalChangePath_;
    deferredExternalChange_ = false;
    deferredExternalChangePath_.clear();
    if (deferredPath.isEmpty() || !samePath(deferredPath, documentManager_.currentPath())
        || documentManager_.isLoadInFlight()) {
        return;
    }
    const bool hasLocalChanges = documentManager_.isDirty();
    handleExternalChange(hasLocalChanges);
}

void MainWindow::handleExternalChange(bool hasLocalChanges)
{
    const QString path = documentManager_.currentPath();
    if (path.isEmpty()) {
        return;
    }
    if (modalDialogActive_) {
        // Rule 5: remember the result; the dialog flow re-evaluates it once
        // every dialog has closed, however it closed (including a cancelled
        // Save As or reload confirmation).
        deferredExternalChange_ = true;
        deferredExternalChangePath_ = path;
        if (hasLocalChanges) {
            autoSaveController_->pause();
        }
        return;
    }
    if (!hasLocalChanges) {
        // Rule 3: a reload drops queued saves and stops the auto-save timer.
        autoSaveController_->cancelPending();
        startLoad(path);
        return;
    }

    autoSaveController_->pause();
    if (pendingAction_ != PendingAction::None) {
        return; // the pending switch or quit shows the three-way dialog
    }
    showConflictDialog();
}

void MainWindow::handleFileRemoved()
{
    autoSaveController_->pause();
    updateDocumentActions();
    updateWindowTitle();
    statusBar()->showMessage(
        tr("The file was deleted on disk. The content is kept; Save writes it again."), 10000);
}

void MainWindow::updateDocumentActions()
{
    const bool hasDocument = !documentManager_.currentPath().isEmpty();
    const bool readOnly = documentManager_.current().readOnly;
    const bool removed = documentManager_.isFileRemoved();
    // Rule 11: while a load is pending the document being replaced is not what
    // a save would belong to, so both save actions wait for the new document.
    const bool loading = documentManager_.isLoadInFlight();

    if (reloadAction_ != nullptr) {
        reloadAction_->setEnabled(hasDocument);
    }
    if (saveAction_ != nullptr) {
        saveAction_->setEnabled(hasDocument && !readOnly && !loading
                                && (documentManager_.isDirty() || removed));
    }
    if (saveAsAction_ != nullptr) {
        saveAsAction_->setEnabled(hasDocument && !readOnly && !loading);
    }
}

void MainWindow::updateRootActions()
{
    // File -> New Markdown File creates its file inside the opened folder, so
    // it is available exactly while such a folder is open.
    if (newFileAction_ != nullptr) {
        newFileAction_->setEnabled(!rootPath_.isEmpty());
    }
}

void MainWindow::updateWindowTitle()
{
    const QString path = documentManager_.currentPath();
    if (path.isEmpty()) {
        setWindowModified(false);
        setWindowTitle(tr("TriMark"));
        return;
    }
    setWindowTitle(tr("%1[*] — TriMark").arg(QFileInfo(path).fileName()));
    setWindowModified(documentManager_.isDirty());
}

void MainWindow::handleDocumentLoaded(const core::Document& document)
{
    // Rule 11: a switch or quit left over from before the load must not fire
    // later; the load that produced this document supersedes it.
    pendingAction_ = PendingAction::None;
    pendingOpenPath_.clear();
    deferredExternalChange_ = false;
    deferredExternalChangePath_.clear();
    deferredSaveFailure_ = false;

    sourceEditor_->setText(document.text);
    sourceEditor_->setReadOnly(document.readOnly);
    autoSaveController_->resume();

    if (rootPath_.isEmpty()) {
        setRootFolder(QFileInfo(document.path).absolutePath());
    }
    explorer_->setActivePath(document.path);
    updateDocumentActions();
    updateWindowTitle();

    renderScheduler_.requestRender(document.text, document.path, rootPath_, true);
    statusBar()->showMessage(tr("Loaded %1").arg(QFileInfo(document.path).fileName()), 3000);
}

void MainWindow::handleRendered(const core::RenderResult& result)
{
    // A render belongs to one document. A result that arrives after a file
    // switch or after the document was closed never repopulates the preview or
    // the outline (AC-4: a trashed document stays closed).
    if (!samePath(result.documentPath, documentManager_.currentPath())) {
        return;
    }
    previewWidget_->setContent(result);
    sidePanel_->outlineWidget()->setOutline(result.outline);
}

void MainWindow::handleTextEdited(const QString& text)
{
    documentManager_.setText(text);
    renderScheduler_.requestRender(text, documentManager_.currentPath(), rootPath_);
    autoSaveController_->schedule();
    updateDocumentActions();
    updateWindowTitle();
}

PreferencesDialog* MainWindow::createPreferencesDialog()
{
    auto* dialog =
        new PreferencesDialog(layoutState(), themeManager_.preference(),
                              settingsManager_.autoSaveDelayMs(), renderScheduler_.debounceInterval(),
                              settingsManager_.previewFontSize(),
                              settingsManager_.frontmatterDisplay(), sourceEditor_->fontSize(),
                              this);
    // Defaults let the dialog judge a partially set pair and show a missing
    // colour as that panel's current default. They are read on every open, so a
    // system palette switch is reflected, and the editor default is derived
    // from the palette the editor inherits rather than a captured one.
    const core::PreviewPalette previewDefaults =
        core::defaultPreviewColours(themeManager_.theme());
    dialog->setDefaultColours(core::ColourTarget::Preview, previewDefaults.background,
                              previewDefaults.text);
    const QPalette editorDefaults = sourceEditor_->defaultPalette();
    dialog->setDefaultColours(core::ColourTarget::Editor,
                              editorDefaults.color(QPalette::Base),
                              editorDefaults.color(QPalette::Text));
    dialog->setCustomColours(core::ColourTarget::Preview,
                             settingsManager_.customColours(core::ColourTarget::Preview));
    dialog->setCustomColours(core::ColourTarget::Editor,
                             settingsManager_.customColours(core::ColourTarget::Editor));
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
            [this, dialog](core::ThemePreference preference) {
                // The colour scheme goes first, so preview and widgets switch in
                // the same event-loop turn.
                applyAppearanceScheme(preference);
                themeManager_.setPreference(preference);
                settingsManager_.setThemePreference(preference);
                // A partially set preview pair is judged against the new theme.
                const core::PreviewPalette defaults =
                    core::defaultPreviewColours(themeManager_.theme());
                dialog->setDefaultColours(core::ColourTarget::Preview, defaults.background,
                                          defaults.text);
                // The editor inherits the new application palette, so its
                // defaults move with the theme as well; a partially set editor
                // pair is judged against the new background.
                const QPalette newEditorDefaults = sourceEditor_->defaultPalette();
                dialog->setDefaultColours(core::ColourTarget::Editor,
                                          newEditorDefaults.color(QPalette::Base),
                                          newEditorDefaults.color(QPalette::Text));
            });
    connect(dialog, &PreferencesDialog::autoSaveDelayChanged, this,
            [this](int milliseconds) {
                settingsManager_.setAutoSaveDelayMs(milliseconds);
                autoSaveController_->setInterval(settingsManager_.autoSaveDelayMs());
            });
    connect(dialog, &PreferencesDialog::previewDebounceChanged, this,
            [this](int milliseconds) {
                renderScheduler_.setDebounceInterval(milliseconds);
                settingsManager_.setPreviewDebounceMs(milliseconds);
            });
    connect(dialog, &PreferencesDialog::previewFontSizeChanged, this, [this](int pixels) {
        settingsManager_.setPreviewFontSize(pixels);
        previewWidget_->setFontSize(settingsManager_.previewFontSize());
    });
    connect(dialog, &PreferencesDialog::editorFontSizeChanged, this, [this](int points) {
        settingsManager_.setEditorFontSize(points);
        sourceEditor_->setFontSize(settingsManager_.editorFontSize());
    });
    connect(dialog, &PreferencesDialog::frontmatterDisplayChanged, this,
            [this](core::FrontmatterDisplay display) {
                settingsManager_.setFrontmatterDisplay(display);
                previewWidget_->setShowFrontmatter(display == core::FrontmatterDisplay::Collapsed);
            });
    dialog->setCheckForUpdates(settingsManager_.checkForUpdates());
    connect(dialog, &PreferencesDialog::checkForUpdatesChanged, this,
            &MainWindow::checkForUpdatesChanged);
    connect(dialog, &PreferencesDialog::customColoursChanged, this,
            [this](core::ColourTarget target, const core::CustomColours& colours) {
                settingsManager_.setCustomColours(target, colours);
                if (target == core::ColourTarget::Preview) {
                    previewWidget_->setCustomColours(colours);
                } else {
                    sourceEditor_->setCustomColours(colours);
                }
            });
    return dialog;
}

void MainWindow::showPreferences()
{
    PreferencesDialog* dialog = createPreferencesDialog();
    dialog->exec();
}

void MainWindow::applyAppearanceScheme(core::ThemePreference preference)
{
    if (applyingColourScheme_) {
        return;
    }
    // Requesting a scheme makes the platform emit colorSchemeChanged from inside
    // applyColourScheme; the rollback keeps the handler from recursing into a
    // second request while the preference is still the previous one.
    const QScopedValueRollback<bool> guard(applyingColourScheme_, true);
    applyColourScheme(preference);
}

void MainWindow::reapplyForcedColourScheme()
{
    const core::ThemePreference preference = themeManager_.preference();
    if (preference == core::ThemePreference::System) {
        return;
    }
    applyAppearanceScheme(preference);
}

widgets::ExplorerWidget* MainWindow::explorer() const noexcept
{
    return explorer_;
}

widgets::SidePanelWidget* MainWindow::sidePanel() const noexcept
{
    return sidePanel_;
}

widgets::SourceEditorWidget* MainWindow::sourceEditor() const noexcept
{
    return sourceEditor_;
}

widgets::PreviewWidget* MainWindow::previewWidget() const noexcept
{
    return previewWidget_;
}

core::AutoSaveController& MainWindow::autoSaveController() const noexcept
{
    return *autoSaveController_;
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

} // namespace trimark::ui
