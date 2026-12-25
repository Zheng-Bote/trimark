/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LayoutState.cpp
 * @brief Pure layout functions and the settings string mapping.
 */
#include "core/LayoutState.hpp"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

namespace trimark::core {

namespace {

constexpr std::array<PanelId, 3> kDefaultOrder{PanelId::Explorer, PanelId::Preview,
                                               PanelId::Source};

/** @brief Position of @p panel; only called for a validated permutation. */
[[nodiscard]] std::size_t indexOf(const std::array<PanelId, 3>& order, PanelId panel)
{
    const auto found = std::find(order.begin(), order.end(), panel);
    return static_cast<std::size_t>(std::distance(order.begin(), found));
}

} // namespace

int defaultPanelSize(PanelId panel)
{
    switch (panel) {
    case PanelId::Explorer:
        return 20;
    case PanelId::Preview:
        return 40;
    case PanelId::Source:
        return 40;
    }
    return 0;
}

bool isValidOrder(const std::array<PanelId, 3>& order)
{
    // Three panels drawn from a three-value enum are a permutation exactly when
    // no value repeats.
    return order[0] != order[1] && order[0] != order[2] && order[1] != order[2];
}

std::vector<PanelId> visiblePanels(const LayoutState& state)
{
    std::array<bool, 3> visible{false, false, false};
    switch (state.mode) {
    case LayoutMode::ExplorerOnly:
        visible[static_cast<std::size_t>(PanelId::Explorer)] = true;
        break;
    case LayoutMode::PreviewOnly:
        visible[static_cast<std::size_t>(PanelId::Preview)] = true;
        visible[static_cast<std::size_t>(PanelId::Explorer)] = state.explorerWithPreview;
        break;
    case LayoutMode::SourceOnly:
        visible[static_cast<std::size_t>(PanelId::Source)] = true;
        visible[static_cast<std::size_t>(PanelId::Explorer)] = state.explorerWithSource;
        break;
    case LayoutMode::PreviewSource:
        visible[static_cast<std::size_t>(PanelId::Preview)] = true;
        visible[static_cast<std::size_t>(PanelId::Source)] = true;
        break;
    case LayoutMode::All:
        visible = {true, true, true};
        break;
    }

    std::vector<PanelId> result;
    result.reserve(3);
    for (const PanelId panel : isValidOrder(state.order) ? state.order : kDefaultOrder) {
        if (visible[static_cast<std::size_t>(panel)]) {
            result.push_back(panel);
        }
    }
    return result;
}

LayoutState swapPreviewSource(LayoutState state)
{
    if (!isValidOrder(state.order)) {
        state.order = kDefaultOrder;
    }

    // Only the modes that show both panels exchange their positions; a single
    // panel and Explorer-only switch nothing but the mode.
    if (state.mode == LayoutMode::ExplorerOnly) {
        return state;
    }
    if (state.mode == LayoutMode::PreviewOnly) {
        state.mode = LayoutMode::SourceOnly;
        return state;
    }
    if (state.mode == LayoutMode::SourceOnly) {
        state.mode = LayoutMode::PreviewOnly;
        return state;
    }

    const std::size_t preview = indexOf(state.order, PanelId::Preview);
    const std::size_t source = indexOf(state.order, PanelId::Source);
    std::swap(state.order[preview], state.order[source]);
    return state;
}

LayoutState withMode(LayoutState state, LayoutMode mode)
{
    state.mode = mode;
    return state;
}

bool isPanelVisible(const LayoutState& state, PanelId panel)
{
    const std::vector<PanelId> visible = visiblePanels(state);
    return std::find(visible.begin(), visible.end(), panel) != visible.end();
}

LayoutState withExplorer(LayoutState state, bool visible)
{
    switch (state.mode) {
    case LayoutMode::ExplorerOnly:
        break;
    case LayoutMode::PreviewOnly:
        state.explorerWithPreview = visible;
        break;
    case LayoutMode::SourceOnly:
        state.explorerWithSource = visible;
        break;
    case LayoutMode::PreviewSource:
    case LayoutMode::All:
        state.mode = visible ? LayoutMode::All : LayoutMode::PreviewSource;
        break;
    }
    return state;
}

LayoutState defaultLayout()
{
    return LayoutState{};
}

QString panelIdToString(PanelId panel)
{
    switch (panel) {
    case PanelId::Explorer:
        return QStringLiteral("explorer");
    case PanelId::Preview:
        return QStringLiteral("preview");
    case PanelId::Source:
        return QStringLiteral("source");
    }
    return {};
}

std::optional<PanelId> panelIdFromString(QStringView name)
{
    if (name == QStringLiteral("explorer")) {
        return PanelId::Explorer;
    }
    if (name == QStringLiteral("preview")) {
        return PanelId::Preview;
    }
    if (name == QStringLiteral("source")) {
        return PanelId::Source;
    }
    return std::nullopt;
}

QString layoutModeToString(LayoutMode mode)
{
    switch (mode) {
    case LayoutMode::ExplorerOnly:
        return QStringLiteral("explorer");
    case LayoutMode::PreviewOnly:
        return QStringLiteral("preview");
    case LayoutMode::SourceOnly:
        return QStringLiteral("source");
    case LayoutMode::PreviewSource:
        return QStringLiteral("preview-source");
    case LayoutMode::All:
        return QStringLiteral("all");
    }
    return {};
}

std::optional<LayoutMode> layoutModeFromString(QStringView name)
{
    if (name == QStringLiteral("explorer")) {
        return LayoutMode::ExplorerOnly;
    }
    if (name == QStringLiteral("preview")) {
        return LayoutMode::PreviewOnly;
    }
    if (name == QStringLiteral("source")) {
        return LayoutMode::SourceOnly;
    }
    if (name == QStringLiteral("preview-source")) {
        return LayoutMode::PreviewSource;
    }
    if (name == QStringLiteral("all")) {
        return LayoutMode::All;
    }
    return std::nullopt;
}

QStringList orderToStrings(const std::array<PanelId, 3>& order)
{
    QStringList names;
    names.reserve(3);
    for (const PanelId panel : order) {
        names.append(panelIdToString(panel));
    }
    return names;
}

std::optional<std::array<PanelId, 3>> orderFromStrings(const QStringList& names)
{
    if (names.size() != 3) {
        return std::nullopt;
    }

    std::array<PanelId, 3> order{};
    for (std::size_t i = 0; i < order.size(); ++i) {
        const std::optional<PanelId> panel = panelIdFromString(names.at(static_cast<int>(i)));
        if (!panel.has_value()) {
            return std::nullopt;
        }
        order[i] = *panel;
    }

    if (!isValidOrder(order)) {
        return std::nullopt;
    }
    return order;
}

} // namespace trimark::core
