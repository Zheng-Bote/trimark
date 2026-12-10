/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SidePanelWidget.cpp
 * @brief Implementation of the tabbed explorer panel.
 */
#include "widgets/SidePanelWidget.hpp"

#include "widgets/ExplorerWidget.hpp"
#include "widgets/OutlineWidget.hpp"

#include <QTabWidget>
#include <QVBoxLayout>

namespace trimark::widgets {

SidePanelWidget::SidePanelWidget(ExplorerWidget* explorer, QWidget* parent)
    : QWidget(parent)
    , tabs_(new QTabWidget(this))
    , explorer_(explorer)
    , outline_(new OutlineWidget(tabs_))
{
    tabs_->setObjectName(QStringLiteral("sidePanelTabs"));
    tabs_->addTab(explorer_, tr("Files"));
    tabs_->addTab(outline_, tr("Contents"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tabs_);

    connect(tabs_, &QTabWidget::currentChanged, this, [this](int index) {
        Q_EMIT currentTabChanged(index == 1 ? core::SidePanelTab::Contents
                                            : core::SidePanelTab::Files);
    });
}

SidePanelWidget::~SidePanelWidget() = default;

void SidePanelWidget::setCurrentTab(core::SidePanelTab tab)
{
    const int index = tab == core::SidePanelTab::Contents ? 1 : 0;
    tabs_->setCurrentIndex(index);
}

core::SidePanelTab SidePanelWidget::currentTab() const
{
    return tabs_->currentIndex() == 1 ? core::SidePanelTab::Contents
                                      : core::SidePanelTab::Files;
}

ExplorerWidget* SidePanelWidget::explorer() const noexcept
{
    return explorer_;
}

OutlineWidget* SidePanelWidget::outlineWidget() const noexcept
{
    return outline_;
}

QTabWidget* SidePanelWidget::tabWidget() const noexcept
{
    return tabs_;
}

} // namespace trimark::widgets
