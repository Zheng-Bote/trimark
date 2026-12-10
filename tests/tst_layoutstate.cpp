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
