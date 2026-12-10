/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Application.hpp
 * @brief Composition root that owns the core objects and the main window.
 */
#pragma once

#include "core/DocumentManager.hpp"
#include "core/RenderScheduler.hpp"
#include "core/ThemeManager.hpp"
#include "core/extensions/ExtensionRegistry.hpp"

#include <QObject>

#include <memory>

namespace trimark::ui {
class MainWindow;
} // namespace trimark::ui

namespace trimark::app {

/**
 * @brief Composition root of TriMark.
 *
 * Creates the core managers, registers the built-in extensions, builds the
 * render pipeline and owns the main window. The main window is declared last,
 * so it is destroyed first and never outlives the objects it references.
 */
class Application final : public QObject {
    Q_OBJECT

public:
    explicit Application(QObject* parent = nullptr);
    ~Application() override;

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    [[nodiscard]] ui::MainWindow* mainWindow() const noexcept;
    /** @brief Document manager that owns the current document. */
    [[nodiscard]] core::DocumentManager& documentManager() noexcept;
    void show();

private:
    core::DocumentManager documentManager_;
    core::RenderScheduler renderScheduler_;
    core::ThemeManager themeManager_;
    core::ExtensionRegistry extensionRegistry_;
    std::unique_ptr<ui::MainWindow> mainWindow_;
};

} // namespace trimark::app
