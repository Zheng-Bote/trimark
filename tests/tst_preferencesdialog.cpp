/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_preferencesdialog.cpp
 * @brief Tests for the preferences dialog.
 */
#include "core/ColourScheme.hpp"
#include "core/LayoutState.hpp"
#include "core/SettingsManager.hpp"
#include "core/Theme.hpp"
#include "ui/PreferencesDialog.hpp"

#include <QColor>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStringList>
#include <QTest>

#include <memory>

using trimark::core::ColourTarget;
using trimark::core::CustomColours;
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
                                               FrontmatterDisplay::Hidden, 13);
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
    void editorFontSizeIsRangeLimitedAndReported();
    void colourGroupsShowDefaultsAndChosenColours();
    void contrastHintFollowsTheEffectivePair();
    void resetReportsAnEmptyChoiceForItsTargetOnly();
    void updateCheckPreferenceIsSetSilentlyAndReported();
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
    QCOMPARE(dialog->editorFontSize(), 13);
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

// appearance AC-5: the "Source editor" group offers a point size between 8 and
// 32, starts with the effective size and reports a change immediately.
void TestPreferencesDialog::editorFontSizeIsRangeLimitedAndReported()
{
    const auto dialog = makeDialog();
    auto* group = dialog->findChild<QGroupBox*>(QStringLiteral("sourceEditorGroup"));
    auto* fontSize = dialog->findChild<QSpinBox*>(QStringLiteral("editorFontSizeSpin"));
    QVERIFY(group != nullptr);
    QVERIFY(fontSize != nullptr);
    QCOMPARE(group->title(), QStringLiteral("Source editor"));

    QCOMPARE(fontSize->minimum(), trimark::core::SettingsManager::kEditorFontSizeMin);
    QCOMPARE(fontSize->maximum(), trimark::core::SettingsManager::kEditorFontSizeMax);
    QCOMPARE(fontSize->value(), 13);
    QVERIFY(fontSize->suffix().contains(QStringLiteral("pt")));

    QSignalSpy spy(dialog.get(), &PreferencesDialog::editorFontSizeChanged);
    fontSize->setValue(99);
    QCOMPARE(fontSize->value(), trimark::core::SettingsManager::kEditorFontSizeMax);
    QCOMPARE(dialog->editorFontSize(), trimark::core::SettingsManager::kEditorFontSizeMax);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toInt(), trimark::core::SettingsManager::kEditorFontSizeMax);

    dialog->setEditorFontSize(11);
    QCOMPARE(dialog->editorFontSize(), 11);
    QCOMPARE(spy.count(), 1);
}

// custom-colours AC-1: the "Colours" group has a "Preview" and a "Source editor"
// group, each with a background and text picker plus Reset, showing "Default"
// until a colour is chosen and the swatch and hex value afterwards.
void TestPreferencesDialog::colourGroupsShowDefaultsAndChosenColours()
{
    const auto dialog = makeDialog();
    dialog->setDefaultColours(ColourTarget::Preview, QColor(0xff, 0xff, 0xff),
                              QColor(0x1f, 0x23, 0x28));
    dialog->setDefaultColours(ColourTarget::Editor, QColor(0xff, 0xff, 0xff),
                              QColor(0x00, 0x00, 0x00));

    auto* coloursGroup = dialog->findChild<QGroupBox*>(QStringLiteral("coloursGroup"));
    auto* preview = dialog->findChild<QGroupBox*>(QStringLiteral("previewColoursGroup"));
    auto* editor = dialog->findChild<QGroupBox*>(QStringLiteral("editorColoursGroup"));
    QVERIFY(coloursGroup != nullptr);
    QVERIFY(preview != nullptr);
    QVERIFY(editor != nullptr);
    QCOMPARE(coloursGroup->title(), QStringLiteral("Colours"));
    QCOMPARE(preview->title(), QStringLiteral("Preview"));
    QCOMPARE(editor->title(), QStringLiteral("Source editor"));

    auto* previewBackground =
        dialog->findChild<QPushButton*>(QStringLiteral("previewBackgroundButton"));
    auto* previewText = dialog->findChild<QPushButton*>(QStringLiteral("previewTextButton"));
    auto* previewReset = dialog->findChild<QPushButton*>(QStringLiteral("previewResetButton"));
    auto* editorBackground =
        dialog->findChild<QPushButton*>(QStringLiteral("editorBackgroundButton"));
    QVERIFY(previewBackground != nullptr);
    QVERIFY(previewText != nullptr);
    QVERIFY(previewReset != nullptr);
    QVERIFY(editorBackground != nullptr);
    QCOMPARE(previewReset->text(), QStringLiteral("Reset"));
    QCOMPARE(previewBackground->text(), QStringLiteral("Default"));
    QCOMPARE(previewText->text(), QStringLiteral("Default"));
    QCOMPARE(editorBackground->text(), QStringLiteral("Default"));

    CustomColours colours;
    colours.background = QColor(0x00, 0x00, 0x00);
    colours.text = QColor(0x00, 0xff, 0x00);
    dialog->setCustomColours(ColourTarget::Preview, colours);

    QCOMPARE(previewBackground->text(), QStringLiteral("#000000"));
    QCOMPARE(previewText->text(), QStringLiteral("#00ff00"));
    QVERIFY(!previewBackground->icon().isNull());
    QVERIFY(dialog->customColours(ColourTarget::Editor).isEmpty());
}

// custom-colours AC-8: the hint appears only when both effective colours are
// known and their contrast is below 4.5:1; a partial pair is judged with the
// panel defaults, and the other group is unaffected.
void TestPreferencesDialog::contrastHintFollowsTheEffectivePair()
{
    const auto dialog = makeDialog();
    dialog->setDefaultColours(ColourTarget::Preview, QColor(0xff, 0xff, 0xff),
                              QColor(0x00, 0x00, 0x00));
    dialog->setDefaultColours(ColourTarget::Editor, QColor(0xff, 0xff, 0xff),
                              QColor(0x00, 0x00, 0x00));

    auto* previewHint =
        dialog->findChild<QLabel*>(QStringLiteral("previewContrastHint"));
    auto* editorHint = dialog->findChild<QLabel*>(QStringLiteral("editorContrastHint"));
    QVERIFY(previewHint != nullptr);
    QVERIFY(editorHint != nullptr);
    QVERIFY(previewHint->isHidden());
    QVERIFY(editorHint->isHidden());

    CustomColours low;
    low.background = QColor(0x88, 0x88, 0x88);
    low.text = QColor(0x77, 0x77, 0x77);
    dialog->setCustomColours(ColourTarget::Preview, low);
    QVERIFY(!previewHint->isHidden());
    QVERIFY(editorHint->isHidden());

    CustomColours good;
    good.background = QColor(0x00, 0x00, 0x00);
    good.text = QColor(0x00, 0xff, 0x00);
    dialog->setCustomColours(ColourTarget::Preview, good);
    QVERIFY(previewHint->isHidden());

    // Only the text colour set: judged against the default white background.
    CustomColours partial;
    partial.text = QColor(0xfe, 0xfe, 0xfe);
    dialog->setCustomColours(ColourTarget::Preview, partial);
    QVERIFY(!previewHint->isHidden());
}

// custom-colours AC-7: Reset reports an empty choice for its own target and
// leaves the other panel's colours alone.
void TestPreferencesDialog::resetReportsAnEmptyChoiceForItsTargetOnly()
{
    const auto dialog = makeDialog();
    dialog->setDefaultColours(ColourTarget::Preview, QColor(0xff, 0xff, 0xff),
                              QColor(0x00, 0x00, 0x00));
    dialog->setDefaultColours(ColourTarget::Editor, QColor(0xff, 0xff, 0xff),
                              QColor(0x00, 0x00, 0x00));

    CustomColours preview;
    preview.background = QColor(0x00, 0x00, 0x00);
    preview.text = QColor(0x00, 0xff, 0x00);
    CustomColours editor;
    editor.background = QColor(0x20, 0x20, 0x20);
    editor.text = QColor(0xf0, 0xf0, 0xf0);
    dialog->setCustomColours(ColourTarget::Preview, preview);
    dialog->setCustomColours(ColourTarget::Editor, editor);

    auto* reset = dialog->findChild<QPushButton*>(QStringLiteral("previewResetButton"));
    QVERIFY(reset != nullptr);
    QSignalSpy spy(dialog.get(), &PreferencesDialog::customColoursChanged);
    reset->click();

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).value<ColourTarget>(), ColourTarget::Preview);
    QVERIFY(spy.at(0).at(1).value<CustomColours>().isEmpty());
    QVERIFY(dialog->customColours(ColourTarget::Preview).isEmpty());
    QVERIFY(dialog->customColours(ColourTarget::Editor) == editor);

    auto* background =
        dialog->findChild<QPushButton*>(QStringLiteral("previewBackgroundButton"));
    QVERIFY(background != nullptr);
    QCOMPARE(background->text(), QStringLiteral("Default"));
}

// update-check AC-6: "Check for updates at start" is on by default, can be
// set without a signal, and reports a change.
void TestPreferencesDialog::updateCheckPreferenceIsSetSilentlyAndReported()
{
    const auto dialog = makeDialog();
    auto* group = dialog->findChild<QGroupBox*>(QStringLiteral("updatesGroup"));
    QVERIFY(group != nullptr);
    auto* check = dialog->findChild<QCheckBox*>(QStringLiteral("checkForUpdatesCheck"));
    QVERIFY(check != nullptr);
    QVERIFY(check->isChecked());
    QVERIFY(dialog->checkForUpdates());

    QSignalSpy spy(dialog.get(), &PreferencesDialog::checkForUpdatesChanged);
    dialog->setCheckForUpdates(false);
    QCOMPARE(spy.count(), 0);
    QVERIFY(!dialog->checkForUpdates());

    check->setChecked(true);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);
}

QTEST_MAIN(TestPreferencesDialog)
#include "tst_preferencesdialog.moc"
