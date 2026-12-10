/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SettingsManager.hpp
 * @brief Typed, validated access to the persisted application settings.
 */
#pragma once

#include "core/LayoutState.hpp"
#include "core/Theme.hpp"

#include <QByteArray>
#include <QString>

#include <memory>

class QSettings;

namespace trimark::core {

/**
 * @brief The only class that reads and writes QSettings.
 *
 * Every read is validated: an unknown enum string, an order that is not a
 * permutation or a value outside its range falls back to the documented
 * default. The manager is injected, never global; its constructor takes the
 * QSettings to use, so tests pass their own instance on a temporary file.
 */
class SettingsManager {
public:
    /** @brief Uses the platform settings of the current application. */
    SettingsManager();
    /** @brief Uses @p settings; the caller keeps ownership and lifetime. */
    explicit SettingsManager(QSettings& settings);
    ~SettingsManager();

    SettingsManager(const SettingsManager&) = delete;
    SettingsManager& operator=(const SettingsManager&) = delete;

    [[nodiscard]] QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray& geometry);
    [[nodiscard]] bool windowMaximized() const;
    void setWindowMaximized(bool maximized);

    [[nodiscard]] LayoutState layout() const;
    void setLayout(const LayoutState& state);

    /** @brief Last opened folder; empty if unset. */
    [[nodiscard]] QString lastFolder() const;
    void setLastFolder(const QString& path);

    [[nodiscard]] ThemePreference themePreference() const;
    void setThemePreference(ThemePreference preference);

    /** @brief Auto-save delay in milliseconds, 500 to 60000, default 2000. */
    [[nodiscard]] int autoSaveDelayMs() const;
    void setAutoSaveDelayMs(int milliseconds);

    /** @brief Preview debounce in milliseconds, 300 to 500, default 300. */
    [[nodiscard]] int previewDebounceMs() const;
    void setPreviewDebounceMs(int milliseconds);

    /** @brief Flushes pending writes to the backend. */
    void sync();

    static constexpr int kAutoSaveDelayMin = 500;
    static constexpr int kAutoSaveDelayMax = 60000;
    static constexpr int kAutoSaveDelayDefault = 2000;
    static constexpr int kPreviewDebounceMin = 300;
    static constexpr int kPreviewDebounceMax = 500;
    static constexpr int kPreviewDebounceDefault = 300;

private:
    [[nodiscard]] QSettings& settings() const noexcept;
    /** @brief Writes `settings/version` when the file does not carry one yet. */
    void ensureSettingsVersion();

    std::unique_ptr<QSettings> owned_;
    QSettings* settings_;
};

} // namespace trimark::core
