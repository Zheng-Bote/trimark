/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MainWindow.hpp
 * @brief Main window: panels, layout, menus, toolbar and close handling.
 */
#pragma once

#include "core/Document.hpp"
#include "core/LayoutState.hpp"
#include "core/RenderPipeline.hpp"

#include <QMainWindow>
#include <QString>

#include <functional>

class QAction;
class QActionGroup;
class QCloseEvent;
class QMenu;
class QSplitter;

namespace trimark::core {
class DocumentManager;
class ExtensionRegistry;
class RenderScheduler;
class SettingsManager;
class ThemeManager;
} // namespace trimark::core

namespace trimark::widgets {
class ExplorerWidget;
class PreviewWidget;
class SourceEditorWidget;
} // namespace trimark::widgets

namespace trimark::ui {

class LayoutManager;
class PreferencesDialog;

/**
 * @brief Main window of the MVP: three panels, layout, menus and settings.
 *
 * The window owns the panel widgets, the layout manager that arranges them and
 * the settings manager that persists window state and preferences. Selecting a
 * file loads it, user edits schedule a render, rendered results reach the
 * preview, and a theme change switches the CSS. Reload, Exit and closing the
 * window confirm before discarding unsaved edits.
 */
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    /**
     * @brief Decides whether unsaved edits may be discarded.
     *
     * Replaces the modal message box in tests; with no handler set the window
     * asks through a QMessageBox whose default button is Cancel.
     */
    using ConfirmationHandler =
        std::function<bool(const QString& question, const QString& confirmLabel)>;

    MainWindow(core::DocumentManager& documentManager, core::RenderScheduler& renderScheduler,
               core::ThemeManager& themeManager, core::ExtensionRegistry& extensionRegistry,
               core::SettingsManager& settingsManager, QWidget* parent = nullptr);
    ~MainWindow() override;

    /** @brief Opens @p path as the explorer root without a dialog. */
    void openFolder(const QString& path);
    /** @brief Loads @p path into the source and preview panels. */
    void openFile(const QString& path);

    /** @brief Applies @p state to the splitter, updates the actions and stores it. */
    void applyLayout(const core::LayoutState& state);
    /** @brief Current layout with the splitter sizes read back. */
    [[nodiscard]] core::LayoutState layoutState() const;
    [[nodiscard]] QSplitter* splitter() const noexcept;
    [[nodiscard]] LayoutManager* layoutManager() const noexcept;

    void setLayoutMode(core::LayoutMode mode);
    void swapPanels();
    void resetLayout();

    void setConfirmationHandler(ConfirmationHandler handler);

    /** @brief Builds a preferences dialog connected to this window. */
    [[nodiscard]] PreferencesDialog* createPreferencesDialog();
    void showPreferences();

    [[nodiscard]] widgets::ExplorerWidget* explorer() const noexcept;
    [[nodiscard]] widgets::SourceEditorWidget* sourceEditor() const noexcept;
    [[nodiscard]] widgets::PreviewWidget* previewWidget() const noexcept;
    [[nodiscard]] QMenu* extensionsMenu() const noexcept;
    [[nodiscard]] QString rootPath() const;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void chooseFolder();
    void createPanels();
    void createActions();
    void createMenus();
    void createToolBar();
    void createExtensionMenu();
    void updateLayoutActions();
    [[nodiscard]] QAction* actionForMode(core::LayoutMode mode) const;
    void reloadCurrentDocument();
    [[nodiscard]] bool confirmDiscardIfDirty(const QString& question,
                                             const QString& confirmLabel);
    void persistSession();
    void handleDocumentLoaded(const core::Document& document);
    void handleRendered(const core::RenderResult& result);
    void handleTextEdited(const QString& text);
    void updateDocumentActions();

    core::DocumentManager& documentManager_;
    core::RenderScheduler& renderScheduler_;
    core::ThemeManager& themeManager_;
    core::ExtensionRegistry& extensionRegistry_;
    core::SettingsManager& settingsManager_;

    widgets::ExplorerWidget* explorer_;
    widgets::SourceEditorWidget* sourceEditor_;
    widgets::PreviewWidget* previewWidget_;
    QSplitter* splitter_;
    LayoutManager* layoutManager_;

    QActionGroup* layoutActionGroup_;
    QAction* openFolderAction_;
    QAction* reloadAction_;
    QAction* exitAction_;
    QAction* explorerOnlyAction_;
    QAction* previewOnlyAction_;
    QAction* sourceOnlyAction_;
    QAction* twoPanelAction_;
    QAction* threePanelAction_;
    QAction* swapAction_;
    QAction* resetLayoutAction_;
    QAction* preferencesAction_;
    QAction* aboutAction_;
    QMenu* extensionsMenu_;

    ConfirmationHandler confirmationHandler_;
    QString rootPath_;
};

} // namespace trimark::ui
