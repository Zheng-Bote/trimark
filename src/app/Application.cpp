/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Application.cpp
 * @brief Implementation of the composition root.
 */
#include "app/Application.hpp"

#include "extensions/GithubThemeAssets.hpp"
#include "ui/MainWindow.hpp"

#include <memory>

namespace trimark::app {

Application::Application(QObject* parent)
    : QObject(parent)
{
    extensionRegistry_.registerAssetProvider(
        std::make_shared<extensions::GithubThemeAssets>());
    renderScheduler_.setPipeline(extensionRegistry_.createPipeline());

    mainWindow_ = std::make_unique<ui::MainWindow>(documentManager_, renderScheduler_,
                                                   themeManager_, extensionRegistry_);
}

Application::~Application() = default;

ui::MainWindow* Application::mainWindow() const noexcept
{
    return mainWindow_.get();
}

core::DocumentManager& Application::documentManager() noexcept
{
    return documentManager_;
}

void Application::show()
{
    if (mainWindow_) {
        mainWindow_->show();
    }
}

} // namespace trimark::app
