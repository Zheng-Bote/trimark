/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreferencesDialog.hpp
 * @brief Editor for panel order, theme, auto-save delay, preview and colours.
 */
#pragma once

#include "core/ColourScheme.hpp"
#include "core/LayoutState.hpp"
#include "core/SettingsManager.hpp"
#include "core/Theme.hpp"

#include <QColor>
#include <QDialog>
#include <QStringList>

#include <array>
#include <cstddef>
#include <optional>

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QVBoxLayout;

namespace trimark::ui {

/**
 * @brief Preferences dialog; every change is applied immediately.
 *
 * The dialog owns no settings: it reports each edit through a signal and
 * MainWindow applies and persists it. Panel order is edited with three combo
 * boxes that only allow permutations; picking a panel that is already used
 * swaps the two positions. The "Preview" group holds the base font size and
 * the front matter display; the "Source editor" group holds its font size. The
 * "Colours" group holds one background and text picker plus a reset button per
 * panel, and shows a contrast hint when the effective pair is hard to read.
 */
class PreferencesDialog final : public QDialog {
    Q_OBJECT

public:
    PreferencesDialog(core::LayoutState layout, core::ThemePreference theme,
                      int autoSaveDelayMs, int previewDebounceMs, int previewFontSize,
                      core::FrontmatterDisplay frontmatterDisplay, int editorFontSize,
                      QWidget* parent = nullptr);
    ~PreferencesDialog() override;

    /** @brief Current panel order, always a permutation. */
    [[nodiscard]] std::array<core::PanelId, 3> panelOrder() const;
    void setPanelOrder(const std::array<core::PanelId, 3>& order);

    [[nodiscard]] core::ThemePreference themePreference() const;
    void setThemePreference(core::ThemePreference preference);

    [[nodiscard]] int autoSaveDelayMs() const;
    void setAutoSaveDelayMs(int milliseconds);

    [[nodiscard]] int previewDebounceMs() const;
    void setPreviewDebounceMs(int milliseconds);

    [[nodiscard]] int previewFontSize() const;
    void setPreviewFontSize(int pixels);

    [[nodiscard]] core::FrontmatterDisplay frontmatterDisplay() const;
    void setFrontmatterDisplay(core::FrontmatterDisplay display);

    [[nodiscard]] int editorFontSize() const;
    void setEditorFontSize(int points);

    /** @brief "Check for updates at start" (feature update-check); set without reporting it. */
    [[nodiscard]] bool checkForUpdates() const;
    void setCheckForUpdates(bool enabled);

    /** @brief Shows a stored choice without reporting it. */
    void setCustomColours(core::ColourTarget target, const core::CustomColours& colours);
    [[nodiscard]] core::CustomColours customColours(core::ColourTarget target) const;

    /**
     * @brief The default pair of @p target, used for missing colours and the hint.
     *
     * The preview passes the GitHub theme colours, the editor the palette it
     * inherits.
     */
    void setDefaultColours(core::ColourTarget target, const QColor& background,
                           const QColor& text);

Q_SIGNALS:
    /** @brief Panel names in their new order (`explorer`, `preview`, `source`). */
    void panelOrderChanged(const QStringList& order);
    void themePreferenceChanged(trimark::core::ThemePreference preference);
    void autoSaveDelayChanged(int milliseconds);
    void previewDebounceChanged(int milliseconds);
    void previewFontSizeChanged(int pixels);
    void frontmatterDisplayChanged(trimark::core::FrontmatterDisplay display);
    void editorFontSizeChanged(int points);
    void checkForUpdatesChanged(bool enabled);
    /** @brief A picker or reset changed the custom colours of @p target. */
    void customColoursChanged(trimark::core::ColourTarget target,
                              trimark::core::CustomColours colours);

private:
    /** @brief The widgets and state of one panel's colour group. */
    struct ColourGroup {
        QPushButton* backgroundButton{nullptr};
        QPushButton* textButton{nullptr};
        QPushButton* resetButton{nullptr};
        QLabel* hint{nullptr};
        QColor defaultBackground;
        QColor defaultText;
        core::CustomColours colours;
    };

    void createUi(core::ThemePreference theme);
    void handleOrderChanged(int comboIndex);
    void writeOrderToCombos(const std::array<core::PanelId, 3>& order);
    void notifyOrderChanged();

    void createColourGroup(core::ColourTarget target, QGroupBox* parent,
                           QVBoxLayout* layout);
    void chooseColour(core::ColourTarget target, bool background);
    void updateColourGroup(core::ColourTarget target);
    void updateColourButton(QPushButton* button, const std::optional<QColor>& colour);
    [[nodiscard]] static std::size_t groupIndex(core::ColourTarget target);
    [[nodiscard]] static QString groupTitle(core::ColourTarget target);

    std::array<QComboBox*, 3> orderCombos_{};
    std::array<QString, 3> orderNames_{};
    QComboBox* themeCombo_{};
    QSpinBox* autoSaveSpin_{};
    QSpinBox* debounceSpin_{};
    QSpinBox* fontSizeSpin_{};
    QSpinBox* editorFontSizeSpin_{};
    QCheckBox* checkForUpdatesCheck_{};
    QComboBox* frontmatterCombo_{};
    std::array<ColourGroup, 2> colourGroups_{};
    bool updating_{false};
};

} // namespace trimark::ui
