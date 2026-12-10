/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SidePanelWidget.hpp
 * @brief Explorer panel with the "Files" and "Contents" tabs.
 */
#pragma once

#include "core/SettingsManager.hpp"

#include <QWidget>

class QTabWidget;

namespace trimark::widgets {

class ExplorerWidget;
class OutlineWidget;

/**
 * @brief The Explorer panel as one layout panel with two tabs.
 *
 * The file tree keeps its widget and behaviour; the contents tab shows the
 * document outline. The panel replaces the plain explorer in the layout, so
 * layout modes, order and sizes are unchanged.
 */
class SidePanelWidget final : public QWidget {
    Q_OBJECT

public:
    explicit SidePanelWidget(ExplorerWidget* explorer, QWidget* parent = nullptr);
    ~SidePanelWidget() override;

    /** @brief Selects @p tab without emitting currentTabChanged if unchanged. */
    void setCurrentTab(core::SidePanelTab tab);
    [[nodiscard]] core::SidePanelTab currentTab() const;

    [[nodiscard]] ExplorerWidget* explorer() const noexcept;
    [[nodiscard]] OutlineWidget* outlineWidget() const noexcept;
    [[nodiscard]] QTabWidget* tabWidget() const noexcept;

Q_SIGNALS:
    /** @brief The user or setCurrentTab() selected another tab. */
    void currentTabChanged(trimark::core::SidePanelTab tab);

private:
    QTabWidget* tabs_;
    ExplorerWidget* explorer_;
    OutlineWidget* outline_;
};

} // namespace trimark::widgets
