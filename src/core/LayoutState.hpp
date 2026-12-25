/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LayoutState.hpp
 * @brief GUI-free panel layout model: mode, order and per-panel sizes.
 */
#pragma once

#include <QString>
#include <QStringList>
#include <QStringView>

#include <array>
#include <map>
#include <optional>
#include <vector>

namespace trimark::core {

/** @brief Identifier of one of the three panels. */
enum class PanelId {
    Explorer,
    Preview,
    Source,
};

/** @brief Panel layout mode. */
enum class LayoutMode {
    ExplorerOnly,
    PreviewOnly,
    SourceOnly,
    PreviewSource,
    All,
};

/**
 * @brief Data description of the panel layout (constitution, rule 5).
 *
 * The visible panels follow from @ref mode and, in the Preview and Source views,
 * from the Explorer choice of that view; they are arranged in @ref order.
 * Sizes are stored per panel, not per splitter index, so reordering keeps each
 * panel's width and a hidden panel keeps its last size.
 */
struct LayoutState {
    LayoutMode mode{LayoutMode::All};
    std::array<PanelId, 3> order{PanelId::Explorer, PanelId::Preview, PanelId::Source};
    std::map<PanelId, int> sizes{{PanelId::Explorer, 20}, {PanelId::Preview, 40}, {PanelId::Source, 40}};
    /** @brief The Explorer is shown next to the panel in @ref LayoutMode::PreviewOnly. */
    bool explorerWithPreview{false};
    /** @brief The Explorer is shown next to the panel in @ref LayoutMode::SourceOnly. */
    bool explorerWithSource{false};
};

/** @brief Panels that @p state shows, in its order. */
[[nodiscard]] std::vector<PanelId> visiblePanels(const LayoutState& state);

/**
 * @brief Swaps the positions of Preview and Source in the split modes.
 *
 * In @ref LayoutMode::PreviewSource and @ref LayoutMode::All the positions of
 * Preview and Source in @ref order are exchanged. In @ref LayoutMode::PreviewOnly
 * the result is @ref LayoutMode::SourceOnly and the other way round, without
 * changing @ref order. @ref LayoutMode::ExplorerOnly does not change.
 */
[[nodiscard]] LayoutState swapPreviewSource(LayoutState state);

/** @brief Returns @p state with @p mode set; order and sizes are kept. */
[[nodiscard]] LayoutState withMode(LayoutState state, LayoutMode mode);

/** @brief True if @p state shows @p panel. */
[[nodiscard]] bool isPanelVisible(const LayoutState& state, PanelId panel);

/**
 * @brief Shows or hides the Explorer without leaving the current view.
 *
 * Preview only and Source only each store their own choice. Preview+Source with
 * the Explorer is @ref LayoutMode::All, so the mode changes between these two.
 * @ref LayoutMode::ExplorerOnly does not change.
 */
[[nodiscard]] LayoutState withExplorer(LayoutState state, bool visible);

/** @brief Default layout: three panels, Explorer, Preview, Source, 20/40/40. */
[[nodiscard]] LayoutState defaultLayout();

/** @brief True if @p order contains each of the three panels exactly once. */
[[nodiscard]] bool isValidOrder(const std::array<PanelId, 3>& order);

/** @brief Default size (relative weight) of @p panel. */
[[nodiscard]] int defaultPanelSize(PanelId panel);

/** @brief Stable settings string of @p panel (`explorer`, `preview`, `source`). */
[[nodiscard]] QString panelIdToString(PanelId panel);

/** @brief Parses a panel name; empty optional for unknown names. */
[[nodiscard]] std::optional<PanelId> panelIdFromString(QStringView name);

/** @brief Stable settings string of @p mode. */
[[nodiscard]] QString layoutModeToString(LayoutMode mode);

/** @brief Parses a layout mode; empty optional for unknown names. */
[[nodiscard]] std::optional<LayoutMode> layoutModeFromString(QStringView name);

/** @brief Settings string list of @p order. */
[[nodiscard]] QStringList orderToStrings(const std::array<PanelId, 3>& order);

/** @brief Parses a settings string list; empty optional unless it is a permutation. */
[[nodiscard]] std::optional<std::array<PanelId, 3>> orderFromStrings(const QStringList& names);

} // namespace trimark::core
