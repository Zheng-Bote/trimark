/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_preferencesdialog.cpp
 * @brief Tests for the preferences dialog.
 */
#include "core/LayoutState.hpp"
#include "core/SettingsManager.hpp"
#include "core/Theme.hpp"
#include "ui/PreferencesDialog.hpp"

#include <QComboBox>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStringList>
#include <QTest>

#include <memory>

using trimark::core::FrontmatterDisplay;
using trimark::core::LayoutState;
using trimark::core::PanelId;
using trimark::core::ThemePreference;
using trimark::ui::PreferencesDialog;

namespace {

[[nodiscard]] std::unique_ptr<PreferencesDialog> makeDialog()
{
    LayoutState layout;
    layout.order = {PanelId::Source, PanelId::Explorer, PanelId::Preview};
    return std::make_unique<PreferencesDialog>(layout, ThemePreference::Dark, 2500, 420, 17,
                                               FrontmatterDisplay::Hidden);
}

} // namespace

class TestPreferencesDialog : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void showsInitialValues();
    void changingOnePanelKeepsAPermutation();
    void themeChangesAreReported();
    void delaysAreRangeLimitedAndReported();
    void previewGroupIsRangeLimitedAndReported();
};

// mvp-reader-3-layout AC-7: the dialog starts with the current layout order,
// theme, auto-save delay and preview debounce.
void TestPreferencesDialog::showsInitialValues()
{
    const auto dialog = makeDialog();
    QVERIFY(dialog->panelOrder() ==
            (std::array<PanelId, 3>{PanelId::Source, PanelId::Explorer, PanelId::Preview}));
    QCOMPARE(dialog->themePreference(), ThemePreference::Dark);
    QCOMPARE(dialog->autoSaveDelayMs(), 2500);
    QCOMPARE(dialog->previewDebounceMs(), 420);
    QCOMPARE(dialog->previewFontSize(), 17);
    QCOMPARE(dialog->frontmatterDisplay(), FrontmatterDisplay::Hidden);
}

// mvp-reader-3-layout AC-7: picking an already used panel swaps the positions
// and the reported order stays a permutation.
void TestPreferencesDialog::changingOnePanelKeepsAPermutation()
{
    const auto dialog = makeDialog();
    auto* first = dialog->findChild<QComboBox*>(QStringLiteral("orderCombo1"));
    QVERIFY(first != nullptr);

    QSignalSpy spy(dialog.get(), &PreferencesDialog::panelOrderChanged);
    first->setCurrentIndex(first->findData(QStringLiteral("preview")));

    QCOMPARE(spy.count(), 1);
    const QStringList reported = spy.at(0).at(0).toStringList();
    QCOMPARE(reported, (QStringList{QStringLiteral("preview"), QStringLiteral("explorer"),
                                    QStringLiteral("source")}));

    const std::array<PanelId, 3> order = dialog->panelOrder();
    QCOMPARE(order[0], PanelId::Preview);
    QCOMPARE(order[2], PanelId::Source);
    QVERIFY(trimark::core::isValidOrder(order));
}

// mvp-reader-3-layout AC-7: a theme change is reported immediately.
void TestPreferencesDialog::themeChangesAreReported()
{
    const auto dialog = makeDialog();
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("themeCombo"));
    QVERIFY(theme != nullptr);

    QSignalSpy spy(dialog.get(), &PreferencesDialog::themePreferenceChanged);
    theme->setCurrentIndex(theme->findData(static_cast<int>(ThemePreference::System)));

    QCOMPARE(spy.count(), 1);
    QCOMPARE(dialog->themePreference(), ThemePreference::System);
}

// mvp-reader-3-layout AC-7: the delay inputs stay in their documented ranges and
// report their value.
void TestPreferencesDialog::delaysAreRangeLimitedAndReported()
{
    const auto dialog = makeDialog();
    auto* autoSave = dialog->findChild<QSpinBox*>(QStringLiteral("autoSaveDelaySpin"));
    auto* debounce = dialog->findChild<QSpinBox*>(QStringLiteral("previewDebounceSpin"));
    QVERIFY(autoSave != nullptr);
    QVERIFY(debounce != nullptr);

    QCOMPARE(autoSave->minimum(), trimark::core::SettingsManager::kAutoSaveDelayMin);
    QCOMPARE(autoSave->maximum(), trimark::core::SettingsManager::kAutoSaveDelayMax);
    QCOMPARE(debounce->minimum(), trimark::core::SettingsManager::kPreviewDebounceMin);
    QCOMPARE(debounce->maximum(), trimark::core::SettingsManager::kPreviewDebounceMax);

    QSignalSpy autoSaveSpy(dialog.get(), &PreferencesDialog::autoSaveDelayChanged);
    QSignalSpy debounceSpy(dialog.get(), &PreferencesDialog::previewDebounceChanged);

    autoSave->setValue(50);
    QCOMPARE(autoSave->value(), trimark::core::SettingsManager::kAutoSaveDelayMin);
    QCOMPARE(autoSaveSpy.count(), 1);

    debounce->setValue(900);
    QCOMPARE(debounce->value(), trimark::core::SettingsManager::kPreviewDebounceMax);
    QCOMPARE(debounceSpy.count(), 1);
}

// preview-polish AC-5: the "Preview" group limits the font size to 12-24 px and
// reports a change immediately.
void TestPreferencesDialog::previewGroupIsRangeLimitedAndReported()
{
    const auto dialog = makeDialog();
    auto* fontSize = dialog->findChild<QSpinBox*>(QStringLiteral("previewFontSizeSpin"));
    auto* frontmatter = dialog->findChild<QComboBox*>(QStringLiteral("frontmatterCombo"));
    QVERIFY(fontSize != nullptr);
    QVERIFY(frontmatter != nullptr);

    QCOMPARE(fontSize->minimum(), trimark::core::SettingsManager::kPreviewFontSizeMin);
    QCOMPARE(fontSize->maximum(), trimark::core::SettingsManager::kPreviewFontSizeMax);
    QCOMPARE(fontSize->value(), 17);
    QVERIFY(fontSize->suffix().contains(QStringLiteral("px")));
    QCOMPARE(frontmatter->count(), 2);
    QCOMPARE(frontmatter->currentData().toInt(), static_cast<int>(FrontmatterDisplay::Hidden));

    QSignalSpy fontSpy(dialog.get(), &PreferencesDialog::previewFontSizeChanged);
    QSignalSpy frontSpy(dialog.get(), &PreferencesDialog::frontmatterDisplayChanged);

    fontSize->setValue(80);
    QCOMPARE(fontSize->value(), trimark::core::SettingsManager::kPreviewFontSizeMax);
    QCOMPARE(dialog->previewFontSize(), trimark::core::SettingsManager::kPreviewFontSizeMax);
    QCOMPARE(fontSpy.count(), 1);
    QCOMPARE(fontSpy.at(0).at(0).toInt(), trimark::core::SettingsManager::kPreviewFontSizeMax);

    // preview-polish AC-2: both front matter choices are offered, "Collapsed"
    // first, and a change is reported immediately.
    QCOMPARE(frontmatter->itemData(0).toInt(),
             static_cast<int>(FrontmatterDisplay::Collapsed));
    QCOMPARE(frontmatter->itemText(0), QStringLiteral("Collapsed"));
    QCOMPARE(frontmatter->itemText(1), QStringLiteral("Hidden"));

    frontmatter->setCurrentIndex(0);
    QCOMPARE(dialog->frontmatterDisplay(), FrontmatterDisplay::Collapsed);
    QCOMPARE(frontSpy.count(), 1);
    QCOMPARE(frontSpy.at(0).at(0).value<FrontmatterDisplay>(), FrontmatterDisplay::Collapsed);
}

QTEST_MAIN(TestPreferencesDialog)
#include "tst_preferencesdialog.moc"
