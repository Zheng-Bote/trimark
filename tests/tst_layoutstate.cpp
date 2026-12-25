/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_layoutstate.cpp
 * @brief Tests for the pure layout model.
 */
#include "core/LayoutState.hpp"

#include <QStringList>
#include <QTest>

using trimark::core::LayoutMode;
using trimark::core::LayoutState;
using trimark::core::PanelId;

namespace {

[[nodiscard]] QString names(const std::vector<PanelId>& panels)
{
    QStringList result;
    for (const PanelId panel : panels) {
        result.append(trimark::core::panelIdToString(panel));
    }
    return result.join(QLatin1Char(','));
}

[[nodiscard]] QString names(const std::array<PanelId, 3>& panels)
{
    return trimark::core::orderToStrings(panels).join(QLatin1Char(','));
}

[[nodiscard]] LayoutState stateWith(LayoutMode mode, std::array<PanelId, 3> order)
{
    LayoutState state;
    state.mode = mode;
    state.order = order;
    return state;
}

} // namespace

class TestLayoutState : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void defaultLayoutIsThreePanels();
    void visiblePanelsFollowMode();
    void visiblePanelsFollowOrder();
    void explorerIsChosenPerSingleView();
    void withExplorerInSplitModes();
    void isPanelVisibleForAllModes();
    void swapExchangesPreviewAndSourceInSplitModes();
    void swapInSinglePanelModeSwitchesMode();
    void withModeKeepsOrderAndSizes();
    void isValidOrderRequiresAPermutation();
    void serialisationRoundTrips();
    void parsingRejectsUnknownValues();
};

// mvp-reader-3-layout AC-2: the default layout is Explorer, Preview, Source with
// 20/40/40 sizes.
void TestLayoutState::defaultLayoutIsThreePanels()
{
    const LayoutState state = trimark::core::defaultLayout();
    QCOMPARE(state.mode, LayoutMode::All);
    QCOMPARE(names(state.order), QStringLiteral("explorer,preview,source"));
    QCOMPARE(state.sizes.at(PanelId::Explorer), 20);
    QCOMPARE(state.sizes.at(PanelId::Preview), 40);
    QCOMPARE(state.sizes.at(PanelId::Source), 40);
    QCOMPARE(trimark::core::visiblePanels(state).size(), std::size_t{3});
}

// mvp-reader-3-layout AC-1: each layout mode selects its panels.
void TestLayoutState::visiblePanelsFollowMode()
{
    const LayoutState base = trimark::core::defaultLayout();

    QCOMPARE(names(trimark::core::visiblePanels(trimark::core::withMode(base, LayoutMode::ExplorerOnly))),
             QStringLiteral("explorer"));
    QCOMPARE(names(trimark::core::visiblePanels(trimark::core::withMode(base, LayoutMode::PreviewOnly))),
             QStringLiteral("preview"));
    QCOMPARE(names(trimark::core::visiblePanels(trimark::core::withMode(base, LayoutMode::SourceOnly))),
             QStringLiteral("source"));
    QCOMPARE(
        names(trimark::core::visiblePanels(trimark::core::withMode(base, LayoutMode::PreviewSource))),
        QStringLiteral("preview,source"));
    QCOMPARE(names(trimark::core::visiblePanels(trimark::core::withMode(base, LayoutMode::All))),
             QStringLiteral("explorer,preview,source"));
}

// mvp-reader-3-layout AC-2: visible panels are reported in the configured order.
void TestLayoutState::visiblePanelsFollowOrder()
{
    const LayoutState state =
        stateWith(LayoutMode::All, {PanelId::Source, PanelId::Explorer, PanelId::Preview});

    QCOMPARE(names(trimark::core::visiblePanels(state)),
             QStringLiteral("source,explorer,preview"));
    QCOMPARE(names(trimark::core::visiblePanels(trimark::core::withMode(state, LayoutMode::PreviewSource))),
             QStringLiteral("source,preview"));
}

// view-options AC-1: Preview only and Source only each store their own Explorer
// choice, visiblePanels includes it in the configured order, withMode keeps
// both flags and the default is without Explorer.
void TestLayoutState::explorerIsChosenPerSingleView()
{
    const LayoutState base = trimark::core::defaultLayout();
    QVERIFY(!base.explorerWithPreview);
    QVERIFY(!base.explorerWithSource);

    const LayoutState previewOnly = trimark::core::withMode(base, LayoutMode::PreviewOnly);
    QCOMPARE(names(trimark::core::visiblePanels(previewOnly)), QStringLiteral("preview"));
    const LayoutState sourceOnly = trimark::core::withMode(base, LayoutMode::SourceOnly);
    QCOMPARE(names(trimark::core::visiblePanels(sourceOnly)), QStringLiteral("source"));

    LayoutState previewWithExplorer = trimark::core::withExplorer(previewOnly, true);
    QCOMPARE(previewWithExplorer.mode, LayoutMode::PreviewOnly);
    QVERIFY(previewWithExplorer.explorerWithPreview);
    QVERIFY(!previewWithExplorer.explorerWithSource);
    QCOMPARE(names(trimark::core::visiblePanels(previewWithExplorer)),
             QStringLiteral("explorer,preview"));

    previewWithExplorer.order = {PanelId::Preview, PanelId::Source, PanelId::Explorer};
    QCOMPARE(names(trimark::core::visiblePanels(previewWithExplorer)),
             QStringLiteral("preview,explorer"));

    LayoutState sourceWithExplorer =
        trimark::core::withExplorer(trimark::core::withMode(previewWithExplorer,
                                                            LayoutMode::SourceOnly),
                                    true);
    QCOMPARE(sourceWithExplorer.mode, LayoutMode::SourceOnly);
    QVERIFY(sourceWithExplorer.explorerWithPreview);
    QVERIFY(sourceWithExplorer.explorerWithSource);
    QCOMPARE(names(trimark::core::visiblePanels(sourceWithExplorer)),
             QStringLiteral("source,explorer"));

    // withMode changes the view back and forth without touching either flag.
    LayoutState roundTrip = trimark::core::withMode(sourceWithExplorer, LayoutMode::PreviewOnly);
    roundTrip = trimark::core::withMode(roundTrip, LayoutMode::SourceOnly);
    roundTrip = trimark::core::withMode(roundTrip, LayoutMode::PreviewOnly);
    QVERIFY(roundTrip.explorerWithPreview);
    QVERIFY(roundTrip.explorerWithSource);
    QCOMPARE(names(trimark::core::visiblePanels(roundTrip)),
             QStringLiteral("preview,explorer"));

    // Hiding the Explorer in Preview only keeps the Source choice.
    const LayoutState hiddenInPreview = trimark::core::withExplorer(roundTrip, false);
    QCOMPARE(hiddenInPreview.mode, LayoutMode::PreviewOnly);
    QVERIFY(!hiddenInPreview.explorerWithPreview);
    QVERIFY(hiddenInPreview.explorerWithSource);
    QCOMPARE(names(trimark::core::visiblePanels(hiddenInPreview)), QStringLiteral("preview"));
}

// view-options AC-2: Preview+Source with the Explorer on becomes All, All with
// the Explorer off becomes Preview+Source, and Explorer only does not change.
void TestLayoutState::withExplorerInSplitModes()
{
    const LayoutState base = trimark::core::defaultLayout();
    const LayoutState twoPanel = trimark::core::withMode(base, LayoutMode::PreviewSource);

    const LayoutState all = trimark::core::withExplorer(twoPanel, true);
    QCOMPARE(all.mode, LayoutMode::All);
    QCOMPARE(names(trimark::core::visiblePanels(all)),
             QStringLiteral("explorer,preview,source"));

    const LayoutState previewSource = trimark::core::withExplorer(all, false);
    QCOMPARE(previewSource.mode, LayoutMode::PreviewSource);
    QCOMPARE(names(trimark::core::visiblePanels(previewSource)),
             QStringLiteral("preview,source"));

    const LayoutState stillPreviewSource = trimark::core::withExplorer(twoPanel, false);
    QCOMPARE(stillPreviewSource.mode, LayoutMode::PreviewSource);

    LayoutState explorerOnly = trimark::core::withMode(base, LayoutMode::ExplorerOnly);
    explorerOnly.explorerWithPreview = true;
    explorerOnly.explorerWithSource = true;
    const LayoutState unchangedOn = trimark::core::withExplorer(explorerOnly, true);
    QCOMPARE(unchangedOn.mode, LayoutMode::ExplorerOnly);
    QVERIFY(unchangedOn.explorerWithPreview);
    QVERIFY(unchangedOn.explorerWithSource);
    const LayoutState unchangedOff = trimark::core::withExplorer(explorerOnly, false);
    QCOMPARE(unchangedOff.mode, LayoutMode::ExplorerOnly);
    QVERIFY(unchangedOff.explorerWithPreview);
    QVERIFY(unchangedOff.explorerWithSource);
}

// view-options AC-2: isPanelVisible reports every panel of every mode with the
// per-view Explorer choice.
void TestLayoutState::isPanelVisibleForAllModes()
{
    const LayoutState base = trimark::core::defaultLayout();
    const auto visible = [](const LayoutState& state, PanelId panel) {
        return trimark::core::isPanelVisible(state, panel);
    };

    const LayoutState explorerOnly = trimark::core::withMode(base, LayoutMode::ExplorerOnly);
    QVERIFY(visible(explorerOnly, PanelId::Explorer));
    QVERIFY(!visible(explorerOnly, PanelId::Preview));
    QVERIFY(!visible(explorerOnly, PanelId::Source));

    const LayoutState previewOnly = trimark::core::withMode(base, LayoutMode::PreviewOnly);
    QVERIFY(!visible(previewOnly, PanelId::Explorer));
    QVERIFY(visible(previewOnly, PanelId::Preview));
    QVERIFY(!visible(previewOnly, PanelId::Source));
    const LayoutState previewWithExplorer = trimark::core::withExplorer(previewOnly, true);
    QVERIFY(visible(previewWithExplorer, PanelId::Explorer));
    QVERIFY(visible(previewWithExplorer, PanelId::Preview));
    QVERIFY(!visible(previewWithExplorer, PanelId::Source));

    const LayoutState sourceOnly = trimark::core::withMode(base, LayoutMode::SourceOnly);
    QVERIFY(!visible(sourceOnly, PanelId::Explorer));
    QVERIFY(!visible(sourceOnly, PanelId::Preview));
    QVERIFY(visible(sourceOnly, PanelId::Source));
    const LayoutState sourceWithExplorer = trimark::core::withExplorer(sourceOnly, true);
    QVERIFY(visible(sourceWithExplorer, PanelId::Explorer));
    QVERIFY(!visible(sourceWithExplorer, PanelId::Preview));
    QVERIFY(visible(sourceWithExplorer, PanelId::Source));

    const LayoutState previewSource = trimark::core::withMode(base, LayoutMode::PreviewSource);
    QVERIFY(!visible(previewSource, PanelId::Explorer));
    QVERIFY(visible(previewSource, PanelId::Preview));
    QVERIFY(visible(previewSource, PanelId::Source));

    const LayoutState all = trimark::core::withMode(base, LayoutMode::All);
    QVERIFY(visible(all, PanelId::Explorer));
    QVERIFY(visible(all, PanelId::Preview));
    QVERIFY(visible(all, PanelId::Source));
}

// mvp-reader-3-layout AC-2: Swap exchanges the Preview and Source positions in
// the split modes only; a single panel and Explorer-only keep the order.
void TestLayoutState::swapExchangesPreviewAndSourceInSplitModes()
{
    LayoutState state =
        stateWith(LayoutMode::All, {PanelId::Source, PanelId::Preview, PanelId::Explorer});
    LayoutState swapped = trimark::core::swapPreviewSource(state);
    QCOMPARE(names(swapped.order), QStringLiteral("preview,source,explorer"));
    QCOMPARE(swapped.mode, LayoutMode::All);

    swapped = trimark::core::swapPreviewSource(swapped);
    QCOMPARE(names(swapped.order), QStringLiteral("source,preview,explorer"));

    state = stateWith(LayoutMode::PreviewSource,
                      {PanelId::Explorer, PanelId::Preview, PanelId::Source});
    swapped = trimark::core::swapPreviewSource(state);
    QCOMPARE(swapped.mode, LayoutMode::PreviewSource);
    QCOMPARE(names(swapped.order), QStringLiteral("explorer,source,preview"));

    // ExplorerOnly changes nothing, not even the stored order.
    state = stateWith(LayoutMode::ExplorerOnly,
                      {PanelId::Explorer, PanelId::Preview, PanelId::Source});
    swapped = trimark::core::swapPreviewSource(state);
    QCOMPARE(swapped.mode, LayoutMode::ExplorerOnly);
    QCOMPARE(names(swapped.order), QStringLiteral("explorer,preview,source"));
}

// mvp-reader-3-layout AC-2: in single-panel mode Swap only switches Preview-only
// and Source-only and leaves the stored order untouched.
void TestLayoutState::swapInSinglePanelModeSwitchesMode()
{
    const auto order = [](const LayoutState& state) { return names(state.order); };
    const QString expected = QStringLiteral("explorer,preview,source");
    LayoutState state =
        stateWith(LayoutMode::PreviewOnly, {PanelId::Explorer, PanelId::Preview, PanelId::Source});
    LayoutState swapped = trimark::core::swapPreviewSource(state);
    QCOMPARE(swapped.mode, LayoutMode::SourceOnly);
    QCOMPARE(order(swapped), expected);

    state.mode = LayoutMode::SourceOnly;
    swapped = trimark::core::swapPreviewSource(state);
    QCOMPARE(swapped.mode, LayoutMode::PreviewOnly);
    QCOMPARE(order(swapped), expected);

    state.mode = LayoutMode::PreviewSource;
    QCOMPARE(trimark::core::swapPreviewSource(state).mode, LayoutMode::PreviewSource);
}

// mvp-reader-3-layout AC-2: changing the mode keeps the order and every panel size.
void TestLayoutState::withModeKeepsOrderAndSizes()
{
    LayoutState state =
        stateWith(LayoutMode::All, {PanelId::Preview, PanelId::Source, PanelId::Explorer});
    state.sizes[PanelId::Explorer] = 300;
    state.sizes[PanelId::Preview] = 500;
    state.sizes[PanelId::Source] = 400;

    const LayoutState changed = trimark::core::withMode(state, LayoutMode::PreviewSource);
    QCOMPARE(changed.mode, LayoutMode::PreviewSource);
    QCOMPARE(names(changed.order), QStringLiteral("preview,source,explorer"));
    QCOMPARE(changed.sizes.at(PanelId::Explorer), 300);
    QCOMPARE(changed.sizes.at(PanelId::Preview), 500);
    QCOMPARE(changed.sizes.at(PanelId::Source), 400);
}

// mvp-reader-3-layout AC-2: an order is only valid as a permutation of the three panels.
void TestLayoutState::isValidOrderRequiresAPermutation()
{
    QVERIFY(trimark::core::isValidOrder(
        {PanelId::Explorer, PanelId::Preview, PanelId::Source}));
    QVERIFY(trimark::core::isValidOrder(
        {PanelId::Source, PanelId::Explorer, PanelId::Preview}));
    QVERIFY(!trimark::core::isValidOrder(
        {PanelId::Explorer, PanelId::Explorer, PanelId::Source}));
    QVERIFY(!trimark::core::isValidOrder(
        {PanelId::Preview, PanelId::Preview, PanelId::Preview}));
}

// mvp-reader-3-layout AC-3: layout mode and order survive the settings string form.
void TestLayoutState::serialisationRoundTrips()
{
    for (const LayoutMode mode : {LayoutMode::ExplorerOnly, LayoutMode::PreviewOnly,
                                  LayoutMode::SourceOnly, LayoutMode::PreviewSource,
                                  LayoutMode::All}) {
        const std::optional<LayoutMode> parsed =
            trimark::core::layoutModeFromString(trimark::core::layoutModeToString(mode));
        QVERIFY(parsed.has_value());
        QCOMPARE(*parsed, mode);
    }

    const std::array<PanelId, 3> order{PanelId::Source, PanelId::Explorer, PanelId::Preview};
    const std::optional<std::array<PanelId, 3>> parsed =
        trimark::core::orderFromStrings(trimark::core::orderToStrings(order));
    QVERIFY(parsed.has_value());
    QCOMPARE(names(*parsed), QStringLiteral("source,explorer,preview"));

    QCOMPARE(trimark::core::panelIdToString(PanelId::Explorer), QStringLiteral("explorer"));
    QVERIFY(trimark::core::panelIdFromString(QStringLiteral("preview")).has_value());
}

// mvp-reader-3-layout AC-3: unknown or incomplete stored values are rejected.
void TestLayoutState::parsingRejectsUnknownValues()
{
    QVERIFY(!trimark::core::layoutModeFromString(QStringLiteral("quad")).has_value());
    QVERIFY(!trimark::core::layoutModeFromString(QString()).has_value());
    QVERIFY(!trimark::core::panelIdFromString(QStringLiteral("terminal")).has_value());

    QVERIFY(!trimark::core::orderFromStrings({QStringLiteral("explorer"),
                                              QStringLiteral("preview")})
                 .has_value());
    QVERIFY(!trimark::core::orderFromStrings({QStringLiteral("explorer"),
                                              QStringLiteral("explorer"),
                                              QStringLiteral("source")})
                 .has_value());
    QVERIFY(!trimark::core::orderFromStrings({QStringLiteral("explorer"),
                                              QStringLiteral("preview"),
                                              QStringLiteral("terminal")})
                 .has_value());
}

QTEST_MAIN(TestLayoutState)
#include "tst_layoutstate.moc"
