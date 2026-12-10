/**
 * SPDX-License-Identifier: Apache-2.0
 * @file LayoutManager.hpp
 * @brief Applies a LayoutState to one QSplitter without recreating widgets.
 */
#pragma once

#include "core/LayoutState.hpp"

#include <QObject>

#include <array>

class QSplitter;
class QWidget;

namespace trimark::ui {

/**
 * @brief Arranges the panel widgets that MainWindow owns.
 *
 * The manager owns no panels: it moves the existing widgets with
 * QSplitter::insertWidget, hides the panels a layout mode does not show and
 * restores each panel's own size. Before every change it reads the current
 * splitter sizes back into the state, so a hidden panel keeps its last width.
 */
class LayoutManager final : public QObject {
    Q_OBJECT

public:
    /** @brief Panels indexed by core::PanelId: Explorer, Preview, Source. */
    explicit LayoutManager(QSplitter* splitter, std::array<QWidget*, 3> panels,
                           QObject* parent = nullptr);
    ~LayoutManager() override;

    /** @brief Current layout with sizes read back from the splitter. */
    [[nodiscard]] core::LayoutState state() const;
    /** @brief Rearranges, hides and sizes the existing panels for @p state. */
    void apply(const core::LayoutState& state);

private:
    [[nodiscard]] QWidget* panel(core::PanelId id) const;
    /** @brief Copies the splitter sizes of the visible panels into @p state. */
    void captureSizes(core::LayoutState& state) const;

    QSplitter* splitter_;
    std::array<QWidget*, 3> panels_;
    core::LayoutState state_;
};

} // namespace trimark::ui
