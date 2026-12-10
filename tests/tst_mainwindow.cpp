/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_mainwindow.cpp
 * @brief Tests for the MVP wiring of panels, layout, menus, settings and close handling.
 */
#include "app/Application.hpp"
#include "core/BuildInfo.hpp"
#include "core/DocumentManager.hpp"
#include "core/LayoutState.hpp"
#include "core/SettingsManager.hpp"
#include "core/Theme.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "ui/AboutDialog.hpp"
#include "ui/MainWindow.hpp"
#include "ui/PreferencesDialog.hpp"
#include "widgets/ExplorerWidget.hpp"
#include "widgets/MarkdownFileFilterProxy.hpp"
#include "widgets/PreviewWidget.hpp"
#include "widgets/SourceEditorWidget.hpp"

#include "TestFiles.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QModelIndex>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTreeView>
#include <QWebEngineUrlScheme>

#include <memory>

using trimark::core::LayoutMode;
using trimark::core::PanelId;
using trimark::core::ThemePreference;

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
    void swapAndResetRearrangeExistingPanels();
    void menusAndShortcutsFollowTheSpecification();
    void aboutDialogShowsVersionsAndNotices();
    void extensionCommandsAppearInMenu();
    void preferencesApplyImmediately();
    void preferencesDialogIsDeletedOnEscape();
    void reloadAndCloseConfirmBeforeDiscarding();
    void restoresPersistedSessionOnNextStart();

private:
    [[nodiscard]] QModelIndex indexOfFile(const QString& fileName) const;
    void clickFile(const QString& fileName);
    void makeDirty(const QString& suffix);

    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QSettings> settings_;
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

    // Tests never touch the user's real settings: their own ini file instead.
    settings_ = std::make_unique<QSettings>(root + QStringLiteral("/trimark-settings.ini"),
                                            QSettings::IniFormat);
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    QVERIFY(application_->mainWindow() != nullptr);
    application_->show();
}

void TestMainWindow::cleanup()
{
    application_.reset();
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

void TestMainWindow::makeDirty(const QString& suffix)
{
    QPlainTextEdit* editor = application_->mainWindow()->sourceEditor()->editor();
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("\n") + suffix);
    QTRY_VERIFY(application_->documentManager().isDirty());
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

// mvp-reader-3-layout AC-2: Swap and Reset rearrange the existing panel widgets.
void TestMainWindow::swapAndResetRearrangeExistingPanels()
{
    trimark::ui::MainWindow* window = application_->mainWindow();
    QWidget* explorer = window->explorer();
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
    QCOMPARE(window->explorer(), explorer);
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

// mvp-reader-3-layout AC-8: Reload is disabled without a document, asks nothing
// without unsaved changes, and Reload, Exit and closing ask before discarding.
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
    QVERIFY(questions.first().contains(QStringLiteral("reload")));
    QVERIFY(window->sourceEditor()->text().endsWith(QStringLiteral("unsaved")));
    QVERIFY(application_->documentManager().isDirty());

    allow = true;
    reload->trigger();
    QCOMPARE(questions.size(), 2);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    QTRY_VERIFY(!application_->documentManager().isDirty());

    // Closing with unsaved changes: Cancel keeps the window open.
    makeDirty(QStringLiteral("again"));
    allow = false;
    window->close();
    QCOMPARE(questions.size(), 3);
    QVERIFY(questions.last().contains(QStringLiteral("quit")));
    QVERIFY(window->isVisible());

    // Exit goes through the same close event; Cancel keeps the window open.
    exit->trigger();
    QCOMPARE(questions.size(), 4);
    QVERIFY(window->isVisible());
    QVERIFY(application_->documentManager().isDirty());

    // ... and confirming closes the window and persists the session.
    allow = true;
    exit->trigger();
    QCOMPARE(questions.size(), 5);
    QVERIFY(!window->isVisible());
    QVERIFY(!settings_->value(QStringLiteral("window/geometry")).toByteArray().isEmpty());
    QCOMPARE(settings_->value(QStringLiteral("session/lastFolder")).toString(),
             QFileInfo(dir_->path()).absoluteFilePath());

    // Closing with unsaved changes and confirming also closes the window.
    application_.reset();
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->show();
    window = application_->mainWindow();
    window->openFolder(dir_->path());
    window->openFile(markdown_);
    QTRY_COMPARE(window->sourceEditor()->text(), QStringLiteral("# Hello\n\nWorld\n"));
    makeDirty(QStringLiteral("final"));
    window->setConfirmationHandler([](const QString&, const QString&) { return true; });
    window->close();
    QVERIFY(!window->isVisible());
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
    QCOMPARE(restored->splitter()->widget(1), restored->explorer());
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
