/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Application.cpp
 * @brief Implementation of the composition root.
 */
#include "app/Application.hpp"

#include "core/PathGuard.hpp"
#include "core/SettingsManager.hpp"
#include "extensions/GithubThemeAssets.hpp"
#include "ui/MainWindow.hpp"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

#include <memory>

namespace trimark::app {

Application::Application(QSettings* settings, QObject* parent)
    : QObject(parent)
    , settingsManager_(settings != nullptr
                           ? std::make_unique<core::SettingsManager>(*settings)
                           : std::make_unique<core::SettingsManager>())
{
    extensionRegistry_.registerAssetProvider(
        std::make_shared<extensions::GithubThemeAssets>());
    renderScheduler_.setPipeline(extensionRegistry_.createPipeline());

    renderScheduler_.setDebounceInterval(settingsManager_->previewDebounceMs());
    themeManager_.setPreference(settingsManager_->themePreference());

    mainWindow_ = std::make_unique<ui::MainWindow>(documentManager_, renderScheduler_,
                                                   themeManager_, extensionRegistry_,
                                                   *settingsManager_);

    startLayout_ = settingsManager_->layout();
    startMaximized_ = settingsManager_->windowMaximized();
    const QByteArray geometry = settingsManager_->windowGeometry();
    if (!geometry.isEmpty()) {
        mainWindow_->restoreGeometry(geometry);
    }

    // Only reopen a folder that is safe to touch: rejected lexically (UNC,
    // device or drive-relative paths) means no file-system access at all, and
    // a folder that vanished since the last run is silently skipped.
    const QString lastFolder = settingsManager_->lastFolder();
    if (!lastFolder.isEmpty() && QDir::isAbsolutePath(lastFolder)
        && !core::PathGuard::isLexicallyRejected(lastFolder) && QFileInfo(lastFolder).isDir()) {
        mainWindow_->openFolder(lastFolder);
    }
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

core::ThemeManager& Application::themeManager() noexcept
{
    return themeManager_;
}

core::RenderScheduler& Application::renderScheduler() noexcept
{
    return renderScheduler_;
}

core::SettingsManager& Application::settingsManager() noexcept
{
    return *settingsManager_;
}

void Application::show()
{
    if (!mainWindow_) {
        return;
    }
    if (startMaximized_) {
        mainWindow_->showMaximized();
    } else {
        mainWindow_->show();
    }
    // Apply the restored layout once the splitter has its real size, so the
    // per-panel sizes keep their proportions.
    mainWindow_->applyLayout(startLayout_);
}

} // namespace trimark::app
