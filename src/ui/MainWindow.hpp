/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MainWindow.hpp
 * @brief Main window: panels, layout, menus, saving, drops and close handling.
 */
#pragma once

#include "core/Document.hpp"
#include "core/DocumentManager.hpp"
#include "core/FileCreation.hpp"
#include "core/LayoutState.hpp"
#include "core/RenderPipeline.hpp"
#include "core/SettingsManager.hpp"

#include <QList>
#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <expected>
#include <functional>
#include <optional>

class QAction;
class QActionGroup;
class QCloseEvent;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QToolButton;
class QMenu;
class QMessageBox;
class QSplitter;

namespace trimark::core {
class AutoSaveController;
class ExtensionRegistry;
class RenderScheduler;
class SettingsManager;
class ThemeManager;
} // namespace trimark::core

namespace trimark::widgets {
class ExplorerWidget;
class PreviewWidget;
class SidePanelWidget;
class SourceEditorWidget;
} // namespace trimark::widgets

namespace trimark::ui {

class LayoutManager;
class PreferencesDialog;

/**
 * @brief Main window of the MVP: three panels, layout, menus and persistence.
 *
 * The window owns the panel widgets, the layout manager that arranges them and
 * the auto save controller. Selecting a file saves the current document first,
 * user edits schedule a render and an auto save, and rendered results reach the
 * preview. External changes, deletions and drop targets are resolved here; every
 * dialog is injectable so tests never block on a modal window.
 */
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    /** @brief What the conflict dialog asked for. */
    enum class ConflictChoice {
        Reload,
        KeepMine,
        Cancel,
    };

    /** @brief What the user chose when saving before a switch or quit failed. */
    enum class SaveFailureChoice {
        SaveAs,
        Discard,
        Cancel,
    };

    /**
     * @brief Decides whether unsaved edits may be discarded.
     *
     * Replaces the modal message box in tests; with no handler set the window
     * asks through a QMessageBox whose default button is Cancel.
     */
    using ConfirmationHandler =
        std::function<bool(const QString& question, const QString& confirmLabel)>;
    /** @brief Replaces the "Reload from disk" / "Keep my version" dialog. */
    using ConflictHandler = std::function<ConflictChoice()>;
    /** @brief Replaces the "Save As…" / "Discard changes" / "Cancel" dialog. */
    using SaveFailureHandler = std::function<SaveFailureChoice()>;
    /** @brief Replaces the Save As file dialog; returns an empty path on cancel. */
    using SaveAsHandler = std::function<QString(const QString& suggestedPath)>;
    /**
     * @brief Decides whether a file may be moved to the system trash.
     *
     * Receives the file and whether it is the open document with unsaved
     * changes; with no handler set the window asks through a QMessageBox whose
     * default button is Cancel.
     */
    using TrashConfirmationHandler =
        std::function<bool(const QString& path, bool hasUnsavedChanges)>;
    /**
     * @brief Performs the move to the system trash.
     *
     * Replaces the real QFile::moveToTrash in tests, so no test ever touches the
     * user's trash; the default is core::moveFileToTrash.
     */
    using TrashFunction =
        std::function<std::expected<void, QString>(const QString& root, const QString& path)>;
    /**
     * @brief Replaces the "New Markdown File" name dialog.
     *
     * Receives the target folder and the error of the previous attempt (empty
     * on the first try) and returns the name, or nullopt when cancelled.
     */
    using NewFileNameHandler =
        std::function<std::optional<QString>(const QString& folder, const QString& error)>;
    /**
     * @brief Opens a URL in the default browser.
     *
     * Replaces QDesktopServices::openUrl in tests (feature update-check).
     */
    using UrlOpener = std::function<void(const QUrl& url)>;

    MainWindow(core::DocumentManager& documentManager, core::RenderScheduler& renderScheduler,
               core::ThemeManager& themeManager, core::ExtensionRegistry& extensionRegistry,
               core::SettingsManager& settingsManager, QWidget* parent = nullptr);
    ~MainWindow() override;

    /** @brief Opens @p path as the explorer root without a dialog. */
    void openFolder(const QString& path);
    /** @brief Saves the current document first, then loads @p path. */
    void openFile(const QString& path);

    /**
     * @brief Opens a file handed over from outside (feature open-with).
     *
     * The first path that canOpenExternally() accepts is opened like a dropped
     * file: unsaved changes are asked about, and the file's folder becomes the
     * root when it lies outside the current one. When paths before it are
     * rejected, the status bar names the first of them.
     */
    void openExternalFiles(const QStringList& paths);
    /** @brief Shows, raises and activates the window (also when minimized). */
    void bringToFront();
    /**
     * @brief True for an absolute, not lexically rejected path of an existing
     *        regular file with a Markdown suffix.
     */
    [[nodiscard]] static bool canOpenExternally(const QString& path);

    /** @brief Applies @p state to the splitter, updates the actions and stores it. */
    void applyLayout(const core::LayoutState& state);
    /** @brief Current layout with the splitter sizes read back. */
    [[nodiscard]] core::LayoutState layoutState() const;
    [[nodiscard]] QSplitter* splitter() const noexcept;
    [[nodiscard]] LayoutManager* layoutManager() const noexcept;

    void setLayoutMode(core::LayoutMode mode);
    void swapPanels();
    void resetLayout();
    /** @brief Shows or hides the Explorer in the current view. */
    void setExplorerVisible(bool visible);
    /** @brief Switches the full-width preview and persists the choice. */
    void setPreviewFullWidth(bool enabled);
    /** @brief Selects the Files or Contents tab and persists the choice. */
    void selectSidePanelTab(core::SidePanelTab tab);

    void setConfirmationHandler(ConfirmationHandler handler);
    void setConflictHandler(ConflictHandler handler);
    void setSaveFailureHandler(SaveFailureHandler handler);
    void setSaveAsHandler(SaveAsHandler handler);
    void setNewFileNameHandler(NewFileNameHandler handler);
    void setTrashConfirmationHandler(TrashConfirmationHandler handler);
    void setTrashFunction(TrashFunction function);
    void setUrlOpener(UrlOpener opener);

    /**
     * @brief Shows "Version X.Y.Z available" in the status bar (feature update-check).
     *
     * An empty @p version hides the entry. A click opens the fixed page
     * core::kLatestReleasePageUrl, never a URL taken from a response.
     */
    void setAvailableUpdate(const QString& version);
    /** @brief The status-bar entry of setAvailableUpdate(). */
    [[nodiscard]] QToolButton* updateButton() const noexcept;

    /** @brief File -> Save. */
    void saveCurrentDocument();
    /** @brief File -> Save As. */
    void saveCurrentDocumentAs();
    /** @brief Handles dropped URLs; only one local Markdown file is accepted. */
    void dropUrls(const QList<QUrl>& urls);

    /**
     * @brief Builds the conflict dialog without running it.
     *
     * Production code calls exec() on it; tests inspect the buttons, the
     * default button and the Escape button without blocking.
     */
    [[nodiscard]] static QMessageBox* createConflictDialog(QWidget* parent, const QString& fileName);

    /**
     * @brief Builds the "Move to Trash" confirmation without running it.
     *
     * Production code calls exec() on it; tests inspect the buttons, the
     * default button and the Escape button without blocking. The dialog names
     * the file and, when @p hasUnsavedChanges, warns that they are lost.
     */
    [[nodiscard]] static QMessageBox* createTrashDialog(QWidget* parent, const QString& path,
                                                        bool hasUnsavedChanges);

    /** @brief Builds a preferences dialog connected to this window. */
    [[nodiscard]] PreferencesDialog* createPreferencesDialog();
    void showPreferences();

    [[nodiscard]] widgets::ExplorerWidget* explorer() const noexcept;
    [[nodiscard]] widgets::SidePanelWidget* sidePanel() const noexcept;
    [[nodiscard]] widgets::SourceEditorWidget* sourceEditor() const noexcept;
    [[nodiscard]] widgets::PreviewWidget* previewWidget() const noexcept;
    [[nodiscard]] core::AutoSaveController& autoSaveController() const noexcept;
    [[nodiscard]] QMenu* extensionsMenu() const noexcept;
    [[nodiscard]] QString rootPath() const;

Q_SIGNALS:
    /** @brief The preference "Check for updates at start" was changed in the dialog. */
    void checkForUpdatesChanged(bool enabled);

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    /** @brief Action held back until a save before a switch or quit succeeds. */
    enum class PendingAction {
        None,
        Open,
        Close,
    };

    void chooseFolder();
    void createPanels();
    void createActions();
    void createMenus();
    void createToolBar();
    void createExtensionMenu();
    void createStatusBar();
    void updateLayoutActions();
    void updateSidePanelActions();
    void updateDocumentActions();
    void updateRootActions();
    void updateWindowTitle();
    [[nodiscard]] QAction* actionForMode(core::LayoutMode mode) const;
    void reloadCurrentDocument();
    [[nodiscard]] QString newFileTargetFolder() const;
    [[nodiscard]] std::optional<QString> askNewFileName(const QString& folder,
                                                        const QString& error);
    [[nodiscard]] QString newFileErrorMessage(core::NewFileError error) const;
    [[nodiscard]] bool confirmDiscardIfDirty(const QString& question,
                                             const QString& confirmLabel);
    [[nodiscard]] bool askTrashConfirmation(const QString& path, bool hasUnsavedChanges);
    /** @brief Empties editor, preview and outline for the state without a document. */
    void showNoDocumentState();
    void persistSession();
    void handleDocumentLoaded(const core::Document& document);
    void handleRendered(const core::RenderResult& result);
    void handleTextEdited(const QString& text);
    void handleSaved();
    void handleSaveFailed(const QString& message);
    void handleExternalChange(bool hasLocalChanges);
    void handleFileRemoved();

    /** @brief Applies a preference once; re-entrant calls from the platform signal are ignored. */
    void applyAppearanceScheme(core::ThemePreference preference);
    /** @brief Re-applies a forced Light/Dark after the platform scheme changed. */
    void reapplyForcedColourScheme();

    void requestOpenFile(const QString& path, bool switchRootIfOutside);
    void performOpen(const QString& path, bool switchRootIfOutside);
    void startLoad(const QString& path);
    void setRootFolder(const QString& path);
    void startSave(core::SaveMode mode);
    void finishPendingAction();
    [[nodiscard]] ConflictChoice askConflict();
    [[nodiscard]] SaveFailureChoice askSaveFailure();
    [[nodiscard]] QString askSaveAsPath();
    void handleSaveConflict();
    void showConflictDialog();
    void showSaveFailureDialog();
    void finishModalDialogs();
    void discardAndClose();
    [[nodiscard]] bool isInsideRoot(const QString& path) const;

private Q_SLOTS:
    /** @brief File -> New Markdown File and the Explorer context menu. */
    void createNewMarkdownFileIn(const QString& folder);
    /** @brief Explorer context menu -> "Move to Trash". */
    void moveFileToTrash(const QString& path);

private:
    core::DocumentManager& documentManager_;
    core::RenderScheduler& renderScheduler_;
    core::ThemeManager& themeManager_;
    core::ExtensionRegistry& extensionRegistry_;
    core::SettingsManager& settingsManager_;

    widgets::ExplorerWidget* explorer_;
    widgets::SidePanelWidget* sidePanel_;
    widgets::SourceEditorWidget* sourceEditor_;
    widgets::PreviewWidget* previewWidget_;
    QSplitter* splitter_;
    LayoutManager* layoutManager_;
    core::AutoSaveController* autoSaveController_;

    QActionGroup* layoutActionGroup_;
    QActionGroup* sidePanelActionGroup_;
    QAction* newFileAction_;
    QAction* openFolderAction_;
    QAction* saveAction_;
    QAction* saveAsAction_;
    QAction* reloadAction_;
    QAction* exitAction_;
    QAction* explorerOnlyAction_;
    QAction* previewOnlyAction_;
    QAction* sourceOnlyAction_;
    QAction* twoPanelAction_;
    QAction* threePanelAction_;
    QAction* swapAction_;
    QAction* toggleExplorerAction_;
    QAction* fullWidthPreviewAction_;
    QAction* resetLayoutAction_;
    QAction* actionShowFiles_;
    QAction* actionShowContents_;
    QAction* preferencesAction_;
    QAction* aboutAction_;
    QMenu* extensionsMenu_;
    QLabel* versionLabel_;
    QToolButton* updateButton_;

    ConfirmationHandler confirmationHandler_;
    ConflictHandler conflictHandler_;
    SaveFailureHandler saveFailureHandler_;
    SaveAsHandler saveAsHandler_;
    NewFileNameHandler newFileNameHandler_;
    TrashConfirmationHandler trashConfirmationHandler_;
    TrashFunction trashFunction_;
    UrlOpener urlOpener_;

    QString rootPath_;
    PendingAction pendingAction_{PendingAction::None};
    QString pendingOpenPath_;
    bool pendingOpenSwitchRoot_{false};
    bool modalDialogActive_{false};
    bool deferredSaveFailure_{false};
    bool deferredExternalChange_{false};
    QString deferredExternalChangePath_;
    bool saveConflictNotified_{false};
    bool discardOnClose_{false};
    bool applyingColourScheme_{false};
};

} // namespace trimark::ui
