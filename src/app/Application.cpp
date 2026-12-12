/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Application.cpp
 * @brief Implementation of the composition root.
 */
#include "app/Application.hpp"

#include "app/UpdateChecker.hpp"
#include "core/BuildInfo.hpp"
#include "core/UpdateInfo.hpp"

#include "core/PathGuard.hpp"
#include "core/SettingsManager.hpp"
#include "extensions/FrontmatterExtension.hpp"
#include "extensions/GithubThemeAssets.hpp"
#include "ui/IconProvider.hpp"
#include "ui/MainWindow.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFileOpenEvent>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QSettings>
#include <QTranslator>
#include <QUrl>

#include <memory>

namespace trimark::app {

Application::Application(QSettings* settings, QObject* parent)
    : QObject(parent)
    , settingsManager_(settings != nullptr
                           ? std::make_unique<core::SettingsManager>(*settings)
                           : std::make_unique<core::SettingsManager>())
{
    installTranslators(QLocale::system());

    extensionRegistry_.registerAssetProvider(
        std::make_shared<extensions::GithubThemeAssets>());
    // Front matter never reaches cmark-gfm, and the escaped block is put in
    // front of the rendered body afterwards.
    extensionRegistry_.registerPreprocessor(extensions::FrontmatterExtension::preprocessor());
    extensionRegistry_.registerPostprocessor(extensions::FrontmatterExtension::postprocessor());
    renderScheduler_.setPipeline(extensionRegistry_.createPipeline());

    renderScheduler_.setDebounceInterval(settingsManager_->previewDebounceMs());
    themeManager_.setPreference(settingsManager_->themePreference());

    // The application icon (feature app-icon) comes from the committed PNG
    // sizes; it is set before the main window exists so every window inherits it.
    QApplication::setWindowIcon(ui::IconProvider::applicationIcon());

    mainWindow_ = std::make_unique<ui::MainWindow>(documentManager_, renderScheduler_,
                                                   themeManager_, extensionRegistry_,
                                                   *settingsManager_);

    // Feature update-check (ADR 0007): the checker exists from the start, but
    // only main() starts it, so no test reaches the network by accident.
    updateChecker_ = std::make_unique<UpdateChecker>(
        QUrl(QString::fromLatin1(core::kLatestReleaseApiUrl)));
    connect(updateChecker_.get(), &UpdateChecker::finished, this,
            [this](const std::optional<QVersionNumber>& version) { handleUpdateResult(version); });
    connect(mainWindow_.get(), &ui::MainWindow::checkForUpdatesChanged, this, [this](bool enabled) {
        settingsManager_->setCheckForUpdates(enabled);
        if (!enabled) {
            mainWindow_->setAvailableUpdate(QString());
        } else if (updateChecksStarted_) {
            startUpdateCheck();
        } else {
            showKnownUpdate();
        }
    });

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

    // macOS delivers "Open with" and documents dropped on the Dock icon as
    // QFileOpenEvent to the application, at launch and while running.
    if (QCoreApplication::instance() != nullptr) {
        QCoreApplication::instance()->installEventFilter(this);
    }
}

Application::~Application()
{
    if (QCoreApplication::instance() != nullptr) {
        QCoreApplication::instance()->removeEventFilter(this);
    }
}

bool Application::installTranslators(const QLocale& locale)
{
    if (appTranslator_) {
        QCoreApplication::removeTranslator(appTranslator_.get());
        appTranslator_.reset();
    }
    if (qtTranslator_) {
        QCoreApplication::removeTranslator(qtTranslator_.get());
        qtTranslator_.reset();
    }

    // The source language is English, so only a non-English locale loads a
    // TriMark translator; everything else keeps the English source strings.
    const QStringList uiLanguages = locale.uiLanguages();
    for (const QString& language : uiLanguages) {
        const QString code = language.left(2).toLower();
        if (code.isEmpty() || code == QStringLiteral("en")) {
            break;
        }
        auto translator = std::make_unique<QTranslator>();
        if (translator->load(QStringLiteral(":/i18n/trimark_") + code + QStringLiteral(".qm"))) {
            QCoreApplication::installTranslator(translator.get());
            appTranslator_ = std::move(translator);
            break;
        }
    }

    // Qt's own strings (standard dialogs, QFileDialog), from the Qt installation.
    auto qtTranslator = std::make_unique<QTranslator>();
    if (qtTranslator->load(locale, QStringLiteral("qtbase"), QStringLiteral("_"),
                           QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(qtTranslator.get());
        qtTranslator_ = std::move(qtTranslator);
    }

    return appTranslator_ != nullptr;
}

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

void Application::startUpdateCheck(const QDateTime& now)
{
    updateChecksStarted_ = true;
    if (!mainWindow_ || !settingsManager_->checkForUpdates()) {
        return;
    }
    showKnownUpdate();
    if (updateChecker_->isRunning()
        || !core::isUpdateCheckDue(settingsManager_->lastUpdateCheck(), now)) {
        return;
    }
    // The attempt counts even when it fails, so an offline machine asks once a day.
    settingsManager_->setLastUpdateCheck(now);
    updateChecker_->start();
}

UpdateChecker& Application::updateChecker() noexcept
{
    return *updateChecker_;
}

void Application::showKnownUpdate()
{
    const QVersionNumber known = settingsManager_->latestKnownVersion();
    const QVersionNumber running =
        core::parseReleaseVersion(core::applicationVersion()).value_or(QVersionNumber());
    // A development build without an x.y.z version never claims an update.
    const bool newer = !running.isNull() && core::isNewerVersion(known, running);
    mainWindow_->setAvailableUpdate(newer ? known.toString() : QString());
}

void Application::handleUpdateResult(const std::optional<QVersionNumber>& version)
{
    if (!version.has_value() || !mainWindow_) {
        return; // AC-5: a failed check changes nothing visible
    }
    settingsManager_->setLatestKnownVersion(*version);
    if (settingsManager_->checkForUpdates()) {
        showKnownUpdate();
    }
}

void Application::openFiles(const QStringList& paths)
{
    if (!mainWindow_) {
        return;
    }
    mainWindow_->openExternalFiles(paths);
    mainWindow_->bringToFront();
}

bool Application::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == QCoreApplication::instance() && event->type() == QEvent::FileOpen) {
        const auto* openEvent = static_cast<QFileOpenEvent*>(event);
        openFiles({openEvent->file()});
        return true;
    }
    return QObject::eventFilter(watched, event);
}

} // namespace trimark::app
