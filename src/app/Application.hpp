/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Application.hpp
 * @brief Composition root that owns the core objects and the main window.
 */
#pragma once

#include "core/DocumentManager.hpp"
#include "core/LayoutState.hpp"
#include "core/RenderScheduler.hpp"
#include "core/ThemeManager.hpp"
#include "core/extensions/ExtensionRegistry.hpp"

#include <QDateTime>
#include <QLocale>
#include <QObject>
#include <QStringList>
#include <QVersionNumber>

#include <memory>
#include <optional>

class QEvent;
class QSettings;
class QTranslator;

namespace trimark::core {
class SettingsManager;
} // namespace trimark::core

namespace trimark::ui {
class MainWindow;
} // namespace trimark::ui

namespace trimark::app {

class UpdateChecker;

/**
 * @brief Composition root of TriMark.
 *
 * Creates the core managers, registers the built-in extensions, builds the
 * render pipeline and owns the main window. It restores window geometry, the
 * layout, the theme preference and the last folder from the settings and
 * reopens that folder if it still exists. The main window is declared last, so
 * it is destroyed first and never outlives the objects it references.
 */
class Application final : public QObject {
    Q_OBJECT

public:
    /**
     * @param settings backend to use; nullptr creates the platform settings.
     *        Tests pass their own QSettings on a temporary file.
     */
    explicit Application(QSettings* settings = nullptr, QObject* parent = nullptr);
    ~Application() override;

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    [[nodiscard]] ui::MainWindow* mainWindow() const noexcept;
    /** @brief Document manager that owns the current document. */
    [[nodiscard]] core::DocumentManager& documentManager() noexcept;
    /** @brief Theme manager; the preference comes from the settings. */
    [[nodiscard]] core::ThemeManager& themeManager() noexcept;
    /** @brief Render scheduler; the debounce comes from the settings. */
    [[nodiscard]] core::RenderScheduler& renderScheduler() noexcept;
    [[nodiscard]] core::SettingsManager& settingsManager() noexcept;

    /**
     * @brief Installs the TriMark and Qt translators for @p locale.
     *
     * The source language is English, so an English or unknown locale loads no
     * TriMark translator and falls back to the source strings. The constructor
     * calls this with QLocale::system(); tests call it with a fixed locale.
     * @return true when a TriMark translation for @p locale was installed.
     */
    bool installTranslators(const QLocale& locale);

    /** @brief Shows the window, applying the restored layout to its real size. */
    void show();

    /**
     * @brief Opens a file handed over from outside and brings the window to front.
     *
     * Used for command-line paths, the single-instance channel and the
     * QFileOpenEvent of macOS (feature open-with). An empty list only brings
     * the window to front.
     */
    void openFiles(const QStringList& paths);

    /**
     * @brief Shows a known newer release and asks GitHub when a check is due (ADR 0007).
     *
     * Called once by main() after show(); tests call it with their own clock and
     * a local endpoint (updateChecker().setUrl). Nothing happens while the
     * preference is off. A stored newer version is shown at once; a request is
     * sent only when core::isUpdateCheckDue(lastUpdateCheck, @p now).
     */
    void startUpdateCheck(const QDateTime& now = QDateTime::currentDateTimeUtc());

    /** @brief The checker used by startUpdateCheck(). */
    [[nodiscard]] UpdateChecker& updateChecker() noexcept;

protected:
    /** @brief Turns a QEvent::FileOpen sent to the application into openFiles(). */
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::unique_ptr<core::SettingsManager> settingsManager_;
    core::DocumentManager documentManager_;
    core::RenderScheduler renderScheduler_;
    core::ThemeManager themeManager_;
    core::ExtensionRegistry extensionRegistry_;
    core::LayoutState startLayout_;
    bool startMaximized_{false};
    std::unique_ptr<QTranslator> appTranslator_;
    std::unique_ptr<QTranslator> qtTranslator_;
    std::unique_ptr<UpdateChecker> updateChecker_;
    /** @brief True once main() started the update checks of this session. */
    bool updateChecksStarted_{false};
    std::unique_ptr<ui::MainWindow> mainWindow_;

    void showKnownUpdate();
    void handleUpdateResult(const std::optional<QVersionNumber>& version);
};

} // namespace trimark::app
