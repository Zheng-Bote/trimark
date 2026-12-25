/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SettingsManager.hpp
 * @brief Typed, validated access to the persisted application settings.
 */
#pragma once

#include "core/ColourScheme.hpp"
#include "core/LayoutState.hpp"
#include "core/Theme.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QVersionNumber>

#include <memory>

class QSettings;

namespace trimark::core {

/** @brief How the preview shows a document's YAML front matter. */
enum class FrontmatterDisplay {
    Collapsed, ///< A collapsed "Front matter" block the user can expand.
    Hidden,    ///< No front matter in the preview.
};

/** @brief The tab selected in the Explorer panel. */
enum class SidePanelTab {
    Files,    ///< The file tree of the opened folder.
    Contents, ///< The headings of the open document.
};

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

    /** @brief Preview base font size in pixels, 12 to 24, default 15. */
    [[nodiscard]] int previewFontSize() const;
    void setPreviewFontSize(int pixels);

    /** @brief Source editor font size in points, 8 to 32; 0 means the platform default. */
    [[nodiscard]] int editorFontSize() const;
    void setEditorFontSize(int points);

    /** @brief Front matter display in the preview, default collapsed. */
    [[nodiscard]] FrontmatterDisplay frontmatterDisplay() const;
    void setFrontmatterDisplay(FrontmatterDisplay display);

    /** @brief True if the preview text uses the full panel width, default false. */
    [[nodiscard]] bool previewFullWidth() const;
    void setPreviewFullWidth(bool enabled);

    /** @brief Tab of the Explorer panel, default and fallback Files. */
    [[nodiscard]] SidePanelTab sidePanelTab() const;
    void setSidePanelTab(SidePanelTab tab);

    /**
     * @brief The stored custom colours of @p target.
     *
     * An unset colour stays unset; a stored value that is not a valid opaque
     * `#RRGGBB` is ignored and counts as unset.
     */
    [[nodiscard]] CustomColours customColours(ColourTarget target) const;
    void setCustomColours(ColourTarget target, const CustomColours& colours);

    /** @brief Whether TriMark checks for a newer release at start, default true (ADR 0007). */
    [[nodiscard]] bool checkForUpdates() const;
    void setCheckForUpdates(bool enabled);

    /** @brief Time of the last update check attempt; invalid if unset or unreadable. */
    [[nodiscard]] QDateTime lastUpdateCheck() const;
    void setLastUpdateCheck(const QDateTime& time);

    /** @brief Newest release version seen; null if unset or not `x.y.z`. */
    [[nodiscard]] QVersionNumber latestKnownVersion() const;
    void setLatestKnownVersion(const QVersionNumber& version);

    /** @brief Flushes pending writes to the backend. */
    void sync();

    static constexpr int kAutoSaveDelayMin = 500;
    static constexpr int kAutoSaveDelayMax = 60000;
    static constexpr int kAutoSaveDelayDefault = 2000;
    static constexpr int kPreviewDebounceMin = 300;
    static constexpr int kPreviewDebounceMax = 500;
    static constexpr int kPreviewDebounceDefault = 300;
    static constexpr int kPreviewFontSizeMin = 12;
    static constexpr int kPreviewFontSizeMax = 24;
    static constexpr int kPreviewFontSizeDefault = 15;
    static constexpr int kEditorFontSizeMin = 8;
    static constexpr int kEditorFontSizeMax = 32;
    /** @brief Returned by editorFontSize() when no explicit size is stored. */
    static constexpr int kEditorFontSizeDefault = 0;

private:
    [[nodiscard]] QSettings& settings() const noexcept;
    /** @brief Writes `settings/version` when the file does not carry one yet. */
    void ensureSettingsVersion();

    std::unique_ptr<QSettings> owned_;
    QSettings* settings_;
};

} // namespace trimark::core

Q_DECLARE_METATYPE(trimark::core::FrontmatterDisplay)
Q_DECLARE_METATYPE(trimark::core::SidePanelTab)
