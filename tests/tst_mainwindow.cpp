/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_mainwindow.cpp
 * @brief Tests for the MVP wiring of panels, layout, menus, settings and close handling.
 */
#include "app/Application.hpp"
#include "core/AutoSaveController.hpp"
#include "core/BuildInfo.hpp"
#include "core/ColourScheme.hpp"
#include "core/DocumentManager.hpp"
#include "core/LayoutState.hpp"
#include "core/RenderScheduler.hpp"
#include "core/SettingsManager.hpp"
#include "core/Theme.hpp"
#include "core/ThemeManager.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "ui/AboutDialog.hpp"
#include "ui/ApplicationAppearance.hpp"
#include "ui/IconProvider.hpp"
#include "ui/MainWindow.hpp"
#include "ui/PreferencesDialog.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/MarkdownFileFilterProxy.hpp"
#include "widgets/OutlineWidget.hpp"
#include "widgets/PreviewBridge.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SidePanelWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include "TestFiles.hpp"

#include <QAction>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QModelIndex>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QScrollBar>
#include <QString>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVariant>
#include <QWebEnginePage>
#include <QWebEngineUrlScheme>
#include <QWebEngineView>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <system_error>

using trimark::core::ColourTarget;
using trimark::core::CustomColours;
using trimark::core::isDark;
using trimark::core::LayoutMode;
using trimark::core::PanelId;
using trimark::core::ThemePreference;

namespace {

/** @brief Restores the application palette and colour scheme, also on failure. */
class ApplicationAppearanceGuard {
public:
    ~ApplicationAppearanceGuard()
    {
        QApplication::styleHints()->unsetColorScheme();
        QApplication::setPalette(original_);
    }

private:
    const QPalette original_ = QApplication::palette();
};

/** @brief The most opaque pixel of @p image, i.e. the drawn icon colour. */
[[nodiscard]] QColor strongestPixel(const QImage& image)
{
    QColor best;
    int bestAlpha = -1;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.alpha() > bestAlpha) {
                bestAlpha = pixel.alpha();
                best = pixel;
            }
        }
    }
    return best;
}

/** @brief True when @p first and @p second differ by at most @p tolerance per channel. */
[[nodiscard]] bool nearColour(const QColor& first, const QColor& second, int tolerance)
{
    return qAbs(first.red() - second.red()) <= tolerance
           && qAbs(first.green() - second.green()) <= tolerance
           && qAbs(first.blue() - second.blue()) <= tolerance;
}

} // namespace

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

    void switchesLayoutModesViaActions();
    void explorerChoiceIsRememberedPerSingleView();
    void explorerSwitchDrivesSplitModesAndToolbar();
    void resetLayoutClearsExplorerChoices();
    void unsavedTextSurvivesExplorerSwitch();
    void fullWidthPreviewActionPersists();
    void fullWidthPreviewEnabledOnlyWherePreviewIsVisible();
    void viewOptionActionsFollowTheSpecification();
    void swapAndResetRearrangeExistingPanels();
    void menusAndShortcutsFollowTheSpecification();
    void aboutDialogShowsVersionsAndNotices();
    void applicationWindowIconIsAvailable();
    void extensionCommandsAppearInMenu();
    void preferencesApplyImmediately();
    void preferencesDialogIsDeletedOnEscape();
    void frontmatterPreferenceReachesThePreviewImmediately();
    void previewFontSizePreferenceReachesThePreviewImmediately();
    void colourPreferencesReachOnlyTheirPanelAndPersist();
    void appearanceThemeReachesTheWholeWindow();
    void appearanceStoredDarkStartsDark();
    void appearanceKeepsCustomColoursOfTheirPanel();
    void appearanceThemeChangeUpdatesTheEditorDefaultsInTheOpenDialog();
    void appearanceReappliesTheForcedSchemeWhenTheSystemChanges();
    void editorFontSizePreferenceReachesTheEditorImmediately();
    void frontmatterNeverChangesTheDocument();
    void reloadAndCloseConfirmBeforeDiscarding();
    void restoresPersistedSessionOnNextStart();
    void sidePanelTabsShortcutsAndPersistence();
    void outlineFollowsTheDocument();
    void outlineActivationMovesPreviewAndSource();

    void newFileActionNeedsAnOpenFolder();
    void newFileToolbarButtonComesFirst();
    void newFileTargetFolderFollowsTheExplorerSelection();
    void newFileAsksAgainAfterAnInvalidName();
    void newFileCreatesSelectsAndOpensTheFile();
    void newFileRefusesAnExistingName();
    void newFileContextMenuCreatesInTheClickedFolder();
    void newFileContextMenuCancelCreatesNothing();
    void newFileContextMenuStaleFolderCreatesNothing();

    void trashAsksWithTheFileAndCancellingKeepsIt();
    void trashDialogNamesTheFileAndDefaultsToCancel();
    void trashFailureKeepsFileAndDocument();
    void trashingTheOpenDirtyDocumentClosesIt();
    void trashWhileTheDocumentIsBusyOnlyShowsTheMessage();
    void trashingASymlinkKeepsTheOpenTarget();
    void trashingASymlinkToAnOutsideFileMovesTheLink();
    void trashingTheOpenDocumentInAnotherCaseClosesIt();
    void trashingTheOpenSymlinkInAnotherCaseClosesIt();

    void statusBarShowsTheVersionPermanently();

    void saveAndSaveAsActionsFollowAvailability();
    void switchingFilesSavesFirst();
    void failedSaveBeforeSwitchHoldsTheSwitch();
    void closingSavesBeforeQuit();
    void closingWithFailedSaveOffersThreeWay();
    void dirtyTitleMarksUnsavedChanges();
    void externalChangeReloadsWithoutLocalChanges();
    void conflictReloadKeepsDiskAndResumesAutoSave();
    void conflictKeepMineWritesImmediately();
    void deletedFileKeepsContentAndExplicitSaveRecreates();
    void dropsOpenOneMarkdownFileAndSwitchRoot();
    void dropsRefuseFoldersMultipleAndOtherFiles();
    void dropsAreForwardedByEditorAndPreview();
    void externalFileOutsideRootSwitchesRootAndSelects();
    void externalFileInsideRootKeepsRoot();
    void externalFilesOpenTheFirstMarkdownFile();
    void externalFilesRejectInvalidPaths();
    void externalFileSavesPendingEditsFirst();
    void externalFileFailedSaveCancelKeepsDocumentAndRoot();
    void fileOpenEventOpensTheFile();
    void openFilesBringsTheWindowToFront();
    void saveAsAppendsSuffixAndSwitchesRoot();
    void onlyOneConflictDialogAtATime();

    void editsDuringSaveReachDiskBeforeSwitch();
    void editsDuringSaveReachDiskBeforeQuit();
    void saveAsAppendedSuffixAsksBeforeOverwriting();
    void removedFileIsNotRecreatedBySwitchOrQuit();
    void conflictDialogHasCancelAsDefaultAndEscape();
    void conflictCancelKeepsContentPausesAndReoffers();
    void realDropsOpenFilesFromEditorPreviewAndWindow();
    void conflictAndSaveFailureNeverNestDialogs();
    void conflictChoiceNeverActsOnAnotherDocument();
    void canonicalRootSurvivesSavingASymlinkedDocument();
    void cancelledSwitchAllowsClickingTheSameFileAgain();
    void preSaveConflictPausesAndOffersTheDialogOnce();
    void failedSaveBeforeSwitchCanSaveAs();

    void externalChangeDuringSaveAsIsOfferedAfterCancel();
    void externalChangeDuringSaveAsReloadsACleanDocument();
    void cancelledConflictDoesNotReofferTheSameDeferredHash();
    void doubleSaveDuringConflictShowsOneDialog();
    void deletingTheWindowInsideADialogDoesNotCrash();
    void loadPendingKeepsTheEditorReadOnlyAndQuitSavesNothing();
    void switchDuringLoadSupersedesTheLoad();
    void saveAndSaveAsActionsWaitForAPendingLoad();
    void confirmedSaveAsWritesTheCopyAndDropsTheDeferredChange();
    void confirmedSaveAsOnADirtyDocumentAsksNoConflict();
    void confirmedReloadDropsTheDeferredChange();
    void failedSaveAsReevaluatesTheDeferredChange();
    void automaticReloadKeepsTheEditorReadOnly();

private:
    [[nodiscard]] QModelIndex indexOfFile(const QString& fileName) const;
    void clickFile(const QString& fileName);
    void trashFile(const QString& fileName);
    void makeDirty(const QString& suffix);
    [[nodiscard]] QByteArray readBytes(const QString& path) const;
    void drainEvents(int milliseconds);
    [[nodiscard]] QVariant evalJs(QWebEnginePage* page, const QString& script,
                                  int timeoutMs = 15000);

    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QSettings> settings_;
    std::unique_ptr<ApplicationAppearanceGuard> appearanceGuard_;
    std::unique_ptr<trimark::app::Application> application_;
    QString markdown_;
    QString lastSaveError_;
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

    // Tests never touch the user's real settings: their own ini file instead.
    settings_ = std::make_unique<QSettings>(root + QStringLiteral("/trimark-settings.ini"),
                                            QSettings::IniFormat);
    appearanceGuard_ = std::make_unique<ApplicationAppearanceGuard>();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    QVERIFY(application_->mainWindow() != nullptr);
    application_->show();
    // No test except the auto-save ones relies on the timer: keep it from
    // writing in the background while a test waits for a watcher signal.
    application_->mainWindow()->autoSaveController().setInterval(60000);
    // No MainWindow test may ever reach the user's real trash: the injected
    // function fails instead of moving anything, and a confirmation that was
    // not set up by the test answers "no".
    application_->mainWindow()->setTrashFunction(
        [](const QString&, const QString&) -> std::expected<void, QString> {
            return std::unexpected(QStringLiteral("the real trash must not be used in tests"));
        });
    application_->mainWindow()->setTrashConfirmationHandler([](const QString&, bool) {
        return false;
    });
    // A dialog that a test does not expect would wait for an answer until the
    // test times out. Fail at once instead and name the reason.
    lastSaveError_.clear();
    connect(&application_->documentManager(),
            &trimark::core::DocumentManager::saveFailed, this,
            [this](const QString& message) { lastSaveError_ = message; });
    application_->mainWindow()->setSaveFailureHandler([this] {
        QTest::qFail(qPrintable(QStringLiteral("unexpected save failure dialog: ")
                                + lastSaveError_),
                     __FILE__, __LINE__);
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });
    application_->mainWindow()->setConflictHandler([] {
        QTest::qFail("unexpected conflict dialog", __FILE__, __LINE__);
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
}

void TestMainWindow::cleanup()
{
    application_.reset();
    appearanceGuard_.reset();
    settings_.reset();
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

void TestMainWindow::trashFile(const QString& fileName)
{
    trimark::widgets::ExplorerWidget* explorer = application_->mainWindow()->explorer();
    const QModelIndex index = indexOfFile(fileName);
    QVERIFY(index.isValid());
    const QRect rect = explorer->view()->visualRect(index);
    QVERIFY(rect.isValid());
    const std::unique_ptr<QMenu> menu = explorer->createContextMenu(rect.center());
    QVERIFY(menu != nullptr);
    const QList<QAction*> actions = menu->actions();
    for (QAction* action : actions) {
        if (action->objectName() == QStringLiteral("explorerTrashAction")) {
            action->trigger();
            return;
        }
    }
    QFAIL("the explorer context menu of a file has no \"Move to Trash\" entry");
}

void TestMainWindow::makeDirty(const QString& suffix){
    QPlainTextEdit* editor = application_->mainWindow()->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\n") + suffix);
    QTRY_VERIFY(application_->documentManager().isDirty());
}

QByteArray TestMainWindow::readBytes(const QString& path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return file.readAll();
}

void TestMainWindow::drainEvents(int milliseconds)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(milliseconds);
    loop.exec();
}

QVariant TestMainWindow::evalJs(QWebEnginePage* page, const QString& script, int timeoutMs)
{
    struct State {
        QVariant value;
    };

    if (page == nullptr) {
        return {};
    }
    auto loop = std::make_shared<QEventLoop>();
    auto state = std::make_shared<State>();
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, loop.get(), &QEventLoop::quit);
    page->runJavaScript(script, [loop, state](const QVariant& value) {
        state->value = value;
        loop->quit();
    });
    timer.start(timeoutMs);
    loop->exec();
    return state->value;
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
        window->previewWidget()->contentHtml().contains(QStringLiteral("user-content-hello")),
        20000);
    QVERIFY(window->previewWidget()->contentHtml().contains(QStringLiteral(">Hello</h1>")));
    QCOMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());
}

// mvp-reader-2-preview AC-2: re-selecting the open file does not discard unsaved edits.
void TestMainWindow::reselectingOpenFileKeepsUnsavedEdits()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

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
    // The file system model populates asynchronously; fetch the row from the
    // view right before activating it instead of keeping an older index.
    const QModelIndex index = indexOfFile(QStringLiteral("note.md"));
    QVERIFY(index.isValid());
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

    QFile::setPermissions(locked, QFileDevice::Permissions());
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

// mvp-reader-3-layout AC-1: the layout actions switch single, two and three panel
// modes and a hidden panel keeps its content.
void TestMainWindow::switchesLayoutModesViaActions()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    auto* previewOnly = window->findChild<QAction*>(QStringLiteral("actionPreviewOnly"));
    auto* sourceOnly = window->findChild<QAction*>(QStringLiteral("actionSourceOnly"));
    auto* explorerOnly = window->findChild<QAction*>(QStringLiteral("actionExplorerOnly"));
    auto* twoPanel = window->findChild<QAction*>(QStringLiteral("actionTwoPanel"));
    auto* threePanel = window->findChild<QAction*>(QStringLiteral("actionThreePanel"));
    QVERIFY(previewOnly != nullptr);
    QVERIFY(sourceOnly != nullptr);
    QVERIFY(explorerOnly != nullptr);
    QVERIFY(twoPanel != nullptr);
    QVERIFY(threePanel != nullptr);

    previewOnly->trigger();
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(window->previewWidget()->isVisible());
    QVERIFY(!window->sourceEditor()->isVisible());
    QVERIFY(previewOnly->isChecked());

    sourceOnly->trigger();
    QVERIFY(!window->previewWidget()->isVisible());
    QVERIFY(window->sourceEditor()->isVisible());
    QVERIFY(sourceOnly->isChecked());
    QCOMPARE(window->layoutState().mode, LayoutMode::SourceOnly);

    explorerOnly->trigger();
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(!window->sourceEditor()->isVisible());
    QVERIFY(explorerOnly->isChecked());

    twoPanel->trigger();
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(window->previewWidget()->isVisible());
    QVERIFY(window->sourceEditor()->isVisible());
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewSource);

    threePanel->trigger();
    QVERIFY(window->explorer()->isVisible());
    QCOMPARE(window->layoutState().mode, LayoutMode::All);
    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
}

// view-options AC-1: Preview only and Source only each remember their own
// Explorer choice while switching views, and the switch shows the right state.
void TestMainWindow::explorerChoiceIsRememberedPerSingleView()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* previewOnly = window->findChild<QAction*>(QStringLiteral("actionPreviewOnly"));
    auto* sourceOnly = window->findChild<QAction*>(QStringLiteral("actionSourceOnly"));
    auto* toggleExplorer = window->findChild<QAction*>(QStringLiteral("actionToggleExplorer"));
    QVERIFY(previewOnly != nullptr);
    QVERIFY(sourceOnly != nullptr);
    QVERIFY(toggleExplorer != nullptr);

    // Both single views start without the Explorer.
    previewOnly->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewOnly);
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());
    sourceOnly->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::SourceOnly);
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());
    QVERIFY(!window->layoutState().explorerWithPreview);
    QVERIFY(!window->layoutState().explorerWithSource);

    previewOnly->trigger();
    toggleExplorer->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewOnly);
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());
    QVERIFY(window->layoutState().explorerWithPreview);
    QVERIFY(!window->layoutState().explorerWithSource);

    sourceOnly->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::SourceOnly);
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());

    toggleExplorer->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::SourceOnly);
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());
    QVERIFY(window->layoutState().explorerWithPreview);
    QVERIFY(window->layoutState().explorerWithSource);

    previewOnly->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewOnly);
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());

    toggleExplorer->trigger();
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());
    QVERIFY(!window->layoutState().explorerWithPreview);
    QVERIFY(window->layoutState().explorerWithSource);

    sourceOnly->trigger();
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());

    previewOnly->trigger();
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());
}

// view-options AC-2: switching the Explorer in Preview+Source goes to Three
// Panel and back, updates both the mode actions and their toolbar buttons,
// and the switch is checked and disabled in Explorer only.
void TestMainWindow::explorerSwitchDrivesSplitModesAndToolbar()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* twoPanel = window->findChild<QAction*>(QStringLiteral("actionTwoPanel"));
    auto* threePanel = window->findChild<QAction*>(QStringLiteral("actionThreePanel"));
    auto* explorerOnly = window->findChild<QAction*>(QStringLiteral("actionExplorerOnly"));
    auto* toggleExplorer = window->findChild<QAction*>(QStringLiteral("actionToggleExplorer"));
    auto* toolBar = window->findChild<QToolBar*>(QStringLiteral("mainToolBar"));
    QVERIFY(twoPanel != nullptr);
    QVERIFY(threePanel != nullptr);
    QVERIFY(explorerOnly != nullptr);
    QVERIFY(toggleExplorer != nullptr);
    QVERIFY(toolBar != nullptr);

    auto* twoPanelButton = qobject_cast<QToolButton*>(toolBar->widgetForAction(twoPanel));
    auto* threePanelButton = qobject_cast<QToolButton*>(toolBar->widgetForAction(threePanel));
    auto* explorerButton = qobject_cast<QToolButton*>(toolBar->widgetForAction(toggleExplorer));
    QVERIFY(twoPanelButton != nullptr);
    QVERIFY(threePanelButton != nullptr);
    QVERIFY(explorerButton != nullptr);

    twoPanel->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewSource);
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());
    QVERIFY(toggleExplorer->isEnabled());
    QVERIFY(twoPanel->isChecked());
    QVERIFY(!threePanel->isChecked());
    QVERIFY(twoPanelButton->isChecked());
    QVERIFY(!threePanelButton->isChecked());
    QVERIFY(!explorerButton->isChecked());

    toggleExplorer->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::All);
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());
    QVERIFY(!twoPanel->isChecked());
    QVERIFY(threePanel->isChecked());
    QVERIFY(!twoPanelButton->isChecked());
    QVERIFY(threePanelButton->isChecked());
    QVERIFY(explorerButton->isChecked());

    toggleExplorer->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewSource);
    QVERIFY(!window->explorer()->isVisible());
    QVERIFY(!toggleExplorer->isChecked());
    QVERIFY(twoPanel->isChecked());
    QVERIFY(!threePanel->isChecked());
    QVERIFY(twoPanelButton->isChecked());
    QVERIFY(!threePanelButton->isChecked());
    QVERIFY(!explorerButton->isChecked());

    explorerOnly->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::ExplorerOnly);
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());
    QVERIFY(!toggleExplorer->isEnabled());
    QVERIFY(explorerButton->isChecked());
}

// view-options AC-3: Reset Layout clears both per-view Explorer choices and
// returns to the default three-panel layout.
void TestMainWindow::resetLayoutClearsExplorerChoices()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* previewOnly = window->findChild<QAction*>(QStringLiteral("actionPreviewOnly"));
    auto* sourceOnly = window->findChild<QAction*>(QStringLiteral("actionSourceOnly"));
    auto* toggleExplorer = window->findChild<QAction*>(QStringLiteral("actionToggleExplorer"));
    auto* resetLayout = window->findChild<QAction*>(QStringLiteral("actionResetLayout"));
    QVERIFY(previewOnly != nullptr);
    QVERIFY(sourceOnly != nullptr);
    QVERIFY(toggleExplorer != nullptr);
    QVERIFY(resetLayout != nullptr);

    previewOnly->trigger();
    toggleExplorer->trigger();
    sourceOnly->trigger();
    toggleExplorer->trigger();
    QVERIFY(window->layoutState().explorerWithPreview);
    QVERIFY(window->layoutState().explorerWithSource);

    resetLayout->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::All);
    QVERIFY(!window->layoutState().explorerWithPreview);
    QVERIFY(!window->layoutState().explorerWithSource);
    QVERIFY(window->explorer()->isVisible());
    QVERIFY(toggleExplorer->isChecked());
    QVERIFY(toggleExplorer->isEnabled());
}

// view-options AC-4: showing and hiding the Explorer keeps unsaved text in the
// editor and leaves the document dirty.
void TestMainWindow::unsavedTextSurvivesExplorerSwitch()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved explorer"));
    const QString edited = window->sourceEditor()->text();

    auto* previewOnly = window->findChild<QAction*>(QStringLiteral("actionPreviewOnly"));
    auto* sourceOnly = window->findChild<QAction*>(QStringLiteral("actionSourceOnly"));
    auto* toggleExplorer = window->findChild<QAction*>(QStringLiteral("actionToggleExplorer"));
    auto* threePanel = window->findChild<QAction*>(QStringLiteral("actionThreePanel"));
    QVERIFY(previewOnly != nullptr);
    QVERIFY(sourceOnly != nullptr);
    QVERIFY(toggleExplorer != nullptr);
    QVERIFY(threePanel != nullptr);

    previewOnly->trigger();
    QCOMPARE(window->sourceEditor()->text(), edited);
    toggleExplorer->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewOnly);
    QVERIFY(window->explorer()->isVisible());
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());

    toggleExplorer->trigger();
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());

    sourceOnly->trigger();
    toggleExplorer->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::SourceOnly);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());

    threePanel->trigger();
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());
}

// view-options AC-5: the full-width preview action stores its choice in
// preview/fullWidth, reaches the preview bridge and is restored on next start.
void TestMainWindow::fullWidthPreviewActionPersists()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* fullWidth = window->findChild<QAction*>(QStringLiteral("actionFullWidthPreview"));
    QVERIFY(fullWidth != nullptr);
    QVERIFY(fullWidth->isCheckable());
    QVERIFY(!fullWidth->isChecked());
    QCOMPARE(application_->settingsManager().previewFullWidth(), false);
    QCOMPARE(window->previewWidget()->bridge()->property("fullWidth").toBool(), false);

    fullWidth->trigger();
    QVERIFY(fullWidth->isChecked());
    QCOMPARE(settings_->value(QStringLiteral("preview/fullWidth")).toBool(), true);
    QCOMPARE(window->previewWidget()->bridge()->property("fullWidth").toBool(), true);

    fullWidth->trigger();
    QVERIFY(!fullWidth->isChecked());
    QCOMPARE(settings_->value(QStringLiteral("preview/fullWidth")).toBool(), false);
    QCOMPARE(window->previewWidget()->bridge()->property("fullWidth").toBool(), false);

    fullWidth->trigger();
    QVERIFY(fullWidth->isChecked());
    QCOMPARE(settings_->value(QStringLiteral("preview/fullWidth")).toBool(), true);

    window->close();
    settings_->sync();
    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    trimark::ui::MainWindow* restored = application_->mainWindow();
    auto* restoredAction =
        restored->findChild<QAction*>(QStringLiteral("actionFullWidthPreview"));
    QVERIFY(restoredAction != nullptr);
    QVERIFY(restoredAction->isChecked());
    QCOMPARE(application_->settingsManager().previewFullWidth(), true);
    QCOMPARE(restored->previewWidget()->bridge()->property("fullWidth").toBool(), true);
}

// view-options AC-5: the full-width switch is disabled in Source only and
// Explorer only, and enabled in every view that shows the preview.
void TestMainWindow::fullWidthPreviewEnabledOnlyWherePreviewIsVisible()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* fullWidth = window->findChild<QAction*>(QStringLiteral("actionFullWidthPreview"));
    auto* explorerOnly = window->findChild<QAction*>(QStringLiteral("actionExplorerOnly"));
    auto* previewOnly = window->findChild<QAction*>(QStringLiteral("actionPreviewOnly"));
    auto* sourceOnly = window->findChild<QAction*>(QStringLiteral("actionSourceOnly"));
    auto* twoPanel = window->findChild<QAction*>(QStringLiteral("actionTwoPanel"));
    auto* threePanel = window->findChild<QAction*>(QStringLiteral("actionThreePanel"));
    QVERIFY(fullWidth != nullptr);
    QVERIFY(explorerOnly != nullptr);
    QVERIFY(previewOnly != nullptr);
    QVERIFY(sourceOnly != nullptr);
    QVERIFY(twoPanel != nullptr);
    QVERIFY(threePanel != nullptr);

    QVERIFY(fullWidth->isEnabled());
    twoPanel->trigger();
    QVERIFY(fullWidth->isEnabled());
    explorerOnly->trigger();
    QVERIFY(!fullWidth->isEnabled());
    previewOnly->trigger();
    QVERIFY(fullWidth->isEnabled());
    sourceOnly->trigger();
    QVERIFY(!fullWidth->isEnabled());
    threePanel->trigger();
    QVERIFY(fullWidth->isEnabled());
}

// view-options AC-6: the Preview+Source and switch actions carry the specified
// source texts, shortcuts and icons, appear in the View menu and toolbar, and
// no shortcut is assigned twice in the window.
void TestMainWindow::viewOptionActionsFollowTheSpecification()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* twoPanel = window->findChild<QAction*>(QStringLiteral("actionTwoPanel"));
    auto* toggleExplorer = window->findChild<QAction*>(QStringLiteral("actionToggleExplorer"));
    auto* fullWidth = window->findChild<QAction*>(QStringLiteral("actionFullWidthPreview"));
    auto* viewMenu = window->findChild<QMenu*>(QStringLiteral("menuView"));
    auto* toolBar = window->findChild<QToolBar*>(QStringLiteral("mainToolBar"));
    QVERIFY(twoPanel != nullptr);
    QVERIFY(toggleExplorer != nullptr);
    QVERIFY(fullWidth != nullptr);
    QVERIFY(viewMenu != nullptr);
    QVERIFY(toolBar != nullptr);

    // The application installs the translator of the system locale.
    const auto translated = [](const char* source) {
        return QCoreApplication::translate("trimark::ui::MainWindow", source);
    };
    QCOMPARE(twoPanel->text(), translated("&Preview+Source"));
    QCOMPARE(toggleExplorer->text(), translated("E&xplorer"));
    QCOMPARE(fullWidth->text(), translated("Full-&Width Preview"));
    QCOMPARE(toggleExplorer->shortcut(), QKeySequence(QStringLiteral("Ctrl+9")));
    QCOMPARE(fullWidth->shortcut(), QKeySequence(QStringLiteral("Ctrl+0")));
    QVERIFY(!toggleExplorer->icon().isNull());
    QVERIFY(!fullWidth->icon().isNull());

    const QList<QAction*> viewActions = viewMenu->actions();
    QVERIFY(viewActions.contains(toggleExplorer));
    QVERIFY(viewActions.contains(fullWidth));
    const QList<QAction*> toolBarActions = toolBar->actions();
    QVERIFY(toolBarActions.contains(toggleExplorer));
    QVERIFY(toolBarActions.contains(fullWidth));

    QHash<QString, QString> seen;
    QStringList duplicates;
    const QList<QAction*> allActions = window->findChildren<QAction*>();
    for (QAction* action : allActions) {
        const QList<QKeySequence> shortcuts = action->shortcuts();
        for (const QKeySequence& sequence : shortcuts) {
            if (sequence.isEmpty()) {
                continue;
            }
            const QString key = sequence.toString(QKeySequence::PortableText);
            if (seen.contains(key)) {
                duplicates.append(QStringLiteral("%1: %2 and %3")
                                      .arg(key, seen.value(key), action->objectName()));
            } else {
                seen.insert(key, action->objectName());
            }
        }
    }
    QVERIFY2(duplicates.isEmpty(), qPrintable(duplicates.join(QStringLiteral("; "))));
    QVERIFY(seen.contains(QStringLiteral("Ctrl+9")));
    QVERIFY(seen.contains(QStringLiteral("Ctrl+0")));
}

// mvp-reader-3-layout AC-2: Swap and Reset rearrange the existing panel widgets.
void TestMainWindow::swapAndResetRearrangeExistingPanels()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    QWidget* explorer = window->sidePanel();
    QWidget* preview = window->previewWidget();
    QWidget* source = window->sourceEditor();

    auto* swap = window->findChild<QAction*>(QStringLiteral("actionSwap"));
    auto* reset = window->findChild<QAction*>(QStringLiteral("actionResetLayout"));
    QVERIFY(swap != nullptr);
    QVERIFY(reset != nullptr);

    QCOMPARE(window->splitter()->widget(0), explorer);
    QCOMPARE(window->splitter()->widget(1), preview);
    QCOMPARE(window->splitter()->widget(2), source);

    swap->trigger();
    QCOMPARE(window->splitter()->widget(0), explorer);
    QCOMPARE(window->splitter()->widget(1), source);
    QCOMPARE(window->splitter()->widget(2), preview);
    QCOMPARE(window->explorer(), window->sidePanel()->explorer());
    QCOMPARE(window->sourceEditor(), source);

    reset->trigger();
    QCOMPARE(window->splitter()->widget(0), explorer);
    QCOMPARE(window->splitter()->widget(1), preview);
    QCOMPARE(window->splitter()->widget(2), source);

    // In single-panel mode, Swap toggles Preview-only and Source-only.
    window->setLayoutMode(LayoutMode::PreviewOnly);
    swap->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::SourceOnly);
    QVERIFY(window->sourceEditor()->isVisible());
    QVERIFY(!window->previewWidget()->isVisible());
}

// mvp-reader-3-layout AC-4: the menus exist and the shortcuts follow the shared
// architecture, including the Ctrl+R fallback next to Refresh.
void TestMainWindow::menusAndShortcutsFollowTheSpecification()
{
    trimark::ui::MainWindow* window = application_->mainWindow();

    QVERIFY(window->findChild<QMenu*>(QStringLiteral("menuFile")) != nullptr);
    QVERIFY(window->findChild<QMenu*>(QStringLiteral("menuView")) != nullptr);
    QVERIFY(window->findChild<QMenu*>(QStringLiteral("menuSettings")) != nullptr);
    QVERIFY(window->findChild<QMenu*>(QStringLiteral("menuHelp")) != nullptr);
    QVERIFY(window->findChild<QMenu*>(QStringLiteral("menuSinglePanel")) != nullptr);

    const auto action = [window](const char* name) {
        return window->findChild<QAction*>(QString::fromLatin1(name));
    };

    QVERIFY(action("actionOpenFolder") != nullptr);
    QVERIFY(!action("actionOpenFolder")->shortcut().isEmpty());
    QVERIFY(action("actionExit") != nullptr);
    QVERIFY(!action("actionExit")->shortcut().isEmpty());
    QCOMPARE(action("actionExit")->menuRole(), QAction::QuitRole);
    QVERIFY(action("actionPreferences") != nullptr);
    QVERIFY(!action("actionPreferences")->shortcut().isEmpty());
    QCOMPARE(action("actionPreferences")->menuRole(), QAction::PreferencesRole);
    QVERIFY(action("actionAbout") != nullptr);
    QCOMPARE(action("actionAbout")->menuRole(), QAction::AboutRole);
    QVERIFY(action("actionReload")->shortcuts().contains(QKeySequence(QStringLiteral("Ctrl+R"))));

    QCOMPARE(action("actionExplorerOnly")->shortcut(), QKeySequence(QStringLiteral("Ctrl+1")));
    QCOMPARE(action("actionPreviewOnly")->shortcut(), QKeySequence(QStringLiteral("Ctrl+2")));
    QCOMPARE(action("actionSourceOnly")->shortcut(), QKeySequence(QStringLiteral("Ctrl+3")));
    QCOMPARE(action("actionTwoPanel")->shortcut(), QKeySequence(QStringLiteral("Ctrl+4")));
    QCOMPARE(action("actionThreePanel")->shortcut(), QKeySequence(QStringLiteral("Ctrl+5")));
    QCOMPARE(action("actionSwap")->shortcut(), QKeySequence(QStringLiteral("Ctrl+6")));
}

// mvp-reader-3-layout AC-4: About shows the TriMark, Qt and cmark-gfm versions
// and the bundled third-party notices.
void TestMainWindow::aboutDialogShowsVersionsAndNotices()
{
    trimark::ui::AboutDialog dialog;
    auto* versions = dialog.findChild<QLabel*>(QStringLiteral("aboutVersionsLabel"));
    QVERIFY(versions != nullptr);

    const QString text = versions->text();
    QVERIFY(text.contains(trimark::core::applicationVersion()));
    QVERIFY(text.contains(trimark::core::qtRuntimeVersion()));
    QVERIFY(text.contains(trimark::core::cmarkGfmVersion()));

    const QString notices = dialog.noticesText();
    QVERIFY(notices.contains(QStringLiteral("cmark-gfm")));
    QVERIFY(notices.contains(QStringLiteral("LGPLv3")));
}

// app-icon AC-4: the start-up path sets the application window icon from the
// committed PNG sizes, so the window, the task bar and the About dialog have one.
void TestMainWindow::applicationWindowIconIsAvailable()
{
    const QIcon icon = QApplication::windowIcon();
    QVERIFY(!icon.isNull());
    const QList<QSize> sizes = icon.availableSizes();
    for (const int expected : {16, 32, 48, 64, 128, 256, 512}) {
        QVERIFY2(sizes.contains(QSize(expected, expected)),
                 qPrintable(QString::number(expected)));
    }
    QCOMPARE(application_->mainWindow()->windowIcon().availableSizes(), sizes);
}

// mvp-reader-3-layout AC-6: registered extension commands appear as actions and
// trigger their callback; without commands there is no Extensions menu.
void TestMainWindow::extensionCommandsAppearInMenu()
{
    QVERIFY(application_->mainWindow()->extensionsMenu() == nullptr);

    trimark::core::DocumentManager documentManager;
    trimark::core::RenderScheduler renderScheduler;
    trimark::core::ThemeManager themeManager;
    trimark::core::SettingsManager settingsManager(*settings_);
    trimark::core::ExtensionRegistry registry;

    int triggered = 0;
    trimark::ext::Command command;
    command.id = QStringLiteral("test");
    command.text = QStringLiteral("Test Command");
    command.iconName = QStringLiteral("reload");
    command.shortcut = QKeySequence(QStringLiteral("Ctrl+Shift+T"));
    command.trigger = [&triggered] { ++triggered; };
    registry.registerCommand(command);

    trimark::ui::MainWindow window(documentManager, renderScheduler, themeManager, registry,
                                   settingsManager);
    QMenu* menu = window.findChild<QMenu*>(QStringLiteral("menuExtensions"));
    QVERIFY(menu != nullptr);

    auto* action = menu->findChild<QAction*>(QStringLiteral("extensionAction_test"));
    QVERIFY(action != nullptr);
    QCOMPARE(action->text(), QStringLiteral("Test Command"));
    QCOMPARE(action->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    QVERIFY(!action->icon().isNull());

    action->trigger();
    QCOMPARE(triggered, 1);
}

// mvp-reader-3-layout AC-7: dialog edits take effect immediately and persist.
void TestMainWindow::preferencesApplyImmediately()
{
    trimark::ui::MainWindow* window = application_->mainWindow();

    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);

    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);
    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Dark)));
    QCOMPARE(application_->themeManager().preference(), ThemePreference::Dark);
    QCOMPARE(settings_->value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("dark"));

    auto* debounce = dialog->findChild<QSpinBox*>(QStringLiteral("previewDebounceSpin"));
    QVERIFY(debounce != nullptr);
    debounce->setValue(450);
    QCOMPARE(application_->renderScheduler().debounceInterval(), 450);
    QCOMPARE(application_->settingsManager().previewDebounceMs(), 450);

    auto* autoSave = dialog->findChild<QSpinBox*>(QStringLiteral("autoSaveDelaySpin"));
    QVERIFY(autoSave != nullptr);
    autoSave->setValue(4500);
    QCOMPARE(application_->settingsManager().autoSaveDelayMs(), 4500);

    auto* firstPanel = dialog->findChild<QComboBox*>(QStringLiteral("orderCombo1"));
    QVERIFY(firstPanel != nullptr);
    firstPanel->setCurrentIndex(firstPanel->findData(QStringLiteral("source")));
    QCOMPARE(window->layoutState().order[0], PanelId::Source);
    QCOMPARE(window->layoutState().mode, LayoutMode::All);
    QVERIFY(trimark::core::isValidOrder(window->layoutState().order));

    dialog->close();
}

// preview-polish AC-2: the front matter choice applies to the open preview at
// once and is persisted.
void TestMainWindow::frontmatterPreferenceReachesThePreviewImmediately()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);

    auto* frontmatter = dialog->findChild<QComboBox*>(QStringLiteral("frontmatterCombo"));
    QVERIFY(frontmatter != nullptr);
    QCOMPARE(application_->settingsManager().frontmatterDisplay(),
             trimark::core::FrontmatterDisplay::Collapsed);
    QCOMPARE(window->previewWidget()->bridge()->property("showFrontmatter").toBool(), true);

    frontmatter->setCurrentIndex(
        frontmatter->findData(static_cast<int>(trimark::core::FrontmatterDisplay::Hidden)));
    QCOMPARE(settings_->value(QStringLiteral("preview/frontmatter")).toString(),
             QStringLiteral("hidden"));
    QCOMPARE(window->previewWidget()->bridge()->property("showFrontmatter").toBool(), false);

    frontmatter->setCurrentIndex(
        frontmatter->findData(static_cast<int>(trimark::core::FrontmatterDisplay::Collapsed)));
    QCOMPARE(window->previewWidget()->bridge()->property("showFrontmatter").toBool(), true);
    dialog->close();
}

// preview-polish AC-5: the font size choice reaches the open preview at once and
// stays in its documented range.
void TestMainWindow::previewFontSizePreferenceReachesThePreviewImmediately()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);

    auto* fontSize = dialog->findChild<QSpinBox*>(QStringLiteral("previewFontSizeSpin"));
    QVERIFY(fontSize != nullptr);
    QCOMPARE(window->previewWidget()->bridge()->property("fontSize").toInt(),
             trimark::core::SettingsManager::kPreviewFontSizeDefault);

    fontSize->setValue(21);
    QCOMPARE(settings_->value(QStringLiteral("preview/fontSizePx")).toInt(), 21);
    QCOMPARE(window->previewWidget()->bridge()->property("fontSize").toInt(), 21);

    fontSize->setValue(99);
    QCOMPARE(settings_->value(QStringLiteral("preview/fontSizePx")).toInt(),
             trimark::core::SettingsManager::kPreviewFontSizeMax);
    QCOMPARE(window->previewWidget()->bridge()->property("fontSize").toInt(),
             trimark::core::SettingsManager::kPreviewFontSizeMax);
    dialog->close();
}

// custom-colours AC-2 AC-9: a dialog choice reaches only its own panel, is
// persisted under colours/* and is restored for both panels on the next start.
void TestMainWindow::colourPreferencesReachOnlyTheirPanelAndPersist()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);

    QVERIFY(application_->settingsManager().customColours(ColourTarget::Preview).isEmpty());
    QVERIFY(window->previewWidget()->bridge()->property("colours").toMap().isEmpty());
    const QColor editorBase = window->sourceEditor()->editor()->palette().color(QPalette::Base);

    CustomColours preview;
    preview.background = QColor(0x00, 0x00, 0x00);
    preview.text = QColor(0x00, 0xff, 0x00);
    Q_EMIT dialog->customColoursChanged(ColourTarget::Preview, preview);

    QCOMPARE(settings_->value(QStringLiteral("colours/previewBackground")).toString(),
             QStringLiteral("#000000"));
    QCOMPARE(settings_->value(QStringLiteral("colours/previewText")).toString(),
             QStringLiteral("#00ff00"));
    QCOMPARE(window->previewWidget()->bridge()->property("colours").toMap()
                 .value(QStringLiteral("background"))
                 .toString(),
             QStringLiteral("#000000"));
    // The editor keeps its palette; the preview change never touches it.
    QCOMPARE(window->sourceEditor()->editor()->palette().color(QPalette::Base), editorBase);

    CustomColours editor;
    editor.background = QColor(0x20, 0x20, 0x20);
    editor.text = QColor(0xf0, 0xf0, 0xf0);
    Q_EMIT dialog->customColoursChanged(ColourTarget::Editor, editor);

    QCOMPARE(settings_->value(QStringLiteral("colours/editorBackground")).toString(),
             QStringLiteral("#202020"));
    QCOMPARE(window->sourceEditor()->editor()->palette().color(QPalette::Base),
             QColor(0x20, 0x20, 0x20));
    // The preview keeps its colours; the editor change never touches it.
    QCOMPARE(window->previewWidget()->bridge()->property("colours").toMap()
                 .value(QStringLiteral("background"))
                 .toString(),
             QStringLiteral("#000000"));

    dialog->close();
    window->close();
    settings_->sync();

    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    trimark::ui::MainWindow* restored = application_->mainWindow();
    QCOMPARE(restored->sourceEditor()->editor()->palette().color(QPalette::Base),
             QColor(0x20, 0x20, 0x20));
    QCOMPARE(restored->previewWidget()->bridge()->property("colours").toMap()
                 .value(QStringLiteral("background"))
                 .toString(),
             QStringLiteral("#000000"));
}

// appearance AC-1 AC-3: "Dark" switches the application palette, the Explorer,
// the Contents tab and the source editor to dark, the preview uses the dark
// GitHub theme and the choice is persisted; "Light" switches them back and
// "System" leaves the original palette and scheme in place.
void TestMainWindow::appearanceThemeReachesTheWholeWindow()
{
    const QPalette original = QApplication::palette();
    const Qt::ColorScheme originalScheme = QApplication::styleHints()->colorScheme();

    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Dark)));
    QCOMPARE(settings_->value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("dark"));
    QVERIFY(isDark(QApplication::palette().color(QPalette::Window)));
    QVERIFY(isDark(QApplication::palette().color(QPalette::Base)));
    QVERIFY(!isDark(QApplication::palette().color(QPalette::Text)));
    QTRY_VERIFY(isDark(window->explorer()->palette().color(QPalette::Base)));
    QTRY_VERIFY(isDark(window->sidePanel()->outlineWidget()->palette().color(QPalette::Base)));
    QTRY_VERIFY(isDark(window->sourceEditor()->editor()->palette().color(QPalette::Base)));
    QTRY_VERIFY(!isDark(window->sourceEditor()->editor()->palette().color(QPalette::Text)));
    QString styles = window->previewWidget()->styleUrls().join(QLatin1Char(' '));
    QVERIFY(styles.contains(QStringLiteral("github-markdown-dark.css")));
    QVERIFY(!styles.contains(QStringLiteral("github-markdown-light.css")));

    // Icons are painted from the palette, so they stay visible in the dark scheme.
    // The toolbar draws the action's own icon, which must recolour itself.
    QAction* reloadAction = window->findChild<QAction*>(QStringLiteral("actionReload"));
    QVERIFY(reloadAction != nullptr);
    const QColor darkWindowText =
        QApplication::palette().color(QPalette::Active, QPalette::WindowText);
    const QImage darkIcon = reloadAction->icon().pixmap(QSize(24, 24)).toImage();
    QVERIFY(nearColour(strongestPixel(darkIcon), darkWindowText, 10));

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Light)));
    QCOMPARE(settings_->value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("light"));
    QVERIFY(!isDark(QApplication::palette().color(QPalette::Window)));
    QTRY_VERIFY(!isDark(window->explorer()->palette().color(QPalette::Base)));
    QTRY_VERIFY(!isDark(window->sidePanel()->outlineWidget()->palette().color(QPalette::Base)));
    QTRY_VERIFY(!isDark(window->sourceEditor()->editor()->palette().color(QPalette::Base)));
    QTRY_VERIFY(isDark(window->sourceEditor()->editor()->palette().color(QPalette::Text)));
    styles = window->previewWidget()->styleUrls().join(QLatin1Char(' '));
    QVERIFY(styles.contains(QStringLiteral("github-markdown-light.css")));
    QVERIFY(!styles.contains(QStringLiteral("github-markdown-dark.css")));

    const QColor lightWindowText =
        QApplication::palette().color(QPalette::Active, QPalette::WindowText);
    const QImage lightIcon = reloadAction->icon().pixmap(QSize(24, 24)).toImage();
    QVERIFY(nearColour(strongestPixel(lightIcon), lightWindowText, 10));

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::System)));
    QCOMPARE(settings_->value(QStringLiteral("appearance/theme")).toString(),
             QStringLiteral("system"));
    QVERIFY(QApplication::palette() == original);
    QVERIFY(QApplication::styleHints()->colorScheme() == originalScheme);
    const bool systemDark =
        application_->themeManager().theme() == trimark::core::Theme::Dark;
    styles = window->previewWidget()->styleUrls().join(QLatin1Char(' '));
    QVERIFY(styles.contains(systemDark ? QStringLiteral("github-markdown-dark.css")
                                       : QStringLiteral("github-markdown-light.css")));

    dialog->close();
}

// appearance AC-1 AC-2: a fresh window starts dark when the stored preference is
// dark, even though the platform palette and colour scheme are unthemed. Removing
// the start-up call in MainWindow would leave the window light.
void TestMainWindow::appearanceStoredDarkStartsDark()
{
    const QPalette original = QApplication::palette();
    QApplication::styleHints()->unsetColorScheme();
    QApplication::setPalette(original);

    trimark::ui::MainWindow* window = application_->mainWindow();
    window->close();
    settings_->setValue(QStringLiteral("appearance/theme"), QStringLiteral("dark"));
    settings_->sync();

    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    QVERIFY(application_->mainWindow() != nullptr);
    application_->show();

    trimark::ui::MainWindow* restarted = application_->mainWindow();
    QTRY_VERIFY(isDark(QApplication::palette().color(QPalette::Window)));
    QTRY_VERIFY(isDark(QApplication::palette().color(QPalette::Base)));
    QTRY_VERIFY(isDark(restarted->explorer()->palette().color(QPalette::Base)));
    QTRY_VERIFY(isDark(restarted->sidePanel()->outlineWidget()->palette().color(QPalette::Base)));
    QTRY_VERIFY(isDark(restarted->sourceEditor()->editor()->palette().color(QPalette::Base)));
    QCOMPARE(application_->themeManager().theme(), trimark::core::Theme::Dark);
}

// appearance AC-4: a panel without custom colours follows the chosen theme, a
// partially set editor choice takes only its missing colour from the new theme,
// and custom preview colours survive the switch unchanged.
void TestMainWindow::appearanceKeepsCustomColoursOfTheirPanel()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Light)));
    QPlainTextEdit* editor = window->sourceEditor()->editor();
    QVERIFY(!isDark(editor->palette().color(QPalette::Base)));

    // Only the editor text is custom; the background follows the theme.
    CustomColours partial;
    partial.text = QColor(0xff, 0x00, 0xff);
    Q_EMIT dialog->customColoursChanged(ColourTarget::Editor, partial);
    QCOMPARE(editor->palette().color(QPalette::Text), QColor(0xff, 0x00, 0xff));

    CustomColours preview;
    preview.background = QColor(0x00, 0x00, 0x00);
    preview.text = QColor(0x00, 0xff, 0x00);
    Q_EMIT dialog->customColoursChanged(ColourTarget::Preview, preview);
    const QVariantMap previewColours =
        window->previewWidget()->bridge()->property("colours").toMap();
    QCOMPARE(previewColours.value(QStringLiteral("background")).toString(),
             QStringLiteral("#000000"));

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Dark)));
    QTRY_VERIFY(isDark(editor->palette().color(QPalette::Base)));
    QCOMPARE(editor->palette().color(QPalette::Text), QColor(0xff, 0x00, 0xff));
    QVERIFY(window->previewWidget()->bridge()->property("colours").toMap() == previewColours);
    QVERIFY(window->previewWidget()->styleUrls().join(QLatin1Char(' '))
                .contains(QStringLiteral("github-markdown-dark.css")));

    // A reset panel follows the theme again instead of keeping the old default.
    Q_EMIT dialog->customColoursChanged(ColourTarget::Editor, CustomColours{});
    QTRY_COMPARE(editor->palette().color(QPalette::Base),
                 QApplication::palette(editor).color(QPalette::Base));
    QTRY_COMPARE(editor->palette().color(QPalette::Text),
                 QApplication::palette(editor).color(QPalette::Text));

    dialog->close();
}

// appearance AC-4: a theme change with the Preferences dialog open updates the
// editor defaults too, so a custom text colour is judged against the new
// background instead of the one from before the switch.
void TestMainWindow::appearanceThemeChangeUpdatesTheEditorDefaultsInTheOpenDialog()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);
    auto* hint = dialog->findChild<QLabel*>(QStringLiteral("editorContrastHint"));
    QVERIFY(hint != nullptr);

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Light)));
    QVERIFY(hint->isHidden());

    // Only the text is custom: dark on the light default background it is
    // readable, so no warning.
    CustomColours partial;
    partial.text = QColor(0x11, 0x11, 0x11);
    dialog->setCustomColours(ColourTarget::Editor, partial);
    Q_EMIT dialog->customColoursChanged(ColourTarget::Editor, partial);
    QVERIFY(hint->isHidden());

    // The switch installs a dark background; the same text is now unreadable.
    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Dark)));
    QTRY_VERIFY(!hint->isHidden());

    dialog->close();
}

// appearance AC-2: while Light or Dark is forced, a later scheme change of the
// platform re-applies the request, so a platform that ignores it installs the
// matching fallback instead of following the system palette. The offscreen
// platform cannot change its reported scheme, so the state and the signal a real
// system switch produces are simulated explicitly.
void TestMainWindow::appearanceReappliesTheForcedSchemeWhenTheSystemChanges()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);

    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Dark)));
    QVERIFY(isDark(QApplication::palette().color(QPalette::Window)));

    QStyleHints* hints = QGuiApplication::styleHints();
    if (hints->colorScheme() != Qt::ColorScheme::Dark) {
        // The platform ignored the forced scheme: a system switch to light would
        // replace the palette, so install that palette before the signal.
        QApplication::setPalette(trimark::ui::fallbackPalette(trimark::core::Theme::Light));
    } else {
        // A platform that honours the request reports the change itself.
        hints->setColorScheme(Qt::ColorScheme::Light);
    }
    // The offscreen platform emits nothing when the request is ignored, so the
    // signal the platform would send on a real system switch is emitted here.
    Q_EMIT hints->colorSchemeChanged(hints->colorScheme());

    QTRY_VERIFY(isDark(QApplication::palette().color(QPalette::Window)));
    QTRY_VERIFY(isDark(window->sourceEditor()->editor()->palette().color(QPalette::Base)));

    dialog->close();
}

// appearance AC-5: the editor font size applies immediately to the source editor,
// keeps the cursor and scroll position, never changes the preview font and is
// persisted for the next start.
void TestMainWindow::editorFontSizePreferenceReachesTheEditorImmediately()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    const int platformDefault = window->sourceEditor()->fontSize();
    QVERIFY(platformDefault > 0);

    QString text;
    for (int line = 1; line <= 120; ++line) {
        text += QStringLiteral("line %1\n").arg(line);
    }
    window->sourceEditor()->setText(text);
    QPlainTextEdit* editor = window->sourceEditor()->editor();
    QTextCursor cursor(editor->document()->findBlockByNumber(60));
    cursor.movePosition(QTextCursor::EndOfBlock);
    editor->setTextCursor(cursor);
    editor->verticalScrollBar()->setValue(50);
    const int cursorPosition = editor->textCursor().position();
    const int scrollValue = editor->verticalScrollBar()->value();
    QVERIFY(scrollValue > 0);

    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);
    auto* fontSize = dialog->findChild<QSpinBox*>(QStringLiteral("editorFontSizeSpin"));
    QVERIFY(fontSize != nullptr);
    QCOMPARE(fontSize->minimum(), trimark::core::SettingsManager::kEditorFontSizeMin);
    QCOMPARE(fontSize->maximum(), trimark::core::SettingsManager::kEditorFontSizeMax);
    QCOMPARE(fontSize->value(), platformDefault);
    QVERIFY(fontSize->suffix().contains(QStringLiteral("pt")));

    const int previewFontSize =
        window->previewWidget()->bridge()->property("fontSize").toInt();

    fontSize->setValue(21);
    QCOMPARE(settings_->value(QStringLiteral("editor/fontSizePt")).toInt(), 21);
    QCOMPARE(window->sourceEditor()->fontSize(), 21);
    QCOMPARE(editor->textCursor().position(), cursorPosition);
    QCOMPARE(editor->verticalScrollBar()->value(), scrollValue);
    QCOMPARE(window->previewWidget()->bridge()->property("fontSize").toInt(), previewFontSize);

    fontSize->setValue(99);
    QCOMPARE(settings_->value(QStringLiteral("editor/fontSizePt")).toInt(),
             trimark::core::SettingsManager::kEditorFontSizeMax);
    QCOMPARE(window->sourceEditor()->fontSize(),
             trimark::core::SettingsManager::kEditorFontSizeMax);

    dialog->close();
    window->close();
    settings_->sync();

    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    trimark::ui::MainWindow* restored = application_->mainWindow();
    QCOMPARE(restored->sourceEditor()->fontSize(),
             trimark::core::SettingsManager::kEditorFontSizeMax);
}

// preview-polish AC-3: the source panel and the file keep the front matter; only
// the rendered preview leaves it out of the Markdown body.
void TestMainWindow::frontmatterNeverChangesTheDocument()
{
    const QString document = QStringLiteral("---\ntitle: Hello\n---\n\n# Body\n");
    const QString path = dir_->path() + QStringLiteral("/with-frontmatter.md");
    QVERIFY(trimark::test::writeFile(path, document.toUtf8()));

    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(path);
    QTRY_COMPARE(window->sourceEditor()->text(), document);

    QTRY_VERIFY_WITH_TIMEOUT(
        window->previewWidget()->contentHtml().contains(
            QStringLiteral("class=\"trimark-frontmatter\"")),
        20000);
    QVERIFY(!window->previewWidget()->contentHtml().contains(QStringLiteral("title: Hello")));

    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\nEdited.\n"));
    QTRY_VERIFY(application_->documentManager().isDirty());

    window->saveCurrentDocument();
    QTRY_VERIFY(!application_->documentManager().isDirty());
    QCOMPARE(QString::fromUtf8(readBytes(path)),
             document + QStringLiteral("\nEdited.\n"));
}

// mvp-reader-3-layout AC-8: Reload asks before discarding unsaved changes and
// never saves first; Exit and closing the window save instead (amended by
// mvp-reader-4-persistence).
void TestMainWindow::reloadAndCloseConfirmBeforeDiscarding()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    auto* reload = window->findChild<QAction*>(QStringLiteral("actionReload"));
    auto* exit = window->findChild<QAction*>(QStringLiteral("actionExit"));
    QVERIFY(reload != nullptr);
    QVERIFY(exit != nullptr);
    QVERIFY(!reload->isEnabled());

    QStringList questions;
    bool allow = false;
    window->setConfirmationHandler([&questions, &allow](const QString& question,
                                                        const QString&) {
        questions.append(question);
        return allow;
    });

    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QVERIFY(reload->isEnabled());

    // A reload without unsaved changes asks nothing.
    reload->trigger();
    QVERIFY(questions.isEmpty());
    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    makeDirty(QStringLiteral("unsaved"));

    reload->trigger();
    QCOMPARE(questions.size(), 1);
    QVERIFY(!questions.first().isEmpty());
    QVERIFY(window->sourceEditor()->text().endsWith(QStringLiteral("unsaved")));
    QVERIFY(application_->documentManager().isDirty());

    allow = true;
    reload->trigger();
    QCOMPARE(questions.size(), 2);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QTRY_VERIFY(!application_->documentManager().isDirty());

    // Closing with unsaved changes saves first: no discard question, the file
    // on disk contains the edits and the session is persisted.
    makeDirty(QStringLiteral("saved on close"));
    const QString edited = window->sourceEditor()->text();
    exit->trigger();
    QTRY_VERIFY(!window->isVisible());
    QCOMPARE(questions.size(), 2);
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
    QVERIFY(!settings_->value(QStringLiteral("window/geometry")).toByteArray().isEmpty());
    QCOMPARE(settings_->value(QStringLiteral("session/lastFolder")).toString(),
             QFileInfo(dir_->path()).absoluteFilePath());
}

// mvp-reader-3-layout AC-7: a dialog closed with Escape is deleted, not leaked.
void TestMainWindow::preferencesDialogIsDeletedOnEscape()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    QPointer<trimark::ui::PreferencesDialog> dialog = window->createPreferencesDialog();
    QVERIFY(dialog != nullptr);
    dialog->show();
    QVERIFY(dialog->isVisible());

    QTest::keyClick(dialog, Qt::Key_Escape);
    QTRY_VERIFY(dialog.isNull());
}

// mvp-reader-3-layout AC-3: geometry, layout (mode, order, sizes), theme, preview
// debounce and the last folder are restored on the next start; an invalid stored
// value falls back to the default; a stale or unsafe folder is ignored.
void TestMainWindow::restoresPersistedSessionOnNextStart()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    trimark::core::LayoutState custom = window->layoutState();
    custom.mode = LayoutMode::PreviewSource;
    custom.order = {PanelId::Source, PanelId::Explorer, PanelId::Preview};
    custom.sizes[PanelId::Explorer] = 300;
    custom.sizes[PanelId::Preview] = 500;
    custom.sizes[PanelId::Source] = 400;
    window->applyLayout(custom);

    trimark::ui::PreferencesDialog* dialog = window->createPreferencesDialog();
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);
    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::Dark)));
    auto* debounce = dialog->findChild<QSpinBox*>(QStringLiteral("previewDebounceSpin"));
    QVERIFY(debounce != nullptr);
    debounce->setValue(450);
    dialog->close();

    window->resize(640, 480);
    window->close();
    QVERIFY(!window->isVisible());
    settings_->sync();

    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    QVERIFY(application_->mainWindow() != nullptr);
    application_->show();

    trimark::ui::MainWindow* restored = application_->mainWindow();
    QCOMPARE(restored->layoutState().mode, LayoutMode::PreviewSource);
    QVERIFY(!restored->explorer()->isVisible());
    QVERIFY(restored->previewWidget()->isVisible());
    QVERIFY(restored->sourceEditor()->isVisible());
    QCOMPARE(restored->splitter()->widget(0), restored->sourceEditor());
    QCOMPARE(restored->splitter()->widget(1), restored->sidePanel());
    QCOMPARE(restored->splitter()->widget(2), restored->previewWidget());
    QCOMPARE(application_->themeManager().preference(), ThemePreference::Dark);
    QCOMPARE(application_->renderScheduler().debounceInterval(), 450);
    QCOMPARE(QFileInfo(restored->rootPath()).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());
    QVERIFY(qAbs(restored->width() - 640) <= 20);
    QVERIFY(qAbs(restored->height() - 480) <= 20);
    QVERIFY(!restored->isMaximized());

    // The per-panel sizes survive: the hidden Explorer keeps its stored weight,
    // Preview and Source keep their ratio.
    const int explorer = settings_->value(QStringLiteral("layout/sizes/explorer")).toInt();
    const int preview = settings_->value(QStringLiteral("layout/sizes/preview")).toInt();
    const int source = settings_->value(QStringLiteral("layout/sizes/source")).toInt();
    QCOMPARE(explorer, 300);
    QVERIFY(preview != source);
    const trimark::core::LayoutState restoredLayout = restored->layoutState();
    QVERIFY(qAbs(restoredLayout.sizes.at(PanelId::Explorer) - explorer) <= 2);
    QVERIFY(qAbs(restoredLayout.sizes.at(PanelId::Preview) - preview) <= 2);
    QVERIFY(qAbs(restoredLayout.sizes.at(PanelId::Source) - source) <= 2);

    // The maximized state is restored too.
    restored->showMaximized();
    QVERIFY(restored->isMaximized());
    restored->close();
    settings_->sync();

    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    QVERIFY(application_->mainWindow()->isMaximized());

    // A stale, relative or UNC last folder is ignored, the latter two without
    // touching the file system.
    for (const QString& lastFolder :
         {dir_->path() + QStringLiteral("/gone"), QStringLiteral("../elsewhere"),
          QStringLiteral("\\\\offline-host\\share")}) {
        application_.reset();
        settings_->setValue(QStringLiteral("session/lastFolder"), lastFolder);
        settings_->sync();
        application_ = std::make_unique<trimark::app::Application>(settings_.get());
        application_->show();
        QVERIFY2(application_->mainWindow()->rootPath().isEmpty(), qPrintable(lastFolder));
    }

    // An unknown stored mode is replaced by the default.
    application_.reset();
    settings_->setValue(QStringLiteral("layout/mode"), QStringLiteral("mosaic"));
    settings_->sync();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    QCOMPARE(application_->mainWindow()->layoutState().mode, LayoutMode::All);
}

// document-outline AC-1: the Explorer panel has the Files and Contents tabs,
// Ctrl+7/Ctrl+8 select them in the View menu, a hidden panel leaves the layout
// untouched and the chosen tab is restored on the next start.
void TestMainWindow::sidePanelTabsShortcutsAndPersistence()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::widgets::SidePanelWidget* sidePanel = window->sidePanel();
    QVERIFY(sidePanel != nullptr);
    QCOMPARE(sidePanel->tabWidget()->count(), 2);
    QCOMPARE(sidePanel->tabWidget()->tabText(0),
             trimark::widgets::SidePanelWidget::tr("Files"));
    QCOMPARE(sidePanel->tabWidget()->tabText(1),
             trimark::widgets::SidePanelWidget::tr("Contents"));

    auto* files = window->findChild<QAction*>(QStringLiteral("actionShowFiles"));
    auto* contents = window->findChild<QAction*>(QStringLiteral("actionShowContents"));
    QVERIFY(files != nullptr);
    QVERIFY(contents != nullptr);
    QCOMPARE(files->shortcut(), QKeySequence(QStringLiteral("Ctrl+7")));
    QCOMPARE(contents->shortcut(), QKeySequence(QStringLiteral("Ctrl+8")));
    QVERIFY(files->isCheckable());
    QVERIFY(contents->isCheckable());
    QCOMPARE(files->actionGroup(), contents->actionGroup());
    QVERIFY(files->isChecked());
    QVERIFY(!contents->isChecked());

    contents->trigger();
    QCOMPARE(sidePanel->currentTab(), trimark::core::SidePanelTab::Contents);
    QCOMPARE(sidePanel->tabWidget()->currentIndex(), 1);
    QVERIFY(contents->isChecked());
    QVERIFY(!files->isChecked());
    QCOMPARE(settings_->value(QStringLiteral("explorer/tab")).toString(),
             QStringLiteral("contents"));

    // The Explorer panel is hidden in this mode; selecting a tab must not
    // change the layout.
    window->setLayoutMode(LayoutMode::PreviewOnly);
    QVERIFY(!window->explorer()->isVisible());
    files->trigger();
    QCOMPARE(window->layoutState().mode, LayoutMode::PreviewOnly);
    QCOMPARE(sidePanel->currentTab(), trimark::core::SidePanelTab::Files);

    // The selected tab persists and is restored with the checked action.
    contents->trigger();
    window->close();
    settings_->sync();

    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    trimark::ui::MainWindow* restored = application_->mainWindow();
    QCOMPARE(restored->sidePanel()->currentTab(), trimark::core::SidePanelTab::Contents);
    QCOMPARE(restored->sidePanel()->tabWidget()->currentIndex(), 1);
    auto* restoredContents =
        restored->findChild<QAction*>(QStringLiteral("actionShowContents"));
    QVERIFY(restoredContents != nullptr);
    QVERIFY(restoredContents->isChecked());
}

// document-outline AC-3: the outline follows typing with the preview delay,
// another document, a reload and the no-document / no-headings placeholders.
void TestMainWindow::outlineFollowsTheDocument()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    trimark::widgets::OutlineWidget* outline = window->sidePanel()->outlineWidget();
    QVERIFY(outline != nullptr);
    QCOMPARE(outline->placeholder()->text(),
             trimark::widgets::OutlineWidget::tr("No document open"));

    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    clickFile(QStringLiteral("note.md"));

    QTRY_VERIFY_WITH_TIMEOUT(outline->outline().size() == 1, 20000);
    QCOMPARE(outline->outline().constFirst().text, QStringLiteral("Hello"));

    // A new heading appears after the preview render delay.
    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\n## Added\n"));
    QTRY_VERIFY_WITH_TIMEOUT(outline->outline().size() == 2, 20000);
    QCOMPARE(outline->outline().at(1).level, 2);
    QCOMPARE(outline->outline().at(1).text, QStringLiteral("Added"));

    // Another document replaces the outline.
    clickFile(QStringLiteral("a.md"));
    QTRY_VERIFY_WITH_TIMEOUT(outline->outline().size() == 1, 20000);
    QCOMPARE(outline->outline().constFirst().text, QStringLiteral("A"));

    // Reload reads the file again and follows its headings.
    QVERIFY(trimark::test::writeFile(dir_->path() + QStringLiteral("/a.md"),
                                     QByteArray("# A\n\n## From disk\n")));
    window->findChild<QAction*>(QStringLiteral("actionReload"))->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(outline->outline().size() == 2, 20000);
    QCOMPARE(outline->outline().at(1).text, QStringLiteral("From disk"));

    // A document without headings shows the placeholder.
    const QString plain = dir_->path() + QStringLiteral("/plain.md");
    QVERIFY(trimark::test::writeFile(plain, QByteArray("no headings here\n")));
    window->openFile(plain);
    QTRY_COMPARE_WITH_TIMEOUT(outline->placeholder()->text(),
                              trimark::widgets::OutlineWidget::tr("No headings"),
                              20000);
    QVERIFY(!outline->tree()->isVisible());
}

// document-outline AC-4: activating an outline entry (click or Enter) scrolls
// the preview to the heading and the source to the heading's line, without
// taking the keyboard focus out of the outline; front matter does not shift it.
void TestMainWindow::outlineActivationMovesPreviewAndSource()
{
    QString document = QStringLiteral("---\ntitle: Outline\n---\n\n# Top\n\n");
    for (int index = 0; index < 40; ++index) {
        document += QStringLiteral("Paragraph %1.\n\n").arg(index);
    }
    document += QStringLiteral("## Late\n\n");
    for (int index = 0; index < 120; ++index) {
        document += QStringLiteral("Tail %1.\n\n").arg(index);
    }
    const QString path = dir_->path() + QStringLiteral("/outline.md");
    QVERIFY(trimark::test::writeFile(path, document.toUtf8()));

    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(path);

    trimark::widgets::OutlineWidget* outline = window->sidePanel()->outlineWidget();
    window->selectSidePanelTab(trimark::core::SidePanelTab::Contents);
    QTRY_VERIFY_WITH_TIMEOUT(outline->outline().size() == 2, 20000);
    QCOMPARE(outline->outline().at(1).text, QStringLiteral("Late"));
    const int lateLine = outline->outline().at(1).line;
    QVERIFY(lateLine > 1);

    // The line is the source line, including the front matter lines.
    QPlainTextEdit* editor = window->sourceEditor()->editor();
    QCOMPARE(editor->document()->findBlockByNumber(lateLine - 1).text(),
             QStringLiteral("## Late"));

    QTRY_VERIFY_WITH_TIMEOUT(
        window->previewWidget()->contentHtml().contains(
            QStringLiteral("user-content-late")),
        20000);
    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(window->previewWidget()->page(),
               QStringLiteral("!!document.getElementById('user-content-late')"))
            .toBool(),
        20000);

    QTreeWidget* tree = outline->tree();
    QTreeWidgetItem* late = tree->topLevelItem(0)->child(0);
    QVERIFY(late != nullptr);
    QCOMPARE(late->text(0), QStringLiteral("Late"));

    tree->setFocus();
    tree->setCurrentItem(late);
    const QRect rect = tree->visualRect(tree->indexFromItem(late));
    QVERIFY(rect.isValid());
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());

    QCOMPARE(editor->textCursor().blockNumber(), lateLine - 1);
    QCOMPARE(editor->verticalScrollBar()->value(), lateLine - 1);
    QVERIFY(tree->hasFocus());

    const auto previewShowsLateAtTop = [this, window] {
        const double top = evalJs(window->previewWidget()->page(),
                                  QStringLiteral("(function(){"
                                                 "var a=document.getElementById("
                                                 "'user-content-late');"
                                                 "var h=a?a.closest('h1,h2,h3,h4,h5,h6'):null;"
                                                 "return h?String(h.getBoundingClientRect().top)"
                                                 ":'-9999';})()"))
                               .toDouble();
        return std::abs(top) <= 8.0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(previewShowsLateAtTop(), 20000);

    // Enter on the current item activates the same entry again.
    editor->moveCursor(QTextCursor::Start);
    tree->setFocus();
    QTRY_VERIFY(tree->hasFocus());
    tree->setCurrentItem(late);
    QTest::keyClick(tree->viewport(), Qt::Key_Return);
    QCOMPARE(editor->textCursor().blockNumber(), lateLine - 1);
    QVERIFY(tree->hasFocus());
}

// mvp-reader-4-persistence AC-5: Save and Save As follow the specification:
// both disabled without a document, Save enabled only when dirty or removed,
// both disabled for a read-only document, both with a shortcut.
void TestMainWindow::saveAndSaveAsActionsFollowAvailability()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    auto* saveAs = window->findChild<QAction*>(QStringLiteral("actionSaveAs"));
    QVERIFY(save != nullptr);
    QVERIFY(saveAs != nullptr);
    QVERIFY(!save->shortcut().isEmpty());
    QVERIFY(!saveAs->shortcut().isEmpty());

    QVERIFY(!save->isEnabled());
    QVERIFY(!saveAs->isEnabled());

    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QVERIFY(!save->isEnabled());
    QVERIFY(saveAs->isEnabled());

    makeDirty(QStringLiteral("available"));
    QVERIFY(save->isEnabled());

    // A read-only document is never writable, not even through Save As.
    const QString invalid = dir_->path() + QStringLiteral("/invalid.md");
    QVERIFY(trimark::test::writeFile(invalid, QByteArray("valid \xFF\n")));
    window->openFile(invalid);
    QTRY_VERIFY(window->sourceEditor()->text().contains(QChar(0xFFFD)));
    QTRY_VERIFY(!save->isEnabled());
    QVERIFY(!saveAs->isEnabled());
    QVERIFY(window->sourceEditor()->isReadOnly());
}

// mvp-reader-4-persistence AC-1: switching files saves the dirty document first
// and switches only after the save succeeded.
void TestMainWindow::switchingFilesSavesFirst()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    makeDirty(QStringLiteral("before switch"));
    const QString edited = window->sourceEditor()->text();

    window->openFile(dir_->path() + QStringLiteral("/a.md"));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
    QVERIFY(!application_->documentManager().isDirty());
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
}

// mvp-reader-4-persistence AC-1: a failed save before a switch holds the
// switch; "Cancel" keeps the document, "Discard changes" switches anyway.
void TestMainWindow::failedSaveBeforeSwitchHoldsTheSwitch()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("held"));
    const QString edited = window->sourceEditor()->text();

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    int failureCalls = 0;
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });
    window->openFile(dir_->path() + QStringLiteral("/a.md"));
    QTRY_COMPARE(failureCalls, 1);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));

    // Discarding the changes switches to the other file and leaves the
    // external content on disk untouched.
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Discard;
    });
    window->openFile(dir_->path() + QStringLiteral("/a.md"));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
    QVERIFY(!application_->documentManager().isDirty());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));
}

// mvp-reader-4-persistence AC-1: closing the window saves the dirty document
// before it closes.
void TestMainWindow::closingSavesBeforeQuit()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("on quit"));
    const QString edited = window->sourceEditor()->text();

    window->close();
    QTRY_VERIFY(!window->isVisible());
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
    QVERIFY(!application_->documentManager().isDirty());
}

// mvp-reader-4-persistence AC-1: when the save before quitting fails, the quit
// is held and the three-way dialog decides; Cancel keeps the window open.
void TestMainWindow::closingWithFailedSaveOffersThreeWay()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("quit held"));
    const QString edited = window->sourceEditor()->text();

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    int failureCalls = 0;
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });
    window->close();
    QTRY_COMPARE(failureCalls, 1);
    QVERIFY(window->isVisible());
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));

    // "Discard changes" quits without writing the unsaved text.
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Discard;
    });
    window->close();
    QTRY_VERIFY(!window->isVisible());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));
}

// mvp-reader-4-persistence AC-1: the title shows the file name and marks
// unsaved changes.
void TestMainWindow::dirtyTitleMarksUnsavedChanges()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QVERIFY(window->windowTitle().contains(QStringLiteral("note.md")));
    QVERIFY(!window->isWindowModified());

    makeDirty(QStringLiteral("title"));
    QVERIFY(window->isWindowModified());
    const QString edited = window->sourceEditor()->text();

    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    save->trigger();
    QTRY_VERIFY(!application_->documentManager().isDirty());
    QVERIFY(!window->isWindowModified());
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
}

// mvp-reader-4-persistence AC-2: an external change without local changes is
// reloaded without asking.
void TestMainWindow::externalChangeReloadsWithoutLocalChanges()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("# external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(), QStringLiteral("# external\n"),
                              10000);
    QVERIFY(!application_->documentManager().isDirty());
}

// mvp-reader-4-persistence AC-2: with unsaved changes the conflict dialog is
// shown; "Reload from disk" keeps the external content, discards the local text
// and auto save resumes afterwards.
void TestMainWindow::conflictReloadKeepsDiskAndResumesAutoSave()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->autoSaveController().setInterval(30);
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    makeDirty(QStringLiteral("local"));
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Reload;
    });
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("external\n"));
    QVERIFY(!application_->documentManager().isDirty());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));

    // Auto save resumed: the next edit is written by the timer.
    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("resumed\n"));
    const QString edited = window->sourceEditor()->text();
    QTRY_VERIFY_WITH_TIMEOUT(!application_->documentManager().isDirty(), 3000);
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
}

// mvp-reader-4-persistence AC-2: "Keep my version" saves the local text
// immediately, authorised for the observed external hash.
void TestMainWindow::conflictKeepMineWritesImmediately()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    makeDirty(QStringLiteral("mine"));
    const QString edited = window->sourceEditor()->text();
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::KeepMine;
    });
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    QTRY_VERIFY_WITH_TIMEOUT(!application_->documentManager().isDirty(), 5000);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
}

// mvp-reader-4-persistence AC-2: a deleted file keeps the editor content, auto
// save never recreates it, and an explicit Save writes it again.
void TestMainWindow::deletedFileKeepsContentAndExplicitSaveRecreates()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->autoSaveController().setInterval(30);
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    makeDirty(QStringLiteral("kept"));
    const QString kept = window->sourceEditor()->text();
    QVERIFY(QFile::remove(markdown_));
    QTRY_VERIFY_WITH_TIMEOUT(application_->documentManager().isFileRemoved(), 10000);
    QCOMPARE(window->sourceEditor()->text(), kept);

    // Auto save is paused and never recreates the file.
    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("more\n"));
    drainEvents(200);
    QVERIFY(!QFile::exists(markdown_));

    // Save is available for a removed file and writes it again.
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    const QString edited = window->sourceEditor()->text();
    save->trigger();
    QTRY_VERIFY(QFile::exists(markdown_));
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
    QTRY_VERIFY(!application_->documentManager().isFileRemoved());
}

// mvp-reader-4-persistence AC-3: dropping one Markdown file opens it; a file
// outside the root makes its folder the new root.
void TestMainWindow::dropsOpenOneMarkdownFileAndSwitchRoot()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString dropped = outside.path() + QStringLiteral("/dropped.md");
    QVERIFY(trimark::test::writeFile(dropped, QByteArray("# Dropped\n")));

    window->dropUrls({QUrl::fromLocalFile(dropped)});
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Dropped\n"));
    QCOMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
             QFileInfo(outside.path()).absoluteFilePath());
}

// mvp-reader-4-persistence AC-3: directories, several files and non-Markdown
// files are refused without touching the open document.
void TestMainWindow::dropsRefuseFoldersMultipleAndOtherFiles()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    window->dropUrls({QUrl::fromLocalFile(dir_->path())});
    window->dropUrls({QUrl::fromLocalFile(markdown_),
                      QUrl::fromLocalFile(dir_->path() + QStringLiteral("/a.md"))});
    window->dropUrls({QUrl::fromLocalFile(dir_->path() + QStringLiteral("/ignore.txt"))});
    drainEvents(100);

    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QCOMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());
}

// open-with AC-1: a file from outside the root makes its folder the root, is
// loaded into the editor and selected in the Explorer.
void TestMainWindow::externalFileOutsideRootSwitchesRootAndSelects()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString external = outside.path() + QStringLiteral("/external.md");
    QVERIFY(trimark::test::writeFile(external, QByteArray("# External\n")));

    window->openExternalFiles({external});
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# External\n"));
    QCOMPARE(QFileInfo(window->rootPath()).canonicalFilePath(),
             QFileInfo(outside.path()).canonicalFilePath());
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).canonicalFilePath(),
             QFileInfo(external).canonicalFilePath());
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(window->explorer()->selectedPath()).canonicalFilePath(),
                              QFileInfo(external).canonicalFilePath(), 10000);
}

// open-with AC-1: a file inside the current root opens without changing the root.
void TestMainWindow::externalFileInsideRootKeepsRoot()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    const QString nested = dir_->path() + QStringLiteral("/chapter/nested.md");
    QVERIFY(trimark::test::writeFile(nested, QByteArray("# Nested\n")));

    window->openExternalFiles({nested});
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Nested\n"));
    QCOMPARE(QFileInfo(window->rootPath()).canonicalFilePath(),
             QFileInfo(dir_->path()).canonicalFilePath());
}

// open-with AC-1: of several paths the first Markdown file opens; a rejected
// path before it is named in the status bar.
void TestMainWindow::externalFilesOpenTheFirstMarkdownFile()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    const QString text = dir_->path() + QStringLiteral("/ignore.txt");

    window->openExternalFiles({text, dir_->path() + QStringLiteral("/a.md"),
                               dir_->path() + QStringLiteral("/b.md")});
    QVERIFY(window->statusBar()->currentMessage().contains(text));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
}

// open-with AC-1, AC-5: missing, non-Markdown, relative and lexically rejected
// paths open nothing, keep the document and name the first rejected path.
void TestMainWindow::externalFilesRejectInvalidPaths()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    const QString missing = dir_->path() + QStringLiteral("/missing.md");
    window->openExternalFiles({missing, QStringLiteral("a.md"), dir_->path(),
                               dir_->path() + QStringLiteral("/ignore.txt"),
                               QStringLiteral("//server/share/remote.md")});
    QVERIFY(window->statusBar()->currentMessage().contains(missing));
    window->openExternalFiles({});
    drainEvents(100);

    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QCOMPARE(QFileInfo(window->rootPath()).canonicalFilePath(),
             QFileInfo(dir_->path()).canonicalFilePath());
    QVERIFY(!trimark::ui::MainWindow::canOpenExternally(QStringLiteral("a.md")));
    QVERIFY(!trimark::ui::MainWindow::canOpenExternally(QStringLiteral("//server/share/remote.md")));
    QVERIFY(!trimark::ui::MainWindow::canOpenExternally(dir_->path()));
    QVERIFY(trimark::ui::MainWindow::canOpenExternally(markdown_));
}

// open-with AC-4: pending edits are saved before the external file opens,
// exactly as for a switch in the Explorer.
void TestMainWindow::externalFileSavesPendingEditsFirst()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("kept"));
    const QString edited = window->sourceEditor()->text();

    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString external = outside.path() + QStringLiteral("/external.md");
    QVERIFY(trimark::test::writeFile(external, QByteArray("# External\n")));

    window->openExternalFiles({external});
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# External\n"));
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
}

// open-with AC-4: when saving before the switch fails, "Cancel" keeps the
// document, its edits and the root; "Discard changes" opens the external file.
void TestMainWindow::externalFileFailedSaveCancelKeepsDocumentAndRoot()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("held"));
    const QString edited = window->sourceEditor()->text();

    // An external change puts the document into conflict, so the save before
    // the switch fails.
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString external = outside.path() + QStringLiteral("/external.md");
    QVERIFY(trimark::test::writeFile(external, QByteArray("# External\n")));

    int failureCalls = 0;
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });
    window->openExternalFiles({external});
    QTRY_COMPARE(failureCalls, 1);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QCOMPARE(QFileInfo(window->rootPath()).canonicalFilePath(),
             QFileInfo(dir_->path()).canonicalFilePath());

    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Discard;
    });
    window->openExternalFiles({external});
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# External\n"));
    QCOMPARE(QFileInfo(window->rootPath()).canonicalFilePath(),
             QFileInfo(outside.path()).canonicalFilePath());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));
}

// open-with AC-2: a QFileOpenEvent sent to the application (macOS Finder,
// Dock) opens a Markdown file and ignores anything else.
void TestMainWindow::fileOpenEventOpensTheFile()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    QFileOpenEvent textEvent(dir_->path() + QStringLiteral("/ignore.txt"));
    QVERIFY(QCoreApplication::sendEvent(QCoreApplication::instance(), &textEvent));
    drainEvents(50);
    QVERIFY(application_->documentManager().currentPath().isEmpty());

    QFileOpenEvent event(dir_->path() + QStringLiteral("/b.md"));
    QVERIFY(QCoreApplication::sendEvent(QCoreApplication::instance(), &event));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));
}

// open-with AC-3: a request from another start brings the window to the front,
// also from the minimized state, and opens the file.
void TestMainWindow::openFilesBringsTheWindowToFront()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->showMinimized();
    QTRY_VERIFY(window->isMinimized());

    application_->openFiles({dir_->path() + QStringLiteral("/a.md")});
    QTRY_VERIFY(!window->isMinimized());
    QVERIFY(window->isVisible());
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));

    window->showMinimized();
    QTRY_VERIFY(window->isMinimized());
    application_->openFiles({});
    QTRY_VERIFY(!window->isMinimized());
}

// mvp-reader-4-persistence AC-3: the source editor refuses URL drops and
// forwards them, and the preview forwards them; MainWindow alone opens the file.
void TestMainWindow::dropsAreForwardedByEditorAndPreview()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    // A URL drop on the editor must never insert the URL text; the panel
    // forwards the URLs instead (the drop event handlers call the same method).
    QSignalSpy forwardedEditor(window->sourceEditor(),
                               &trimark::widgets::SourceEditorWidget::urlsDropped);
    window->sourceEditor()->handleUrlDrop(
        {QUrl::fromLocalFile(dir_->path() + QStringLiteral("/a.md"))});
    QTRY_COMPARE(forwardedEditor.count(), 1);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
    QVERIFY(!window->sourceEditor()->text().contains(QStringLiteral("file://")));

    QSignalSpy forwardedPreview(window->previewWidget(),
                                &trimark::widgets::PreviewWidget::urlsDropped);
    window->previewWidget()->handleUrlDrop(
        {QUrl::fromLocalFile(dir_->path() + QStringLiteral("/b.md"))});
    QTRY_COMPARE(forwardedPreview.count(), 1);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));
}

// mvp-reader-4-persistence AC-5: Save As appends .md to a name without a
// Markdown suffix, switches the document and the root to the new location.
void TestMainWindow::saveAsAppendsSuffixAndSwitchesRoot()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString targetDir = outside.path();
    QString suggestedPath;
    window->setSaveAsHandler([&suggestedPath, &targetDir](const QString& suggested) {
        suggestedPath = suggested;
        return targetDir + QStringLiteral("/renamed");
    });

    auto* saveAs = window->findChild<QAction*>(QStringLiteral("actionSaveAs"));
    QVERIFY(saveAs != nullptr);
    QVERIFY(saveAs->isEnabled());
    saveAs->trigger();

    const QString target = targetDir + QStringLiteral("/renamed.md");
    // QFile::exists becomes true when the worker commits, before the GUI-thread
    // completion has switched the document path; wait for the path change.
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("renamed.md"));
    QVERIFY(QFile::exists(target));
    QVERIFY(!suggestedPath.isEmpty());
    QCOMPARE(readBytes(target), QByteArray("# Hello\n\nWorld\n"));
    QTRY_COMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
                 QFileInfo(targetDir).absoluteFilePath());
    QVERIFY(window->windowTitle().contains(QStringLiteral("renamed.md")));
    QTRY_VERIFY(!application_->documentManager().isDirty());
    QCOMPARE(readBytes(markdown_), QByteArray("# Hello\n\nWorld\n"));
}

// mvp-reader-4-persistence AC-2: only one conflict dialog is shown at a time;
// a newer external result that arrives while it is open is offered once that
// dialog closed, never nested inside it.
void TestMainWindow::onlyOneConflictDialogAtATime()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("guarded"));

    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int conflictCalls = 0;
    int active = 0;
    int maxActive = 0;
    window->setConflictHandler([this, &changed, &conflictCalls, &active, &maxActive] {
        ++active;
        maxActive = std::max(maxActive, active);
        ++conflictCalls;
        if (conflictCalls == 1) {
            (void)trimark::test::overwriteFile(markdown_, QByteArray("change 2 on disk\n"));
            // Wait inside the dialog until the manager has reported the second
            // change; the guard must swallow it instead of nesting a dialog.
            QEventLoop loop;
            QTimer poll;
            poll.setInterval(10);
            QObject::connect(&poll, &QTimer::timeout, &loop, [&changed, &loop] {
                if (changed.count() >= 2) {
                    loop.quit();
                }
            });
            poll.start();
            QTimer::singleShot(3000, &loop, &QEventLoop::quit);
            loop.exec();
        }
        --active;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    QVERIFY(trimark::test::overwriteFile(markdown_, QByteArray("change 1 on disk\n")));
    // Rule 5: the second, newer content is not offered inside the first dialog
    // but right after it closed.
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 2, 10000);
    QVERIFY(changed.count() >= 2);
    QCOMPARE(maxActive, 1);
}

// mvp-reader-4-persistence AC-1: text typed while a save runs reaches the disk
// before the switch; the switch waits for the second save.
void TestMainWindow::editsDuringSaveReachDiskBeforeSwitch()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\nfirst"));
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    save->trigger();
    QVERIFY(application_->documentManager().isSaveInFlight());

    // Type and switch without an event-loop turn: the first save is still in
    // flight and only knows the older revision.
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\nsecond"));
    const QString edited = editor->toPlainText();
    window->openFile(dir_->path() + QStringLiteral("/a.md"));

    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("a.md"));
}

// mvp-reader-4-persistence AC-1: the same holds for quitting: the window closes
// only after the text typed during a save has been written.
void TestMainWindow::editsDuringSaveReachDiskBeforeQuit()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QPlainTextEdit* editor = window->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\nfirst"));
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    save->trigger();
    QVERIFY(application_->documentManager().isSaveInFlight());

    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\nsecond"));
    const QString edited = editor->toPlainText();
    window->close();

    QTRY_VERIFY(!window->isVisible());
    QCOMPARE(readBytes(markdown_), edited.toUtf8());
}

// mvp-reader-4-persistence AC-5: when the Save As dialog confirms "notes" but
// the file written is "notes.md" and that exists, TriMark asks first.
void TestMainWindow::saveAsAppendedSuffixAsksBeforeOverwriting()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    const QString existing = dir_->path() + QStringLiteral("/notes.md");
    QVERIFY(trimark::test::writeFile(existing, QByteArray("keep\n")));
    window->setSaveAsHandler(
        [this](const QString&) { return dir_->path() + QStringLiteral("/notes"); });

    int confirmations = 0;
    QString question;
    QString label;
    window->setConfirmationHandler(
        [&confirmations, &question, &label](const QString& asked, const QString& confirmLabel) {
            ++confirmations;
            question = asked;
            label = confirmLabel;
            return false;
        });

    auto* saveAs = window->findChild<QAction*>(QStringLiteral("actionSaveAs"));
    QVERIFY(saveAs != nullptr);
    saveAs->trigger();

    QTRY_COMPARE(confirmations, 1);
    QVERIFY(question.contains(QStringLiteral("notes.md")));
    QCOMPARE(label, QCoreApplication::translate("trimark::ui::MainWindow", "Replace"));
    QCOMPARE(readBytes(existing), QByteArray("keep\n"));
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));

    // Confirming overwrites the appended target and switches the document.
    window->setConfirmationHandler(
        [&confirmations](const QString&, const QString&) {
            ++confirmations;
            return true;
        });
    saveAs->trigger();
    QTRY_COMPARE(confirmations, 2);
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("notes.md"));
    QCOMPARE(readBytes(existing), QByteArray("# Hello\n\nWorld\n"));
}

// mvp-reader-4-persistence AC-2: a switch or quit never recreates a removed
// file; it shows the three-way dialog instead.
void TestMainWindow::removedFileIsNotRecreatedBySwitchOrQuit()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("kept after removal"));

    QVERIFY(QFile::remove(markdown_));
    QTRY_VERIFY_WITH_TIMEOUT(application_->documentManager().isFileRemoved(), 10000);

    int failures = 0;
    window->setSaveFailureHandler([&failures] {
        ++failures;
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });

    window->openFile(dir_->path() + QStringLiteral("/a.md"));
    QTRY_COMPARE(failures, 1);
    QVERIFY(!QFile::exists(markdown_));
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));

    window->close();
    QTRY_COMPARE(failures, 2);
    QVERIFY(window->isVisible());
    QVERIFY(!QFile::exists(markdown_));
}

// mvp-reader-4-persistence AC-2: the conflict dialog keeps Cancel as default and
// as the Escape button; both destructive choices are never the default.
void TestMainWindow::conflictDialogHasCancelAsDefaultAndEscape()
{
    const std::unique_ptr<QMessageBox> box(
        trimark::ui::MainWindow::createConflictDialog(nullptr, QStringLiteral("a.md")));
    QVERIFY(box != nullptr);
    QVERIFY(box->defaultButton() != nullptr);
    QCOMPARE(box->defaultButton()->objectName(), QStringLiteral("conflictCancelButton"));
    QVERIFY(box->escapeButton() != nullptr);
    QCOMPARE(box->escapeButton(), box->defaultButton());
    QVERIFY(box->findChild<QPushButton*>(QStringLiteral("conflictReloadButton")) != nullptr);
    QVERIFY(box->findChild<QPushButton*>(QStringLiteral("conflictKeepButton")) != nullptr);
    QVERIFY(box->button(QMessageBox::Cancel) != nullptr);
    QVERIFY(box->text().contains(QStringLiteral("a.md")));
}

// mvp-reader-4-persistence AC-2: Cancel keeps the content, pauses auto save and
// leaves a persistent note; the next File -> Save offers the dialog again.
void TestMainWindow::conflictCancelKeepsContentPausesAndReoffers()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("kept on cancel"));
    const QString edited = window->sourceEditor()->text();

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    QVERIFY(trimark::test::overwriteFile(markdown_, QByteArray("change 1 on disk\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());
    QVERIFY(window->autoSaveController().isPaused());
    QCOMPARE(window->statusBar()->currentMessage(),
             QCoreApplication::translate(
                 "trimark::ui::MainWindow",
                 "Auto save is paused: the file changed on disk. File → Save offers the "
                 "conflict dialog again."));

    // File -> Save detects the same conflict again and offers the dialog.
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    save->trigger();
    QTRY_COMPARE(conflictCalls, 2);
    QCOMPARE(readBytes(markdown_), QByteArray("change 1 on disk\n"));
    QCOMPARE(window->sourceEditor()->text(), edited);
}

// mvp-reader-4-persistence AC-3: real drag/drop events reach the editor, the
// preview's internal focus proxy and the main window.
void TestMainWindow::realDropsOpenFilesFromEditorPreviewAndWindow()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    const auto sendDrop = [](QWidget* target, const QString& path) {
        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(path)});
        QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton,
                              Qt::NoModifier);
        QApplication::sendEvent(target, &enter);
        QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &drop);
        return enter.isAccepted() && drop.isAccepted();
    };

    const QString aPath = dir_->path() + QStringLiteral("/a.md");
    const QString bPath = dir_->path() + QStringLiteral("/b.md");

    QVERIFY(sendDrop(window->sourceEditor()->editor()->viewport(), aPath));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));

    QVERIFY(sendDrop(window, bPath));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));

    window->previewWidget()->show();
    auto* view = window->previewWidget()->findChild<QWebEngineView*>();
    QVERIFY(view != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(view->focusProxy() != nullptr, 20000);
    QWidget* proxy = view->focusProxy();
    QVERIFY(proxy != nullptr);
    QVERIFY(sendDrop(proxy, markdown_));
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
}

// mvp-reader-4-persistence AC-1: a conflict and the three-way dialog of a
// pending switch never overlap; the second opens only after the first closed.
void TestMainWindow::conflictAndSaveFailureNeverNestDialogs()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("nested"));
    const QString edited = window->sourceEditor()->text();

    int conflictCalls = 0;
    int failureCalls = 0;
    int active = 0;
    int maxActive = 0;
    bool failureArrived = false;
    QSignalSpy failed(&application_->documentManager(),
                      &trimark::core::DocumentManager::saveFailed);

    window->setSaveFailureHandler([&] {
        ++active;
        maxActive = std::max(maxActive, active);
        ++failureCalls;
        --active;
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });
    window->setConflictHandler([&] {
        ++active;
        maxActive = std::max(maxActive, active);
        ++conflictCalls;
        // While this dialog is open, ask for a switch: its save fails too.
        window->openFile(dir_->path() + QStringLiteral("/b.md"));
        failureArrived = failed.wait(10000);
        --active;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_VERIFY_WITH_TIMEOUT(conflictCalls >= 1, 10000);
    QTRY_COMPARE(failureCalls, 1);
    QVERIFY(failureArrived);
    QCOMPARE(maxActive, 1);
    QCOMPARE(conflictCalls, 1);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());
}

// mvp-reader-4-persistence AC-2: an answer given in a dialog for one document
// never acts on a different document that became current meanwhile.
void TestMainWindow::conflictChoiceNeverActsOnAnotherDocument()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("dialog path"));

    const QString bPath = dir_->path() + QStringLiteral("/b.md");
    int conflictCalls = 0;
    QSignalSpy loaded(&application_->documentManager(),
                      &trimark::core::DocumentManager::documentLoaded);
    window->setConflictHandler([&] {
        ++conflictCalls;
        // The user switches to another document while the dialog is open.
        application_->documentManager().open(bPath);
        loaded.wait(10000);
        return trimark::ui::MainWindow::ConflictChoice::Reload;
    });

    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_VERIFY_WITH_TIMEOUT(conflictCalls >= 1, 10000);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));

    // The stale "Reload" must not reload note.md over the new document.
    drainEvents(400);
    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("b.md"));
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));
}

// mvp-reader-4-persistence AC-2: a symlinked (or /private-prefixed) root still
// contains the canonical document path, so saving does not replace the root.
void TestMainWindow::canonicalRootSurvivesSavingASymlinkedDocument()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    const QString real = dir_->path() + QStringLiteral("/real");
    QVERIFY(QDir().mkpath(real));
    const QString page = real + QStringLiteral("/page.md");
    QVERIFY(trimark::test::writeFile(page, QByteArray("# Page\n")));

    const QString link = dir_->path() + QStringLiteral("/link");
    QFile::link(real, link);
    if (!QFileInfo(link).isSymLink()) {
        QSKIP("symlinks are not available on this platform");
    }

    window->openFolder(link);
    window->openFile(QFileInfo(page).canonicalFilePath());
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Page\n"));
    makeDirty(QStringLiteral("canonical"));

    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    save->trigger();
    QTRY_VERIFY(!application_->documentManager().isDirty());
    QCOMPARE(QFileInfo(window->rootPath()).absoluteFilePath(),
             QFileInfo(link).absoluteFilePath());
}

// mvp-reader-4-persistence AC-1: after a cancelled switch the explorer selects
// the current document again, so clicking the same target retries it.
void TestMainWindow::cancelledSwitchAllowsClickingTheSameFileAgain()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("a.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("retry"));

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    int failureCalls = 0;
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
    });

    clickFile(QStringLiteral("a.md"));
    QTRY_COMPARE(failureCalls, 1);
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));

    // The same click must work again instead of being swallowed as "already active".
    clickFile(QStringLiteral("a.md"));
    QTRY_COMPARE(failureCalls, 2);
}

// mvp-reader-4-persistence AC-2: a conflict found only by the pre-save check
// pauses auto save and opens the conflict dialog exactly once.
void TestMainWindow::preSaveConflictPausesAndOffersTheDialogOnce()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("pre save"));

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    // No event-loop turn between the external write and the save: only the
    // pre-save hash check can see the conflict.
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    save->trigger();

    QTRY_COMPARE(conflictCalls, 1);
    QVERIFY(window->autoSaveController().isPaused());
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));

    // The watcher event for the same content arrives later and is not a second
    // conflict.
    QElapsedTimer waited;
    waited.start();
    QTRY_VERIFY_WITH_TIMEOUT(waited.elapsed() >= 400, 2000);
    QCOMPARE(conflictCalls, 1);
}

// mvp-reader-4-persistence AC-1: the three-way dialog can save the failed
// document through Save As; cancelling that Save As keeps the pending switch
// cleared and the document current.
void TestMainWindow::failedSaveBeforeSwitchCanSaveAs()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    makeDirty(QStringLiteral("rescue"));
    const QString edited = window->sourceEditor()->text();
    QVERIFY(trimark::test::overwriteFile(markdown_, QByteArray("change 1 on disk\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);

    int failureCalls = 0;
    window->setSaveFailureHandler([&failureCalls] {
        ++failureCalls;
        return trimark::ui::MainWindow::SaveFailureChoice::SaveAs;
    });
    const QString rescued = dir_->path() + QStringLiteral("/rescued.md");
    window->setSaveAsHandler([&rescued](const QString&) { return rescued; });

    window->openFile(dir_->path() + QStringLiteral("/a.md"));
    QTRY_COMPARE(failureCalls, 1);
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("a.md"));
    QCOMPARE(readBytes(rescued), edited.toUtf8());

    // A cancelled Save As keeps the current document and clears the switch.
    makeDirty(QStringLiteral("cancel save as"));
    QVERIFY(trimark::test::overwriteFile(dir_->path() + QStringLiteral("/a.md"),
                                         QByteArray("external a\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 2, 10000);

    window->setSaveAsHandler([](const QString&) { return QString(); });
    window->openFile(dir_->path() + QStringLiteral("/b.md"));
    QTRY_COMPARE(failureCalls, 2);
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("a.md"));
    QVERIFY(application_->documentManager().isDirty());
}

// mvp-reader-4-persistence AC-2: a watcher result that arrived while the Save
// As dialog was open is re-evaluated after the dialog closed: the dirty
// document gets the conflict dialog instead of a silently paused auto save.
void TestMainWindow::externalChangeDuringSaveAsIsOfferedAfterCancel()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("save as open"));
    const QString edited = window->sourceEditor()->text();

    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int saveAsCalls = 0;
    bool wrote = false;
    window->setSaveAsHandler([this, &changed, &saveAsCalls, &wrote](const QString&) {
        ++saveAsCalls;
        wrote = trimark::test::overwriteFile(markdown_, QByteArray("external during save as\n"));
        (void)changed.wait(10000);
        return QString();
    });

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    window->saveCurrentDocumentAs();

    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);
    QVERIFY(wrote);
    QCOMPARE(saveAsCalls, 1);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QVERIFY(application_->documentManager().isDirty());
    QVERIFY(window->autoSaveController().isPaused());
}

// mvp-reader-4-persistence AC-2: the same holds for a clean document: the
// deferred external change reloads it after the cancelled Save As.
void TestMainWindow::externalChangeDuringSaveAsReloadsACleanDocument()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int saveAsCalls = 0;
    bool wrote = false;
    window->setSaveAsHandler([this, &changed, &saveAsCalls, &wrote](const QString&) {
        ++saveAsCalls;
        wrote = trimark::test::overwriteFile(markdown_, QByteArray("external clean\n"));
        (void)changed.wait(10000);
        return QString();
    });

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    window->saveCurrentDocumentAs();

    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(),
                              QStringLiteral("external clean\n"), 10000);
    QVERIFY(wrote);
    QCOMPARE(saveAsCalls, 1);
    QCOMPARE(conflictCalls, 0);
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));
    QVERIFY(!application_->documentManager().isDirty());
}

// mvp-reader-4-persistence AC-2: a deferred result about exactly the content the
// cancelled conflict dialog was about is not offered again; a newer one is.
void TestMainWindow::cancelledConflictDoesNotReofferTheSameDeferredHash()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("same hash"));
    const QString edited = window->sourceEditor()->text();

    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int conflictCalls = 0;
    window->setConflictHandler([this, &changed, &conflictCalls] {
        ++conflictCalls;
        if (conflictCalls == 1) {
            // Produce two more results while the dialog is open and end on the
            // content the dialog was opened for.
            (void)trimark::test::overwriteFile(markdown_, QByteArray("change 2 on disk\n"));
            (void)changed.wait(10000);
            (void)trimark::test::overwriteFile(markdown_, QByteArray("change 1 on disk\n"));
            (void)changed.wait(10000);
        } else if (conflictCalls == 2) {
            // A newer hash while the second dialog is open is offered after it.
            (void)trimark::test::overwriteFile(markdown_, QByteArray("change 4 on disk\n"));
            (void)changed.wait(10000);
        }
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    QVERIFY(trimark::test::overwriteFile(markdown_, QByteArray("change 1 on disk\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);
    QCOMPARE(changed.count(), 3); // first result plus the two inside the dialog

    QVERIFY(trimark::test::overwriteFile(markdown_, QByteArray("change 3 on disk\n")));
    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 3, 10000);
    QElapsedTimer waited;
    waited.start();
    QTRY_VERIFY_WITH_TIMEOUT(waited.elapsed() >= 400, 2000);
    QCOMPARE(conflictCalls, 3);
    QCOMPARE(window->sourceEditor()->text(), edited);
    QCOMPARE(readBytes(markdown_), QByteArray("change 4 on disk\n"));
}

// mvp-reader-4-persistence AC-2: a failed save drops a queued plain save, so a
// double Ctrl+S on a conflict shows one dialog.
void TestMainWindow::doubleSaveDuringConflictShowsOneDialog()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("double save"));

    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });

    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external\n")));
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    QVERIFY(save != nullptr);
    QVERIFY(save->isEnabled());
    save->trigger();
    save->trigger();

    QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);
    QElapsedTimer waited;
    waited.start();
    QTRY_VERIFY_WITH_TIMEOUT(waited.elapsed() >= 400, 2000);
    QCOMPARE(conflictCalls, 1);
    QCOMPARE(readBytes(markdown_), QByteArray("external\n"));
}

// mvp-reader-4-persistence AC-2: a dialog handler may delete the window; the
// dialog flow then touches no member and frees no dialog twice (ASan).
void TestMainWindow::deletingTheWindowInsideADialogDoesNotCrash()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);
    const QString path = dir.filePath(QStringLiteral("doc.md"));
    QVERIFY(trimark::test::writeFile(path, QByteArray("# Doc\n")));

    {
        trimark::core::SettingsManager settingsManager(settings);
        trimark::core::DocumentManager manager;
        trimark::core::RenderScheduler renderScheduler;
        trimark::core::ThemeManager themeManager;
        trimark::core::ExtensionRegistry registry;
        QPointer<trimark::ui::MainWindow> window =
            new trimark::ui::MainWindow(manager, renderScheduler, themeManager, registry,
                                        settingsManager);
        manager.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(!manager.isLoadInFlight(), 10000);
        manager.setText(QStringLiteral("mine\n"));

        int conflictCalls = 0;
        window->setConflictHandler([&window, &conflictCalls] {
            ++conflictCalls;
            delete window.data();
            return trimark::ui::MainWindow::ConflictChoice::Cancel;
        });
        QVERIFY(trimark::test::writeFile(path, QByteArray("external\n")));
        QTRY_COMPARE_WITH_TIMEOUT(conflictCalls, 1, 10000);
        QVERIFY(window.isNull());
    }

    {
        trimark::core::SettingsManager settingsManager(settings);
        trimark::core::DocumentManager manager;
        trimark::core::RenderScheduler renderScheduler;
        trimark::core::ThemeManager themeManager;
        trimark::core::ExtensionRegistry registry;
        manager.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(!manager.isLoadInFlight(), 10000);
        QPointer<trimark::ui::MainWindow> window =
            new trimark::ui::MainWindow(manager, renderScheduler, themeManager, registry,
                                        settingsManager);
        window->setSaveAsHandler([&window](const QString&) {
            delete window.data();
            return QString();
        });
        window->saveCurrentDocumentAs();
        QVERIFY(window.isNull());
    }

    {
        trimark::core::SettingsManager settingsManager(settings);
        trimark::core::DocumentManager manager;
        trimark::core::RenderScheduler renderScheduler;
        trimark::core::ThemeManager themeManager;
        trimark::core::ExtensionRegistry registry;
        manager.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(!manager.isLoadInFlight(), 10000);
        manager.setText(QStringLiteral("mine\n"));
        QPointer<trimark::ui::MainWindow> window =
            new trimark::ui::MainWindow(manager, renderScheduler, themeManager, registry,
                                        settingsManager);
        window->show();

        int failureCalls = 0;
        window->setSaveFailureHandler([&window, &failureCalls] {
            ++failureCalls;
            delete window.data();
            return trimark::ui::MainWindow::SaveFailureChoice::Cancel;
        });
        QVERIFY(QFile::remove(path));
        QTRY_VERIFY_WITH_TIMEOUT(manager.isFileRemoved(), 10000);
        window->close();
        QTRY_COMPARE_WITH_TIMEOUT(failureCalls, 1, 10000);
        QVERIFY(window.isNull());
    }
}

// mvp-reader-4-persistence AC-1: while a load is pending the editor is
// read-only; typing changes nothing and a quit saves nothing of the replaced
// document and closes at once instead of leaving a pending action behind.
void TestMainWindow::loadPendingKeepsTheEditorReadOnlyAndQuitSavesNothing()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    window->openFile(dir_->path() + QStringLiteral("/b.md"));
    QVERIFY(application_->documentManager().isLoadInFlight());
    QVERIFY(window->sourceEditor()->isReadOnly());

    // A key press never reaches the document that is being replaced.
    QTest::keyClick(window->sourceEditor()->editor(), Qt::Key_X);
    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QVERIFY(!application_->documentManager().isDirty());

    // Even a change that still marks the old document dirty cannot make the
    // quit save it: the load owns the window and quitting closes.
    application_->documentManager().setText(QStringLiteral("must not reach a file\n"));
    window->close();
    QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 5000);
    QCOMPARE(readBytes(markdown_), QByteArray("# Hello\n\nWorld\n"));

    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# B\n"));
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("b.md"));
    QCOMPARE(readBytes(markdown_), QByteArray("# Hello\n\nWorld\n"));
}

// mvp-reader-4-persistence AC-1: a switch during a pending load supersedes that
// load instead of queuing a save of the replaced document.
void TestMainWindow::switchDuringLoadSupersedesTheLoad()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    const QString bPath = dir_->path() + QStringLiteral("/b.md");
    const QString aPath = dir_->path() + QStringLiteral("/a.md");
    window->openFile(bPath);
    QVERIFY(application_->documentManager().isLoadInFlight());

    // A change to the old document while the load runs must neither be saved
    // nor block the switch: the new open supersedes the pending load.
    application_->documentManager().setText(QStringLiteral("race\n"));
    window->openFile(aPath);

    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(), QStringLiteral("# A\n"), 10000);
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("a.md"));
    QCOMPARE(readBytes(bPath), QByteArray("# B\n"));
    QVERIFY(window->isVisible());

    // No stale pending switch fires later.
    drainEvents(300);
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("a.md"));
    QVERIFY(window->isVisible());
    QVERIFY(!application_->documentManager().isDirty());
}

// mvp-reader-4-persistence AC-1: Save and Save As are disabled while a load is
// pending, so the manager never has to drop a save the user asked for.
void TestMainWindow::saveAndSaveAsActionsWaitForAPendingLoad()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* save = window->findChild<QAction*>(QStringLiteral("actionSave"));
    auto* saveAs = window->findChild<QAction*>(QStringLiteral("actionSaveAs"));
    QVERIFY(save != nullptr);
    QVERIFY(saveAs != nullptr);

    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QVERIFY(!save->isEnabled());
    QVERIFY(saveAs->isEnabled());

    window->openFile(dir_->path() + QStringLiteral("/b.md"));
    QVERIFY(application_->documentManager().isLoadInFlight());
    QVERIFY(!saveAs->isEnabled());

    // A change to the document that is being replaced does not re-enable Save:
    // the pending load owns the window.
    application_->documentManager().setText(QStringLiteral("race\n"));
    QVERIFY(application_->documentManager().isDirty());
    QVERIFY(!save->isEnabled());
    QVERIFY(!saveAs->isEnabled());

    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(), QStringLiteral("# B\n"), 10000);
    QVERIFY(!save->isEnabled());
    QVERIFY(saveAs->isEnabled());
}

// mvp-reader-4-persistence AC-2: a confirmed Save As is never replaced by the
// watcher result that arrived while its dialog was open: the copy is written
// first and the deferred change of the source does not reload the new document.
void TestMainWindow::confirmedSaveAsWritesTheCopyAndDropsTheDeferredChange()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    const QString original = QStringLiteral("# Hello\n\nWorld\n");
    QTRY_COMPARE(window->sourceEditor()->text(), original);

    const QString copy = dir_->path() + QStringLiteral("/copy.md");
    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    int saveAsCalls = 0;
    window->setSaveAsHandler([this, &changed, &saveAsCalls, &copy](const QString&) {
        ++saveAsCalls;
        (void)trimark::test::writeFile(markdown_, QByteArray("external during save as\n"));
        (void)changed.wait(10000);
        return copy;
    });

    window->saveCurrentDocumentAs();

    QTRY_COMPARE(readBytes(copy), original.toUtf8());
    QCOMPARE(saveAsCalls, 1);
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("copy.md"));
    QCOMPARE(conflictCalls, 0);
    // The deferred result belonged to the source, which is no longer the open
    // document: the copy keeps its content and nothing reloads underneath it.
    QCOMPARE(window->sourceEditor()->text(), original);
    drainEvents(300);
    QCOMPARE(window->sourceEditor()->text(), original);
    QCOMPARE(conflictCalls, 0);
    QCOMPARE(readBytes(markdown_), QByteArray("external during save as\n"));

    // The deferred change is not lost: the next visit to the source shows it.
    window->openFile(markdown_);
    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(),
                              QStringLiteral("external during save as\n"), 10000);
}

// mvp-reader-4-persistence AC-2: on a dirty document the same dialog asks no
// conflict question before the Save As; the copy is written and the deferred
// change is dropped once the source is no longer the open document.
void TestMainWindow::confirmedSaveAsOnADirtyDocumentAsksNoConflict()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("dirty save as"));
    const QString edited = window->sourceEditor()->text();

    const QString copy = dir_->path() + QStringLiteral("/copy.md");
    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    window->setSaveAsHandler([this, &changed, &copy](const QString&) {
        (void)trimark::test::writeFile(markdown_, QByteArray("external dirty save as\n"));
        (void)changed.wait(10000);
        return copy;
    });

    window->saveCurrentDocumentAs();

    QTRY_COMPARE(readBytes(copy), edited.toUtf8());
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("copy.md"));
    QCOMPARE(conflictCalls, 0);
    QTRY_VERIFY(!application_->documentManager().isDirty());
    QCOMPARE(window->sourceEditor()->text(), edited);

    // No deferred conflict dialog fires after the Save As either: the change was
    // reported for the source file.
    drainEvents(300);
    QCOMPARE(conflictCalls, 0);
    QVERIFY(!window->autoSaveController().isPaused());
}

// mvp-reader-4-persistence AC-2: a confirmed reload supersedes the watcher
// result that arrived during its confirmation: no conflict dialog, the reload
// happens.
void TestMainWindow::confirmedReloadDropsTheDeferredChange()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("reload while deferred"));

    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    int confirmations = 0;
    window->setConfirmationHandler([this, &changed, &confirmations](const QString&,
                                                                   const QString&) {
        ++confirmations;
        (void)trimark::test::writeFile(markdown_, QByteArray("external reload\n"));
        (void)changed.wait(10000);
        return true;
    });

    auto* reload = window->findChild<QAction*>(QStringLiteral("actionReload"));
    QVERIFY(reload != nullptr);
    QVERIFY(reload->isEnabled());
    reload->trigger();

    QCOMPARE(confirmations, 1);
    QCOMPARE(conflictCalls, 0);
    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(),
                              QStringLiteral("external reload\n"), 10000);
    QVERIFY(!application_->documentManager().isDirty());
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));

    drainEvents(300);
    QCOMPARE(conflictCalls, 0);
}

// mvp-reader-4-persistence AC-2: the automatic reload of a clean document uses
// the same load path: the editor is read-only while it runs.
void TestMainWindow::automaticReloadKeepsTheEditorReadOnly()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("external auto\n")));
    QVERIFY(changed.wait(10000));

    // The reload is pending: the editor holds the text that is being replaced.
    QVERIFY(application_->documentManager().isLoadInFlight());
    QVERIFY(window->sourceEditor()->isReadOnly());
    QTest::keyClick(window->sourceEditor()->editor(), Qt::Key_X);
    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(),
                              QStringLiteral("external auto\n"), 10000);
    QVERIFY(!window->sourceEditor()->isReadOnly());
}

// mvp-reader-4-persistence AC-2: a confirmed Save As that fails re-evaluates
// the watcher result that arrived while its dialog was open: the source is
// still the current document, so the deferred clean change reloads it.
void TestMainWindow::failedSaveAsReevaluatesTheDeferredChange()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));

    // A target in a directory that does not exist: QSaveFile cannot open it.
    const QString missing = dir_->path() + QStringLiteral("/missing/copy.md");
    QSignalSpy changed(&application_->documentManager(),
                       &trimark::core::DocumentManager::externalChange);
    int conflictCalls = 0;
    window->setConflictHandler([&conflictCalls] {
        ++conflictCalls;
        return trimark::ui::MainWindow::ConflictChoice::Cancel;
    });
    window->setSaveAsHandler([this, &changed, &missing](const QString&) {
        (void)trimark::test::writeFile(markdown_, QByteArray("external after failed save as\n"));
        (void)changed.wait(10000);
        return missing;
    });

    window->saveCurrentDocumentAs();

    QTRY_COMPARE_WITH_TIMEOUT(window->sourceEditor()->text(),
                              QStringLiteral("external after failed save as\n"), 10000);
    QVERIFY(!QFile::exists(missing));
    QCOMPARE(conflictCalls, 0);
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));
    QVERIFY(!application_->documentManager().isDirty());
}

// file-creation AC-1: the action exists only with an open folder, carries the
// standard "New" shortcut and is the first File entry.
void TestMainWindow::newFileActionNeedsAnOpenFolder()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* action = window->findChild<QAction*>(QStringLiteral("newFileAction"));
    QVERIFY(action != nullptr);
    QCOMPARE(action->shortcut(), QKeySequence(QKeySequence::New));
    QVERIFY(!action->isEnabled());

    QMenu* fileMenu = window->findChild<QMenu*>(QStringLiteral("menuFile"));
    QVERIFY(fileMenu != nullptr);
    const QList<QAction*> fileActions = fileMenu->actions();
    QVERIFY(!fileActions.isEmpty());
    QCOMPARE(fileActions.first(), action);

    window->openFolder(dir_->path());
    QVERIFY(action->isEnabled());
}

// new-file-access AC-1: the main toolbar starts with the new-file action, which
// carries a bundled icon and is enabled exactly while a folder is open.
void TestMainWindow::newFileToolbarButtonComesFirst()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* toolBar = window->findChild<QToolBar*>(QStringLiteral("mainToolBar"));
    QVERIFY(toolBar != nullptr);
    auto* action = window->findChild<QAction*>(QStringLiteral("newFileAction"));
    QVERIFY(action != nullptr);

    const QList<QAction*> toolbarActions = toolBar->actions();
    QVERIFY(!toolbarActions.isEmpty());
    QCOMPARE(toolbarActions.first(), action);
    QVERIFY(!action->icon().isNull());
    QVERIFY(!action->isEnabled());

    window->openFolder(dir_->path());
    QVERIFY(action->isEnabled());
}

// file-creation AC-1: the target folder is the selected folder, the folder of
// the selected file, or the opened root when nothing is selected.
void TestMainWindow::newFileTargetFolderFollowsTheExplorerSelection()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

    QStringList folders;
    window->setNewFileNameHandler(
        [&folders](const QString& folder, const QString&) -> std::optional<QString> {
            folders.append(folder);
            return std::nullopt;
        });
    auto* action = window->findChild<QAction*>(QStringLiteral("newFileAction"));
    QVERIFY(action != nullptr);

    window->explorer()->view()->setCurrentIndex(QModelIndex());
    QVERIFY(window->explorer()->selectedPath().isEmpty());
    action->trigger();
    QCOMPARE(folders.size(), 1);
    QCOMPARE(QFileInfo(folders.at(0)).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());

    const QModelIndex chapter = indexOfFile(QStringLiteral("chapter"));
    QVERIFY(chapter.isValid());
    window->explorer()->view()->setCurrentIndex(chapter);
    action->trigger();
    QCOMPARE(folders.size(), 2);
    QCOMPARE(QFileInfo(folders.at(1)).absoluteFilePath(),
             QFileInfo(dir_->path() + QStringLiteral("/chapter")).absoluteFilePath());

    const QModelIndex note = indexOfFile(QStringLiteral("note.md"));
    QVERIFY(note.isValid());
    window->explorer()->view()->setCurrentIndex(note);
    action->trigger();
    QCOMPARE(folders.size(), 3);
    QCOMPARE(QFileInfo(folders.at(2)).absoluteFilePath(),
             QFileInfo(dir_->path()).absoluteFilePath());
}

// file-creation AC-2: an empty or invalid name asks again with the message;
// cancelling creates nothing.
void TestMainWindow::newFileAsksAgainAfterAnInvalidName()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    QStringList errors;
    int calls = 0;
    window->setNewFileNameHandler(
        [&errors, &calls](const QString&, const QString& error) -> std::optional<QString> {
            errors.append(error);
            ++calls;
            if (calls == 1) {
                return QStringLiteral("bad/name");
            }
            if (calls == 2) {
                return QStringLiteral("   ");
            }
            return std::nullopt;
        });

    auto* action = window->findChild<QAction*>(QStringLiteral("newFileAction"));
    QVERIFY(action != nullptr);
    action->trigger();

    QCOMPARE(calls, 3);
    QVERIFY(errors.at(0).isEmpty());
    QVERIFY(!errors.at(1).isEmpty());
    QVERIFY(!errors.at(2).isEmpty());
    QVERIFY(!QFileInfo::exists(dir_->path() + QStringLiteral("/bad/name.md")));
    // Nothing was created next to the fixtures.
    const QStringList created = QDir(dir_->path()).entryList({QStringLiteral("*.md")},
                                                             QDir::Files);
    QCOMPARE(created.size(), 3);
}

// file-creation AC-2 AC-3 AC-4: the new file is created empty, becomes the
// current document, is selected in the explorer and the previous document is
// saved like on every file switch.
void TestMainWindow::newFileCreatesSelectsAndOpensTheFile()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));

    int calls = 0;
    window->setNewFileNameHandler(
        [&calls](const QString&, const QString&) -> std::optional<QString> {
            ++calls;
            if (calls == 1) {
                return QStringLiteral("fresh");
            }
            return std::nullopt;
        });

    auto* action = window->findChild<QAction*>(QStringLiteral("newFileAction"));
    QVERIFY(action != nullptr);
    action->trigger();

    const QString fresh = dir_->path() + QStringLiteral("/fresh.md");
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(application_->documentManager().currentPath()).fileName(),
                              QStringLiteral("fresh.md"), 20000);
    QVERIFY(QFileInfo(fresh).isFile());
    QCOMPARE(QFileInfo(fresh).size(), 0);
    QTRY_VERIFY(window->sourceEditor()->text().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(window->explorer()->selectedPath()).canonicalFilePath(),
                              QFileInfo(fresh).canonicalFilePath(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(
        !window->previewWidget()->contentHtml().contains(QStringLiteral(">Hello</h1>")), 20000);

    // The unsaved edit of the previous document reached its file first.
    QVERIFY(readBytes(markdown_).contains("unsaved"));
}

// file-creation AC-3: an existing name is reported, the file keeps its content
// and nothing is opened.
void TestMainWindow::newFileRefusesAnExistingName()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());

    QStringList errors;
    int calls = 0;
    window->setNewFileNameHandler(
        [&errors, &calls](const QString&, const QString& error) -> std::optional<QString> {
            errors.append(error);
            ++calls;
            if (calls == 1) {
                return QStringLiteral("note");
            }
            return std::nullopt;
        });

    auto* action = window->findChild<QAction*>(QStringLiteral("newFileAction"));
    QVERIFY(action != nullptr);
    action->trigger();

    QCOMPARE(calls, 2);
    QVERIFY(!errors.at(1).isEmpty());
    QVERIFY(errors.at(1).contains(QStringLiteral("note.md")));
    QCOMPARE(readBytes(markdown_), QByteArray("# Hello\n\nWorld\n"));
    QVERIFY(application_->documentManager().currentPath().isEmpty());
}

// new-file-access AC-3: the context entry creates the file in the clicked
// subfolder, opens it and selects it like a file-creation dialog does.
void TestMainWindow::newFileContextMenuCreatesInTheClickedFolder()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

    int calls = 0;
    window->setNewFileNameHandler(
        [&calls](const QString&, const QString&) -> std::optional<QString> {
            ++calls;
            return calls == 1 ? std::optional<QString>(QStringLiteral("inside")) : std::nullopt;
        });

    const QModelIndex chapter = indexOfFile(QStringLiteral("chapter"));
    QVERIFY(chapter.isValid());
    const std::unique_ptr<QMenu> menu = window->explorer()->createContextMenu(
        window->explorer()->view()->visualRect(chapter).center());
    QVERIFY(menu != nullptr);
    const QList<QAction*> actions = menu->actions();
    actions.first()->trigger();

    const QString fresh = dir_->path() + QStringLiteral("/chapter/inside.md");
    QCOMPARE(calls, 1);
    QVERIFY(QFileInfo(fresh).isFile());
    QCOMPARE(QFileInfo(fresh).size(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(application_->documentManager().currentPath()).canonicalFilePath(),
                              QFileInfo(fresh).canonicalFilePath(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(QFileInfo(window->explorer()->selectedPath()).canonicalFilePath(),
                              QFileInfo(fresh).canonicalFilePath(), 20000);
}

// new-file-access AC-3: cancelling the name dialog of the context entry creates
// nothing and opens nothing.
void TestMainWindow::newFileContextMenuCancelCreatesNothing()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

    int calls = 0;
    window->setNewFileNameHandler(
        [&calls](const QString&, const QString&) -> std::optional<QString> {
            ++calls;
            return std::nullopt;
        });

    const QModelIndex chapter = indexOfFile(QStringLiteral("chapter"));
    QVERIFY(chapter.isValid());
    const std::unique_ptr<QMenu> menu = window->explorer()->createContextMenu(
        window->explorer()->view()->visualRect(chapter).center());
    QVERIFY(menu != nullptr);
    const QList<QAction*> actions = menu->actions();
    actions.first()->trigger();

    QCOMPARE(calls, 1);
    QVERIFY(!QFileInfo::exists(dir_->path() + QStringLiteral("/chapter/cancel.md")));
    QVERIFY(application_->documentManager().currentPath().isEmpty());
}

// new-file-access AC-3: a folder captured before the root changed is stale and
// neither asks for a name nor creates a file.
void TestMainWindow::newFileContextMenuStaleFolderCreatesNothing()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);

    const QModelIndex chapter = indexOfFile(QStringLiteral("chapter"));
    QVERIFY(chapter.isValid());
    const std::unique_ptr<QMenu> menu = window->explorer()->createContextMenu(
        window->explorer()->view()->visualRect(chapter).center());
    QVERIFY(menu != nullptr);

    QTemporaryDir other;
    QVERIFY(other.isValid());
    window->openFolder(other.path());

    int calls = 0;
    window->setNewFileNameHandler(
        [&calls](const QString&, const QString&) -> std::optional<QString> {
            ++calls;
            return QStringLiteral("stale");
        });
    const QList<QAction*> actions = menu->actions();
    actions.first()->trigger();

    QCOMPARE(calls, 0);
    QVERIFY(!QFileInfo::exists(dir_->path() + QStringLiteral("/chapter/stale.md")));
    QVERIFY(!QFileInfo::exists(other.path() + QStringLiteral("/stale.md")));
    QVERIFY(application_->documentManager().currentPath().isEmpty());
}

// file-deletion AC-2: the confirmation receives the file and its unsaved
// changes; cancelling changes nothing.
void TestMainWindow::trashAsksWithTheFileAndCancellingKeepsIt()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));

    QStringList asked;
    QStringList roots;
    bool unsavedSeen = false;
    window->setTrashConfirmationHandler(
        [&asked, &unsavedSeen](const QString& path, bool hasUnsavedChanges) {
            asked.append(path);
            unsavedSeen = hasUnsavedChanges;
            return false;
        });
    int trashCalls = 0;
    window->setTrashFunction(
        [&roots, &trashCalls](const QString& root, const QString&) -> std::expected<void, QString> {
            roots.append(root);
            ++trashCalls;
            return {};
        });

    trashFile(QStringLiteral("note.md"));

    QCOMPARE(asked.size(), 1);
    QCOMPARE(QFileInfo(asked.first()).canonicalFilePath(),
             QFileInfo(markdown_).canonicalFilePath());
    QVERIFY(unsavedSeen);
    QCOMPARE(trashCalls, 0);
    QVERIFY(QFileInfo::exists(markdown_));
    QCOMPARE(application_->documentManager().currentPath(), QFileInfo(markdown_).absoluteFilePath());
    QVERIFY(window->sourceEditor()->text().contains(QStringLiteral("unsaved")));
    QVERIFY(application_->documentManager().isDirty());

    // A clean document reports no unsaved changes; a folder click never asks.
    window->openFile(dir_->path() + QStringLiteral("/a.md"));
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("a.md"));
    window->setTrashConfirmationHandler(
        [&asked, &unsavedSeen](const QString& path, bool hasUnsavedChanges) {
            asked.append(path);
            unsavedSeen = hasUnsavedChanges;
            return false;
        });
    trashFile(QStringLiteral("a.md"));
    QCOMPARE(asked.size(), 2);
    QVERIFY(!unsavedSeen);
    QCOMPARE(trashCalls, 0);
    QVERIFY(QFileInfo::exists(dir_->path() + QStringLiteral("/a.md")));
}

// file-deletion AC-2: the production confirmation names the file, warns about
// unsaved changes and keeps Cancel as the default and the Escape button.
void TestMainWindow::trashDialogNamesTheFileAndDefaultsToCancel()
{
    constexpr const char* kContext = "trimark::ui::MainWindow";
    const QPointer<QMessageBox> clean(
        trimark::ui::MainWindow::createTrashDialog(nullptr, markdown_, false));
    QVERIFY(clean != nullptr);
    QCOMPARE(clean->windowTitle(), QCoreApplication::translate(kContext, "Move to Trash"));
    QCOMPARE(clean->text(),
             QCoreApplication::translate(kContext, "Move \"%1\" to the trash?")
                 .arg(QStringLiteral("note.md")));
    QVERIFY(clean->defaultButton() != nullptr);
    QCOMPARE(clean->defaultButton()->objectName(), QStringLiteral("trashCancelButton"));
    QVERIFY(clean->escapeButton() != nullptr);
    QCOMPARE(clean->escapeButton()->objectName(), QStringLiteral("trashCancelButton"));

    bool foundTrashButton = false;
    const QList<QAbstractButton*> buttons = clean->buttons();
    for (QAbstractButton* button : buttons) {
        if (button->objectName() == QStringLiteral("trashConfirmButton")) {
            foundTrashButton = true;
            QCOMPARE(button->text(), QCoreApplication::translate(kContext, "Move to Trash"));
        }
    }
    QVERIFY(foundTrashButton);
    delete clean.data();

    const QPointer<QMessageBox> dirty(
        trimark::ui::MainWindow::createTrashDialog(nullptr, markdown_, true));
    QVERIFY(dirty != nullptr);
    QVERIFY(dirty->text().contains(
        QCoreApplication::translate(kContext, "Its unsaved changes will be lost.")));
    QCOMPARE(dirty->defaultButton()->objectName(), QStringLiteral("trashCancelButton"));
    delete dirty.data();
}

// file-deletion AC-3: a failing move shows the system's message and changes
// nothing: file, open document and unsaved text stay.
void TestMainWindow::trashFailureKeepsFileAndDocument()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));

    window->setTrashConfirmationHandler([](const QString&, bool) { return true; });
    window->setTrashFunction(
        [](const QString&, const QString&) -> std::expected<void, QString> {
            return std::unexpected(QStringLiteral("The Trash is not available."));
        });

    trashFile(QStringLiteral("note.md"));

    QCOMPARE(window->statusBar()->currentMessage(),
             QStringLiteral("The Trash is not available."));
    QVERIFY(QFileInfo::exists(markdown_));
    QVERIFY(readBytes(markdown_) != QByteArray());
    QCOMPARE(application_->documentManager().currentPath(), QFileInfo(markdown_).absoluteFilePath());
    QVERIFY(window->sourceEditor()->text().contains(QStringLiteral("unsaved")));
    QVERIFY(application_->documentManager().isDirty());
    QVERIFY(window->findChild<QAction*>(QStringLiteral("actionSave"))->isEnabled());
}

// file-deletion AC-4: moving the open dirty document to the trash closes it:
// empty editor, preview and contents, Save disabled, no file in the title, and
// neither the pending auto save nor a late render brings it back.
void TestMainWindow::trashingTheOpenDirtyDocumentClosesIt()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));
    // A pending edit would be auto-saved within this delay if it were still
    // scheduled; the close has to stop that.
    window->autoSaveController().setInterval(50);

    QTemporaryDir trashDir;
    QVERIFY(trashDir.isValid());
    QStringList trashed;
    window->setTrashFunction(
        [&trashed, &trashDir](const QString&, const QString& path) -> std::expected<void, QString> {
            trashed.append(path);
            const QString target = trashDir.path() + QLatin1Char('/')
                                   + QFileInfo(path).fileName();
            if (!QFile::rename(path, target)) {
                return std::unexpected(QStringLiteral("could not move the file"));
            }
            return {};
        });
    window->setTrashConfirmationHandler([](const QString&, bool) { return true; });

    trashFile(QStringLiteral("note.md"));

    QCOMPARE(trashed.size(), 1);
    QCOMPARE(QFileInfo(trashed.first()).canonicalFilePath(),
             QFileInfo(markdown_).canonicalFilePath());
    QVERIFY(!QFileInfo::exists(markdown_));
    QCOMPARE(application_->documentManager().currentPath(), QString());
    QVERIFY(window->sourceEditor()->text().isEmpty());
    QVERIFY(window->sourceEditor()->isReadOnly());
    // AC-3: the moved file disappears from the Explorer.
    QTRY_VERIFY_WITH_TIMEOUT(!indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    QVERIFY(!window->findChild<QAction*>(QStringLiteral("actionSave"))->isEnabled());
    QVERIFY(!window->findChild<QAction*>(QStringLiteral("actionSaveAs"))->isEnabled());
    QVERIFY(!window->findChild<QAction*>(QStringLiteral("actionReload"))->isEnabled());
    QCOMPARE(window->windowTitle(), QStringLiteral("TriMark"));
    QVERIFY(window->explorer()->selectedPath().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(!window->previewWidget()->contentHtml().contains(
                                 QStringLiteral("Hello")),
                             20000);
    trimark::widgets::OutlineWidget* outline = window->sidePanel()->outlineWidget();
    QCOMPARE(outline->tree()->topLevelItemCount(), 0);
    QCOMPARE(outline->placeholder()->text(),
             QCoreApplication::translate("trimark::widgets::OutlineWidget", "No document open"));

    // The pending auto save and the debounced render belong to the closed
    // document and neither recreate the file nor refill the panels.
    drainEvents(700);
    QVERIFY(!QFileInfo::exists(markdown_));
    QVERIFY(application_->documentManager().currentPath().isEmpty());
    QVERIFY(window->sourceEditor()->text().isEmpty());
    QVERIFY(!window->previewWidget()->contentHtml().contains(QStringLiteral("Hello")));
    QCOMPARE(outline->placeholder()->text(),
             QCoreApplication::translate("trimark::widgets::OutlineWidget", "No document open"));

    // Opening another file afterwards behaves like a normal click again.
    clickFile(QStringLiteral("a.md"));
    QTRY_COMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
                 QStringLiteral("a.md"));
    QVERIFY(!window->sourceEditor()->isReadOnly());
    QCOMPARE(window->sourceEditor()->text(), QStringLiteral("# A\n"));
}

// file-deletion AC-4: trashing a symlink to the open document moves only the
// link; the open document, its unsaved text and its target file stay.
// trash-symlinks AC-1: the link is judged by its own location, not its target.
void TestMainWindow::trashingASymlinkKeepsTheOpenTarget()
{
#ifdef Q_OS_WIN
    QSKIP("symlinks need extra privileges on Windows");
#else
    const QString link = dir_->path() + QStringLiteral("/link.md");
    QVERIFY(QFile::link(markdown_, link));
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("link.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));

    QTemporaryDir trashDir;
    QVERIFY(trashDir.isValid());
    QStringList trashed;
    window->setTrashFunction(
        [&trashed, &trashDir](const QString&, const QString& path) -> std::expected<void, QString> {
            trashed.append(path);
            // rename() moves the link itself, like QFile::moveToTrash.
            if (!QFile::rename(path, trashDir.path() + QStringLiteral("/link.md"))) {
                return std::unexpected(QStringLiteral("could not move the link"));
            }
            return {};
        });
    bool askedAboutUnsavedChanges = true;
    window->setTrashConfirmationHandler(
        [&askedAboutUnsavedChanges](const QString&, bool dirtyOpenDocument) {
            askedAboutUnsavedChanges = dirtyOpenDocument;
            return true;
        });

    trashFile(QStringLiteral("link.md"));

    QCOMPARE(trashed.size(), 1);
    QCOMPARE(QFileInfo(trashed.first()).fileName(), QStringLiteral("link.md"));
    QVERIFY(!askedAboutUnsavedChanges);
    QVERIFY(!QFileInfo(link).isSymLink());
    QVERIFY(QFileInfo::exists(markdown_));
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("note.md"));
    QVERIFY(application_->documentManager().isDirty());
    QVERIFY(window->sourceEditor()->text().contains(QStringLiteral("unsaved")));
    QVERIFY(!window->sourceEditor()->isReadOnly());
#endif
}

// file-deletion AC-3: a symlink inside the opened folder whose target lies
// outside is judged by its own location: the link is moved, the target stays.
// trash-symlinks AC-2: the link inside the folder is moved, the outside target stays.
void TestMainWindow::trashingASymlinkToAnOutsideFileMovesTheLink()
{
#ifdef Q_OS_WIN
    QSKIP("symlinks need extra privileges on Windows");
#else
    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString target = outside.path() + QStringLiteral("/outside.md");
    QVERIFY(trimark::test::writeFile(target, QByteArray("# Outside\n")));
    const QString link = dir_->path() + QStringLiteral("/outside-link.md");
    QVERIFY(QFile::link(target, link));
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("outside-link.md")).isValid(), 20000);

    QTemporaryDir trashDir;
    QVERIFY(trashDir.isValid());
    QStringList trashed;
    window->setTrashFunction(
        [&trashed, &trashDir](const QString&, const QString& path) -> std::expected<void, QString> {
            trashed.append(path);
            if (!QFile::rename(path, trashDir.path() + QStringLiteral("/outside-link.md"))) {
                return std::unexpected(QStringLiteral("could not move the link"));
            }
            return {};
        });
    window->setTrashConfirmationHandler([](const QString&, bool) { return true; });

    trashFile(QStringLiteral("outside-link.md"));

    QCOMPARE(trashed.size(), 1);
    QCOMPARE(QFileInfo(trashed.first()).fileName(), QStringLiteral("outside-link.md"));
    QVERIFY(!QFileInfo(link).isSymLink());
    QVERIFY(QFileInfo::exists(target));
    QTRY_VERIFY_WITH_TIMEOUT(!indexOfFile(QStringLiteral("outside-link.md")).isValid(), 20000);
#endif
}

// trash-symlinks AC-3: on a case-insensitive volume a path that differs from
// the open document only in case still counts as the open document.
void TestMainWindow::trashingTheOpenDocumentInAnotherCaseClosesIt()
{
    const QString otherCase = dir_->path() + QStringLiteral("/NOTE.md");
    if (!QFileInfo::exists(otherCase)) {
        QSKIP("the temporary folder is on a case-sensitive volume");
    }
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("note.md")).isValid(), 20000);
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));

    QTemporaryDir trashDir;
    QVERIFY(trashDir.isValid());
    window->setTrashFunction(
        [&trashDir](const QString&, const QString& path) -> std::expected<void, QString> {
            if (!QFile::rename(path, trashDir.path() + QStringLiteral("/note.md"))) {
                return std::unexpected(QStringLiteral("could not move the file"));
            }
            return {};
        });
    bool warnedAboutUnsavedChanges = false;
    window->setTrashConfirmationHandler(
        [&warnedAboutUnsavedChanges](const QString&, bool dirtyOpenDocument) {
            warnedAboutUnsavedChanges = dirtyOpenDocument;
            return true;
        });

    QVERIFY(QMetaObject::invokeMethod(window, "moveFileToTrash", Qt::DirectConnection,
                                      Q_ARG(QString, otherCase)));

    QVERIFY(warnedAboutUnsavedChanges);
    QVERIFY(!QFileInfo::exists(markdown_));
    QCOMPARE(application_->documentManager().currentPath(), QString());
    QVERIFY(window->sourceEditor()->isReadOnly());
}

// windows-path-case AC-3: trashing an open symlink addressed in another spelling warns and closes it while the target stays.
void TestMainWindow::trashingTheOpenSymlinkInAnotherCaseClosesIt()
{
    const QString otherCase = dir_->path() + QStringLiteral("/NOTE.md");
    if (!QFileInfo::exists(otherCase)) {
        QSKIP("the temporary folder is on a case-sensitive volume");
    }
    const QString link = dir_->path() + QStringLiteral("/link.md");
    std::error_code error;
    std::filesystem::create_symlink(QFileInfo(markdown_).filesystemFilePath(),
                                    QFileInfo(link).filesystemFilePath(), error);
    if (error) {
        QSKIP("symlinks are not available on this volume");
    }
    const QByteArray targetBytes("# Hello\n\nWorld\n");
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("link.md")).isValid(), 20000);
    window->openFile(link);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("unsaved"));

    QTemporaryDir trashDir;
    QVERIFY(trashDir.isValid());
    QStringList trashed;
    window->setTrashFunction(
        [&trashed, &trashDir](const QString&, const QString& path) -> std::expected<void, QString> {
            trashed.append(path);
            if (!QFile::rename(path, trashDir.path() + QStringLiteral("/link.md"))) {
                return std::unexpected(QStringLiteral("could not move the link"));
            }
            return {};
        });
    bool warnedAboutUnsavedChanges = false;
    window->setTrashConfirmationHandler(
        [&warnedAboutUnsavedChanges](const QString&, bool dirtyOpenDocument) {
            warnedAboutUnsavedChanges = dirtyOpenDocument;
            return true;
        });

    const QString linkOtherCase = dir_->path() + QStringLiteral("/LINK.md");
    QVERIFY(QMetaObject::invokeMethod(window, "moveFileToTrash", Qt::DirectConnection,
                                      Q_ARG(QString, linkOtherCase)));

    QCOMPARE(trashed.size(), 1);
    QVERIFY(warnedAboutUnsavedChanges);
    QCOMPARE(application_->documentManager().currentPath(), QString());
    QVERIFY(window->sourceEditor()->text().isEmpty());
    QVERIFY(window->sourceEditor()->isReadOnly());
    QVERIFY(QFileInfo::exists(markdown_));
    QCOMPARE(readBytes(markdown_), targetBytes);
    QVERIFY(!QFileInfo(link).isSymLink());
}

// file-deletion AC-4: while a save of the open document runs, the entry does
// nothing but say so in the status bar.
void TestMainWindow::trashWhileTheDocumentIsBusyOnlyShowsTheMessage()
{
    const QString large = dir_->path() + QStringLiteral("/large.md");
    QVERIFY(trimark::test::writeFile(large, QByteArray(qsizetype(1024) * 1024, 'a')));
    trimark::ui::MainWindow* window = application_->mainWindow();
    window->openFolder(dir_->path());
    QTRY_VERIFY_WITH_TIMEOUT(indexOfFile(QStringLiteral("large.md")).isValid(), 20000);
    window->openFile(large);
    QTRY_VERIFY_WITH_TIMEOUT(!window->sourceEditor()->text().isEmpty(), 20000);
    makeDirty(QStringLiteral("unsaved"));

    int confirmCalls = 0;
    int trashCalls = 0;
    window->setTrashConfirmationHandler([&confirmCalls](const QString&, bool) {
        ++confirmCalls;
        return true;
    });
    window->setTrashFunction(
        [&trashCalls](const QString&, const QString&) -> std::expected<void, QString> {
            ++trashCalls;
            return {};
        });

    window->saveCurrentDocument();
    QVERIFY(application_->documentManager().isSaveInFlight());
    trashFile(QStringLiteral("large.md"));

    QCOMPARE(confirmCalls, 0);
    QCOMPARE(trashCalls, 0);
    QCOMPARE(window->statusBar()->currentMessage(),
             QCoreApplication::translate("trimark::ui::MainWindow",
                                         "The file is being saved or loaded. Try again in a "
                                         "moment."));
    QTRY_VERIFY_WITH_TIMEOUT(!application_->documentManager().isSaveInFlight(), 20000);
    QVERIFY(QFileInfo::exists(large));
    QCOMPARE(QFileInfo(application_->documentManager().currentPath()).fileName(),
             QStringLiteral("large.md"));
}

// file-creation AC-5: the status bar shows "TriMark <version>" permanently and
// a temporary message does not replace it.
void TestMainWindow::statusBarShowsTheVersionPermanently()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    auto* label = window->findChild<QLabel*>(QStringLiteral("versionLabel"));
    QVERIFY(label != nullptr);
    const QString expected =
        QStringLiteral("TriMark ") + trimark::core::applicationVersion();
    QCOMPARE(label->text(), expected);
    QVERIFY(label->isVisible());

    window->statusBar()->showMessage(QStringLiteral("temporary"), 5000);
    QCoreApplication::processEvents();
    QCOMPARE(label->text(), expected);
    QVERIFY(label->isVisible());
}

int main(int argc, char* argv[])
{
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);

    QApplication app(argc, argv);
    // Closing the main window in a test must not end the test run.
    QApplication::setQuitOnLastWindowClosed(false);
    TestMainWindow test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_mainwindow.moc"
