/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreferencesDialog.hpp
 * @brief Editor for panel order, theme, auto-save delay and preview debounce.
 */
#pragma once

#include "core/LayoutState.hpp"
#include "core/SettingsManager.hpp"
#include "core/Theme.hpp"

#include <QDialog>
#include <QStringList>

#include <array>

class QComboBox;
class QSpinBox;

namespace trimark::ui {

/**
 * @brief Preferences dialog; every change is applied immediately.
 *
 * The dialog owns no settings: it reports each edit through a signal and
 * MainWindow applies and persists it. Panel order is edited with three combo
 * boxes that only allow permutations; picking a panel that is already used
 * swaps the two positions. The "Preview" group holds the base font size and
 * the front matter display.
 */
class PreferencesDialog final : public QDialog {
    Q_OBJECT

public:
    PreferencesDialog(core::LayoutState layout, core::ThemePreference theme,
                      int autoSaveDelayMs, int previewDebounceMs, int previewFontSize,
                      core::FrontmatterDisplay frontmatterDisplay, QWidget* parent = nullptr);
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

Q_SIGNALS:
    /** @brief Panel names in their new order (`explorer`, `preview`, `source`). */
    void panelOrderChanged(const QStringList& order);
    void themePreferenceChanged(trimark::core::ThemePreference preference);
    void autoSaveDelayChanged(int milliseconds);
    void previewDebounceChanged(int milliseconds);
    void previewFontSizeChanged(int pixels);
    void frontmatterDisplayChanged(trimark::core::FrontmatterDisplay display);

private:
    void createUi(core::ThemePreference theme);
    void handleOrderChanged(int comboIndex);
    void writeOrderToCombos(const std::array<core::PanelId, 3>& order);
    void notifyOrderChanged();

    std::array<QComboBox*, 3> orderCombos_{};
    std::array<QString, 3> orderNames_{};
    QComboBox* themeCombo_{};
    QSpinBox* autoSaveSpin_{};
    QSpinBox* debounceSpin_{};
    QSpinBox* fontSizeSpin_{};
    QComboBox* frontmatterCombo_{};
    bool updating_{false};
};

} // namespace trimark::ui
