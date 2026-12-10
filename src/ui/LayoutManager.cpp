/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LayoutManager.cpp
 * @brief Implementation of the splitter layout application.
 */
#include "ui/LayoutManager.hpp"

#include <QList>
#include <QSplitter>
#include <QWidget>

#include <algorithm>

namespace trimark::ui {

LayoutManager::LayoutManager(QSplitter* splitter, std::array<QWidget*, 3> panels,
                             QObject* parent)
    : QObject(parent)
    , splitter_(splitter)
    , panels_(panels)
{
}

LayoutManager::~LayoutManager() = default;

QWidget* LayoutManager::panel(core::PanelId id) const
{
    return panels_.at(static_cast<std::size_t>(id));
}

core::LayoutState LayoutManager::state() const
{
    core::LayoutState current = state_;
    captureSizes(current);
    return current;
}

void LayoutManager::captureSizes(core::LayoutState& state) const
{
    const QList<int> splitterSizes = splitter_->sizes();
    if (splitterSizes.size() != static_cast<qsizetype>(state.order.size())) {
        return;
    }

    const std::vector<core::PanelId> visible = core::visiblePanels(state);
    for (std::size_t i = 0; i < state.order.size(); ++i) {
        const core::PanelId id = state.order[i];
        if (std::find(visible.begin(), visible.end(), id) == visible.end()) {
            continue;
        }
        const int size = splitterSizes.at(static_cast<qsizetype>(i));
        if (size > 0) {
            state.sizes[id] = size;
        }
    }
}

void LayoutManager::apply(const core::LayoutState& requested)
{
    core::LayoutState next = requested;
    if (!core::isValidOrder(next.order)) {
        next.order = core::defaultLayout().order;
    }

    // The sizes of panels that the new mode hides must survive: read the
    // current widths first, then fill in the documented default only where
    // neither the request nor the current state carries a size.
    captureSizes(state_);
    constexpr std::array<core::PanelId, 3> kAllPanels{core::PanelId::Explorer,
                                                      core::PanelId::Preview,
                                                      core::PanelId::Source};
    for (const core::PanelId id : kAllPanels) {
        const auto requestedSize = next.sizes.find(id);
        if (requestedSize != next.sizes.end() && requestedSize->second > 0) {
            continue;
        }
        const auto currentSize = state_.sizes.find(id);
        next.sizes[id] = currentSize != state_.sizes.end() && currentSize->second > 0
                             ? currentSize->second
                             : core::defaultPanelSize(id);
    }

    state_ = next;

    // insertWidget moves an existing child to the new position; it never
    // creates a panel.
    for (std::size_t i = 0; i < state_.order.size(); ++i) {
        splitter_->insertWidget(static_cast<int>(i), panel(state_.order[i]));
    }

    const std::vector<core::PanelId> visible = core::visiblePanels(state_);
    for (const core::PanelId id : {core::PanelId::Explorer, core::PanelId::Preview,
                                   core::PanelId::Source}) {
        panel(id)->setVisible(std::find(visible.begin(), visible.end(), id) != visible.end());
    }

    int total = 0;
    for (const core::PanelId id : visible) {
        const auto size = state_.sizes.find(id);
        total += size != state_.sizes.end() ? std::max(size->second, 0) : 0;
    }
    if (total <= 0) {
        total = static_cast<int>(visible.size());
    }

    const Qt::Orientation orientation = splitter_->orientation();
    int available =
        orientation == Qt::Horizontal ? splitter_->width() : splitter_->height();
    if (available <= 0) {
        available = total;
    }

    QList<int> sizes;
    sizes.reserve(static_cast<qsizetype>(state_.order.size()));
    for (const core::PanelId id : state_.order) {
        if (std::find(visible.begin(), visible.end(), id) == visible.end()) {
            sizes.append(0);
            continue;
        }
        const auto size = state_.sizes.find(id);
        const int weight = size != state_.sizes.end() ? std::max(size->second, 0) : 0;
        sizes.append(std::max(1, weight * available / total));
    }
    splitter_->setSizes(sizes);
}

} // namespace trimark::ui
