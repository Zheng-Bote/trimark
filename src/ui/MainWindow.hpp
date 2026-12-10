/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MainWindow.hpp
 * @brief Minimal main window with explorer, source and preview panels.
 */
#pragma once

#include "core/Document.hpp"
#include "core/RenderPipeline.hpp"

#include <QMainWindow>
#include <QString>

class QSplitter;

namespace trimark::core {
class DocumentManager;
class ExtensionRegistry;
class RenderScheduler;
class ThemeManager;
} // namespace trimark::core

namespace trimark::widgets {
class ExplorerWidget;
class PreviewWidget;
class SourceEditorWidget;
} // namespace trimark::widgets

namespace trimark::ui {

/**
 * @brief Main window of the MVP: three panels side by side and Open Folder.
 *
 * The window owns the panel widgets and wires them to the core objects that
 * Application owns: selecting a file loads it, user edits schedule a render,
 * rendered results reach the preview, and theme changes switch the CSS.
 */
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::DocumentManager& documentManager,
                        core::RenderScheduler& renderScheduler,
                        core::ThemeManager& themeManager,
                        core::ExtensionRegistry& extensionRegistry,
                        QWidget* parent = nullptr);
    ~MainWindow() override;

    /** @brief Opens @p path as the explorer root without a dialog. */
    void openFolder(const QString& path);
    /** @brief Loads @p path into the source and preview panels. */
    void openFile(const QString& path);

    [[nodiscard]] widgets::ExplorerWidget* explorer() const noexcept;
    [[nodiscard]] widgets::SourceEditorWidget* sourceEditor() const noexcept;
    [[nodiscard]] widgets::PreviewWidget* previewWidget() const noexcept;
    [[nodiscard]] QString rootPath() const;

private:
    void chooseFolder();
    void createMenus();
    void handleDocumentLoaded(const core::Document& document);
    void handleRendered(const core::RenderResult& result);
    void handleTextEdited(const QString& text);

    core::DocumentManager& documentManager_;
    core::RenderScheduler& renderScheduler_;
    core::ThemeManager& themeManager_;
    core::ExtensionRegistry& extensionRegistry_;

    widgets::ExplorerWidget* explorer_;
    widgets::SourceEditorWidget* sourceEditor_;
    widgets::PreviewWidget* previewWidget_;
    QSplitter* splitter_;
    QString rootPath_;
};

} // namespace trimark::ui
