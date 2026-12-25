/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_layoutmanager.cpp
 * @brief Tests for applying a LayoutState to a QSplitter.
 */
#include "core/LayoutState.hpp"
#include "ui/LayoutManager.hpp"

#include <QLabel>
#include <QSplitter>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>

#include <array>
#include <memory>

using trimark::core::LayoutMode;
using trimark::core::LayoutState;
using trimark::core::PanelId;
using trimark::ui::LayoutManager;

class TestLayoutManager : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void appliesDefaultLayoutInOrder();
    void appliesConfiguredOrderAndKeepsEveryWidth();
    void hidesPanelsWithoutRecreatingThem();
    void explorerToggleInPreviewOnlyKeepsWidgetsAndSizes();
    void hiddenPanelKeepsItsStoredSize();
    void singlePanelRoundTripKeepsEveryWidth();
    void twoPanelRoundTripKeepsEveryWidth();
    void manualSplitInTwoPanelModeSurvivesARoundTrip();

private:
    [[nodiscard]] QWidget* panel(PanelId id) const;
    [[nodiscard]] int widthOf(PanelId id) const;

    QWidget* host_{nullptr};
    QSplitter* splitter_{nullptr};
    std::array<QWidget*, 3> panels_{nullptr, nullptr, nullptr};
    std::unique_ptr<LayoutManager> manager_;
};

void TestLayoutManager::init()
{
    host_ = new QWidget();
    auto* layout = new QVBoxLayout(host_);
    splitter_ = new QSplitter(Qt::Horizontal, host_);
    splitter_->setChildrenCollapsible(false);
    layout->addWidget(splitter_);

    for (std::size_t i = 0; i < panels_.size(); ++i) {
        auto* widget = new QWidget(splitter_);
        widget->setObjectName(QStringLiteral("panel%1").arg(i));
        auto* panelLayout = new QVBoxLayout(widget);
        panelLayout->addWidget(new QLabel(QStringLiteral("panel %1").arg(i), widget));
        panels_[i] = widget;
        splitter_->addWidget(widget);
    }

    manager_ =
        std::make_unique<LayoutManager>(splitter_, std::array<QWidget*, 3>{panels_[0], panels_[1],
                                                                          panels_[2]});
    host_->resize(900, 600);
    host_->show();
    QVERIFY(QTest::qWaitForWindowExposed(host_));
    QTRY_VERIFY(splitter_->sizes().value(0) > 0);
}

void TestLayoutManager::cleanup()
{
    manager_.reset();
    delete host_;
    host_ = nullptr;
    splitter_ = nullptr;
    panels_ = {nullptr, nullptr, nullptr};
}

QWidget* TestLayoutManager::panel(PanelId id) const
{
    return panels_.at(static_cast<std::size_t>(id));
}

int TestLayoutManager::widthOf(PanelId id) const
{
    for (int i = 0; i < splitter_->count(); ++i) {
        if (splitter_->widget(i) == panel(id)) {
            return splitter_->sizes().value(i);
        }
    }
    return -1;
}

// mvp-reader-3-layout AC-1: the three-panel layout shows Explorer, Preview and
// Source in that order.
void TestLayoutManager::appliesDefaultLayoutInOrder()
{
    manager_->apply(trimark::core::defaultLayout());

    QTRY_COMPARE(splitter_->count(), 3);
    QVERIFY(panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Preview)->isVisible());
    QVERIFY(panel(PanelId::Source)->isVisible());
    QCOMPARE(splitter_->widget(0), panel(PanelId::Explorer));
    QCOMPARE(splitter_->widget(1), panel(PanelId::Preview));
    QCOMPARE(splitter_->widget(2), panel(PanelId::Source));

    const LayoutState state = manager_->state();
    QCOMPARE(state.mode, LayoutMode::All);
    QCOMPARE(state.order[0], PanelId::Explorer);
}

// mvp-reader-3-layout AC-2: a configured order is applied and every panel keeps
// its width because the sizes belong to the panel, not the splitter position.
void TestLayoutManager::appliesConfiguredOrderAndKeepsEveryWidth()
{
    manager_->apply(trimark::core::defaultLayout());
    QTRY_VERIFY(widthOf(PanelId::Explorer) > 0);

    const int explorerWidth = widthOf(PanelId::Explorer);
    const int previewWidth = widthOf(PanelId::Preview);
    const int sourceWidth = widthOf(PanelId::Source);

    LayoutState reordered = manager_->state();
    reordered.order = {PanelId::Source, PanelId::Explorer, PanelId::Preview};
    manager_->apply(reordered);

    QCOMPARE(splitter_->widget(0), panel(PanelId::Source));
    QCOMPARE(splitter_->widget(1), panel(PanelId::Explorer));
    QCOMPARE(splitter_->widget(2), panel(PanelId::Preview));
    QVERIFY(qAbs(widthOf(PanelId::Explorer) - explorerWidth) <= 8);
    QVERIFY(qAbs(widthOf(PanelId::Preview) - previewWidth) <= 8);
    QVERIFY(qAbs(widthOf(PanelId::Source) - sourceWidth) <= 8);
}

// mvp-reader-3-layout AC-1: hiding panels rearranges the existing widgets and
// keeps their state; no panel is recreated.
void TestLayoutManager::hidesPanelsWithoutRecreatingThem()
{
    manager_->apply(trimark::core::defaultLayout());
    const std::array<QWidget*, 3> before = panels_;

    LayoutState twoPanels = trimark::core::withMode(manager_->state(), LayoutMode::PreviewSource);
    manager_->apply(twoPanels);

    QVERIFY(!panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Preview)->isVisible());
    QVERIFY(panel(PanelId::Source)->isVisible());
    QCOMPARE(panel(PanelId::Explorer), before[0]);
    QCOMPARE(panel(PanelId::Preview), before[1]);
    QCOMPARE(panel(PanelId::Source), before[2]);
    QCOMPARE(splitter_->widget(0), panel(PanelId::Explorer));
    QCOMPARE(splitter_->widget(1), panel(PanelId::Preview));
    QCOMPARE(splitter_->widget(2), panel(PanelId::Source));

    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::PreviewOnly));
    QVERIFY(!panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Preview)->isVisible());
    QVERIFY(!panel(PanelId::Source)->isVisible());

    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::All));
    QVERIFY(panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Source)->isVisible());
    QCOMPARE(panel(PanelId::Explorer), before[0]);
    QCOMPARE(panel(PanelId::Preview), before[1]);
    QCOMPARE(panel(PanelId::Source), before[2]);
}

// view-options AC-4: toggling the Explorer in Preview only keeps the same
// panel widgets, shows Preview, hides Source and restores the three sizes.
void TestLayoutManager::explorerToggleInPreviewOnlyKeepsWidgetsAndSizes()
{
    manager_->apply(trimark::core::defaultLayout());
    QTRY_VERIFY(widthOf(PanelId::Explorer) > 0);

    const std::array<QWidget*, 3> before = panels_;
    const int explorerWidth = widthOf(PanelId::Explorer);
    const int previewWidth = widthOf(PanelId::Preview);
    const int sourceWidth = widthOf(PanelId::Source);

    LayoutState preview = trimark::core::withMode(manager_->state(), LayoutMode::PreviewOnly);
    preview = trimark::core::withExplorer(preview, true);
    manager_->apply(preview);
    QVERIFY(panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Preview)->isVisible());
    QVERIFY(!panel(PanelId::Source)->isVisible());
    QCOMPARE(panel(PanelId::Explorer), before[0]);
    QCOMPARE(panel(PanelId::Preview), before[1]);
    QCOMPARE(panel(PanelId::Source), before[2]);

    manager_->apply(trimark::core::withExplorer(manager_->state(), false));
    QVERIFY(!panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Preview)->isVisible());
    QVERIFY(!panel(PanelId::Source)->isVisible());
    QCOMPARE(panel(PanelId::Explorer), before[0]);
    QCOMPARE(panel(PanelId::Preview), before[1]);
    QCOMPARE(panel(PanelId::Source), before[2]);

    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::All));
    QVERIFY(panel(PanelId::Explorer)->isVisible());
    QVERIFY(panel(PanelId::Preview)->isVisible());
    QVERIFY(panel(PanelId::Source)->isVisible());
    QCOMPARE(panel(PanelId::Explorer), before[0]);
    QCOMPARE(panel(PanelId::Preview), before[1]);
    QCOMPARE(panel(PanelId::Source), before[2]);
    QVERIFY(qAbs(widthOf(PanelId::Explorer) - explorerWidth) <= 8);
    QVERIFY(qAbs(widthOf(PanelId::Preview) - previewWidth) <= 8);
    QVERIFY(qAbs(widthOf(PanelId::Source) - sourceWidth) <= 8);
}

// mvp-reader-3-layout AC-2: a hidden panel keeps its stored size.
void TestLayoutManager::hiddenPanelKeepsItsStoredSize()
{
    LayoutState state = trimark::core::defaultLayout();
    state.sizes[PanelId::Explorer] = 120;
    state.sizes[PanelId::Preview] = 400;
    state.sizes[PanelId::Source] = 380;
    manager_->apply(state);
    QTRY_VERIFY(widthOf(PanelId::Explorer) > 0);
    const LayoutState visible = manager_->state();

    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::PreviewOnly));
    QVERIFY(!panel(PanelId::Explorer)->isVisible());

    const LayoutState hidden = manager_->state();
    QCOMPARE(hidden.sizes.at(PanelId::Explorer), visible.sizes.at(PanelId::Explorer));
    QCOMPARE(hidden.sizes.at(PanelId::Source), visible.sizes.at(PanelId::Source));
}

// mvp-reader-3-layout AC-2: switching 3 -> 1 -> 3 any number of times restores
// the original widths; the single visible panel never absorbs the full window.
void TestLayoutManager::singlePanelRoundTripKeepsEveryWidth()
{
    LayoutState state = trimark::core::defaultLayout();
    state.sizes[PanelId::Explorer] = 200;
    state.sizes[PanelId::Preview] = 400;
    state.sizes[PanelId::Source] = 300;
    manager_->apply(state);
    QTRY_VERIFY(widthOf(PanelId::Explorer) > 0);

    const int explorerWidth = widthOf(PanelId::Explorer);
    const int previewWidth = widthOf(PanelId::Preview);
    const int sourceWidth = widthOf(PanelId::Source);

    for (int round = 0; round < 3; ++round) {
        manager_->apply(
            trimark::core::withMode(manager_->state(), LayoutMode::PreviewOnly));
        QVERIFY(!panel(PanelId::Explorer)->isVisible());
        QVERIFY(!panel(PanelId::Source)->isVisible());

        manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::All));
        QVERIFY(qAbs(widthOf(PanelId::Explorer) - explorerWidth) <= 8);
        QVERIFY(qAbs(widthOf(PanelId::Preview) - previewWidth) <= 8);
        QVERIFY(qAbs(widthOf(PanelId::Source) - sourceWidth) <= 8);
    }
}

// mvp-reader-3-layout AC-2: switching 3 -> 2 -> 3 any number of times restores
// the original widths instead of shrinking the hidden panel on every switch.
void TestLayoutManager::twoPanelRoundTripKeepsEveryWidth()
{
    LayoutState state = trimark::core::defaultLayout();
    state.sizes[PanelId::Explorer] = 200;
    state.sizes[PanelId::Preview] = 400;
    state.sizes[PanelId::Source] = 300;
    manager_->apply(state);
    QTRY_VERIFY(widthOf(PanelId::Explorer) > 0);

    const int explorerWidth = widthOf(PanelId::Explorer);
    const int previewWidth = widthOf(PanelId::Preview);
    const int sourceWidth = widthOf(PanelId::Source);

    for (int round = 0; round < 3; ++round) {
        manager_->apply(
            trimark::core::withMode(manager_->state(), LayoutMode::PreviewSource));
        QVERIFY(!panel(PanelId::Explorer)->isVisible());

        manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::All));
        QVERIFY(qAbs(widthOf(PanelId::Explorer) - explorerWidth) <= 8);
        QVERIFY(qAbs(widthOf(PanelId::Preview) - previewWidth) <= 8);
        QVERIFY(qAbs(widthOf(PanelId::Source) - sourceWidth) <= 8);
    }
}

// mvp-reader-3-layout AC-2: a manual split in the two-panel mode keeps its ratio
// across a round trip through the three-panel mode.
void TestLayoutManager::manualSplitInTwoPanelModeSurvivesARoundTrip()
{
    manager_->apply(trimark::core::defaultLayout());
    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::PreviewSource));
    QTRY_VERIFY(widthOf(PanelId::Preview) > 0);

    splitter_->setSizes(QList<int>{0, 300, 500});
    QTRY_VERIFY(widthOf(PanelId::Preview) > 0);
    QTRY_VERIFY(widthOf(PanelId::Source) > 0);
    const int previewWidth = widthOf(PanelId::Preview);
    const int sourceWidth = widthOf(PanelId::Source);
    QVERIFY(previewWidth != sourceWidth);

    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::All));
    manager_->apply(trimark::core::withMode(manager_->state(), LayoutMode::PreviewSource));

    QVERIFY(qAbs(widthOf(PanelId::Preview) - previewWidth) <= 8);
    QVERIFY(qAbs(widthOf(PanelId::Source) - sourceWidth) <= 8);
}

QTEST_MAIN(TestLayoutManager)
#include "tst_layoutmanager.moc"
