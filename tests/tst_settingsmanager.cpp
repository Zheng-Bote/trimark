/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_settingsmanager.cpp
 * @brief Tests for the validated settings access.
 */
#include "core/SettingsManager.hpp"

#include <QDateTime>
#include <QSettings>
#include <QVersionNumber>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using trimark::core::ColourTarget;
using trimark::core::CustomColours;
using trimark::core::LayoutMode;
using trimark::core::LayoutState;
using trimark::core::PanelId;
using trimark::core::SettingsManager;
using trimark::core::ThemePreference;

class TestSettingsManager : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void readsDocumentedDefaults();
    void roundTripsWindowAndSessionValues();
    void roundTripsLayoutAndTheme();
    void roundTripsExplorerChoicesPerView();
    void missingOrInvalidExplorerChoicesAreFalse();
    void invalidValuesFallBackToDefaults();
    void invalidLayoutSizesFallBackToTheWholeDefaultLayout();
    void settingsVersionIsWrittenForInjectedSettings();
    void settersClampToRanges();
    void roundTripsPreviewTypographyAndFrontmatter();
    void roundTripsPreviewFullWidth();
    void missingOrInvalidPreviewFullWidthIsFalse();
    void invalidPreviewValuesFallBackToDefaults();
    void roundTripsEditorFontSize();
    void invalidEditorFontSizeFallsBackToThePlatformDefault();
    void roundTripsTheSidePanelTab();
    void invalidSidePanelTabFallsBackToFiles();
    void roundTripsCustomColours();
    void invalidStoredCustomColoursCountAsUnset();
    void resetRemovesBothKeysOfOneTargetOnly();
    void roundTripsTheUpdateCheckValues();
    void invalidUpdateCheckValuesFallBack();

private:
    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QSettings> settings_;
    std::unique_ptr<SettingsManager> manager_;
};

void TestSettingsManager::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    settings_ = std::make_unique<QSettings>(dir_->path() + QStringLiteral("/trimark.ini"),
                                            QSettings::IniFormat);
    manager_ = std::make_unique<SettingsManager>(*settings_);
}

void TestSettingsManager::cleanup()
{
    manager_.reset();
    settings_.reset();
    dir_.reset();
}

// mvp-reader-3-layout AC-3: an empty settings file yields the documented defaults.
void TestSettingsManager::readsDocumentedDefaults()
{
    QVERIFY(manager_->windowGeometry().isEmpty());
    QCOMPARE(manager_->windowMaximized(), false);
    QVERIFY(manager_->lastFolder().isEmpty());
    QCOMPARE(manager_->themePreference(), ThemePreference::System);
    QCOMPARE(manager_->autoSaveDelayMs(), SettingsManager::kAutoSaveDelayDefault);
    QCOMPARE(manager_->previewDebounceMs(), SettingsManager::kPreviewDebounceDefault);

    const LayoutState layout = manager_->layout();
    QCOMPARE(layout.mode, LayoutMode::All);
    QCOMPARE(layout.order[0], PanelId::Explorer);
    QCOMPARE(layout.order[1], PanelId::Preview);
    QCOMPARE(layout.order[2], PanelId::Source);
    QCOMPARE(layout.sizes.at(PanelId::Explorer), 20);
    QCOMPARE(layout.sizes.at(PanelId::Preview), 40);
}

// mvp-reader-3-layout AC-3: window geometry, maximized state and last folder persist.
void TestSettingsManager::roundTripsWindowAndSessionValues()
{
    const QByteArray geometry("geometry-bytes");
    manager_->setWindowGeometry(geometry);
    manager_->setWindowMaximized(true);
    manager_->setLastFolder(QStringLiteral("/tmp/notes"));
    manager_->sync();

    QCOMPARE(manager_->windowGeometry(), geometry);
    QCOMPARE(manager_->windowMaximized(), true);
    QCOMPARE(manager_->lastFolder(), QStringLiteral("/tmp/notes"));

    // A second manager over the same file sees the same values.
    SettingsManager other(*settings_);
    QCOMPARE(other.windowGeometry(), geometry);
    QCOMPARE(other.windowMaximized(), true);
    QCOMPARE(other.lastFolder(), QStringLiteral("/tmp/notes"));
}

// mvp-reader-3-layout AC-3: layout mode, order, per-panel sizes and the theme persist.
void TestSettingsManager::roundTripsLayoutAndTheme()
{
    LayoutState layout;
    layout.mode = LayoutMode::PreviewSource;
    layout.order = {PanelId::Preview, PanelId::Source, PanelId::Explorer};
    layout.sizes[PanelId::Explorer] = 320;
    layout.sizes[PanelId::Preview] = 540;
    layout.sizes[PanelId::Source] = 280;

    manager_->setLayout(layout);
    manager_->setThemePreference(ThemePreference::Dark);
    manager_->sync();

    QCOMPARE(settings_->value(QStringLiteral("layout/mode")).toString(),
             QStringLiteral("preview-source"));
    QCOMPARE(settings_->value(QStringLiteral("layout/order")).toStringList(),
             (QStringList{QStringLiteral("preview"), QStringLiteral("source"),
                          QStringLiteral("explorer")}));
    QCOMPARE(settings_->value(QStringLiteral("layout/sizes/explorer")).toInt(), 320);

    const LayoutState restored = manager_->layout();
    QCOMPARE(restored.mode, LayoutMode::PreviewSource);
    QCOMPARE(restored.order[0], PanelId::Preview);
    QCOMPARE(restored.order[1], PanelId::Source);
    QCOMPARE(restored.order[2], PanelId::Explorer);
    QCOMPARE(restored.sizes.at(PanelId::Explorer), 320);
    QCOMPARE(restored.sizes.at(PanelId::Preview), 540);
    QCOMPARE(restored.sizes.at(PanelId::Source), 280);
    QCOMPARE(manager_->themePreference(), ThemePreference::Dark);
}

// view-options AC-3: the Explorer choices of Preview only and Source only
// round-trip under layout/explorerWithPreview and layout/explorerWithSource.
void TestSettingsManager::roundTripsExplorerChoicesPerView()
{
    LayoutState layout = trimark::core::defaultLayout();
    layout.explorerWithPreview = true;
    layout.explorerWithSource = false;
    manager_->setLayout(layout);
    manager_->sync();

    QCOMPARE(settings_->value(QStringLiteral("layout/explorerWithPreview")).toBool(), true);
    QCOMPARE(settings_->value(QStringLiteral("layout/explorerWithSource")).toBool(), false);

    QSettings reread(settings_->fileName(), QSettings::IniFormat);
    SettingsManager other(reread);
    const LayoutState restored = other.layout();
    QCOMPARE(restored.explorerWithPreview, true);
    QCOMPARE(restored.explorerWithSource, false);

    layout.explorerWithPreview = false;
    layout.explorerWithSource = true;
    manager_->setLayout(layout);
    manager_->sync();

    QSettings rereadAgain(settings_->fileName(), QSettings::IniFormat);
    SettingsManager third(rereadAgain);
    const LayoutState restoredAgain = third.layout();
    QCOMPARE(restoredAgain.explorerWithPreview, false);
    QCOMPARE(restoredAgain.explorerWithSource, true);
}

// view-options AC-3: missing or invalid Explorer choices count as without
// Explorer.
void TestSettingsManager::missingOrInvalidExplorerChoicesAreFalse()
{
    const LayoutState defaults = manager_->layout();
    QCOMPARE(defaults.explorerWithPreview, false);
    QCOMPARE(defaults.explorerWithSource, false);

    settings_->setValue(QStringLiteral("layout/explorerWithPreview"), QStringLiteral("banana"));
    settings_->setValue(QStringLiteral("layout/explorerWithSource"), QStringLiteral("banana"));
    settings_->sync();

    const LayoutState invalid = manager_->layout();
    QCOMPARE(invalid.explorerWithPreview, false);
    QCOMPARE(invalid.explorerWithSource, false);
}

// mvp-reader-3-layout AC-3: an unknown mode, a broken order and out-of-range
// numbers fall back to the defaults.
void TestSettingsManager::invalidValuesFallBackToDefaults()
{
    settings_->setValue(QStringLiteral("layout/mode"), QStringLiteral("mosaic"));
    settings_->setValue(QStringLiteral("layout/order"),
                        QStringList{QStringLiteral("explorer"), QStringLiteral("explorer"),
                                    QStringLiteral("source")});
    settings_->setValue(QStringLiteral("appearance/theme"), QStringLiteral("neon"));
    settings_->setValue(QStringLiteral("editor/autosaveDelayMs"), 5);
    settings_->setValue(QStringLiteral("preview/debounceMs"), 5000);
    settings_->setValue(QStringLiteral("window/maximized"), QStringLiteral("maybe"));
    settings_->sync();

    const LayoutState layout = manager_->layout();
    QCOMPARE(layout.mode, LayoutMode::All);
    QCOMPARE(layout.order[0], PanelId::Explorer);
    QCOMPARE(layout.order[1], PanelId::Preview);
    QCOMPARE(layout.order[2], PanelId::Source);

    QCOMPARE(manager_->themePreference(), ThemePreference::System);
    QCOMPARE(manager_->autoSaveDelayMs(), SettingsManager::kAutoSaveDelayDefault);
    QCOMPARE(manager_->previewDebounceMs(), SettingsManager::kPreviewDebounceDefault);
    QCOMPARE(manager_->windowMaximized(), false);
}

// mvp-reader-3-layout AC-3: any invalid per-panel size resets all three sizes to
// the default layout; a mixed weight/pixel fallback would shrink one panel.
void TestSettingsManager::invalidLayoutSizesFallBackToTheWholeDefaultLayout()
{
    const LayoutState fallback = trimark::core::defaultLayout();
    const auto expectDefaultSizes = [this, &fallback]() {
        const LayoutState layout = manager_->layout();
        for (const PanelId panel : {PanelId::Explorer, PanelId::Preview, PanelId::Source}) {
            QCOMPARE(layout.sizes.at(panel), fallback.sizes.at(panel));
        }
    };

    manager_->setLayout(trimark::core::defaultLayout());
    settings_->setValue(QStringLiteral("layout/sizes/explorer"), 0);
    settings_->setValue(QStringLiteral("layout/sizes/preview"), 500);
    settings_->setValue(QStringLiteral("layout/sizes/source"), 400);
    settings_->sync();
    expectDefaultSizes();

    manager_->setLayout(trimark::core::defaultLayout());
    settings_->setValue(QStringLiteral("layout/sizes/explorer"), 300);
    settings_->setValue(QStringLiteral("layout/sizes/preview"), -9);
    settings_->setValue(QStringLiteral("layout/sizes/source"), 400);
    settings_->sync();
    expectDefaultSizes();

    manager_->setLayout(trimark::core::defaultLayout());
    settings_->setValue(QStringLiteral("layout/sizes/explorer"), 300);
    settings_->setValue(QStringLiteral("layout/sizes/preview"), 500);
    settings_->setValue(QStringLiteral("layout/sizes/source"), 999999999);
    settings_->sync();
    expectDefaultSizes();
}

// mvp-reader-3-layout AC-3: the injected constructor also records the settings
// version and never overwrites an existing one.
void TestSettingsManager::settingsVersionIsWrittenForInjectedSettings()
{
    QCOMPARE(settings_->value(QStringLiteral("settings/version")).toInt(), 1);

    settings_->setValue(QStringLiteral("settings/version"), 7);
    SettingsManager other(*settings_);
    QCOMPARE(settings_->value(QStringLiteral("settings/version")).toInt(), 7);
}

// mvp-reader-3-layout AC-7: setters keep the delay and debounce in their ranges.
void TestSettingsManager::settersClampToRanges()
{
    manager_->setAutoSaveDelayMs(1);
    QCOMPARE(manager_->autoSaveDelayMs(), SettingsManager::kAutoSaveDelayMin);
    manager_->setAutoSaveDelayMs(999999);
    QCOMPARE(manager_->autoSaveDelayMs(), SettingsManager::kAutoSaveDelayMax);

    manager_->setPreviewDebounceMs(10);
    QCOMPARE(manager_->previewDebounceMs(), SettingsManager::kPreviewDebounceMin);
    manager_->setPreviewDebounceMs(1000);
    QCOMPARE(manager_->previewDebounceMs(), SettingsManager::kPreviewDebounceMax);

    manager_->setPreviewFontSize(2);
    QCOMPARE(manager_->previewFontSize(), SettingsManager::kPreviewFontSizeMin);
    manager_->setPreviewFontSize(99);
    QCOMPARE(manager_->previewFontSize(), SettingsManager::kPreviewFontSizeMax);
}

// preview-polish AC-5: the preview font size round-trips under
// `preview/fontSizePx`, is clamped and persists across managers.
void TestSettingsManager::roundTripsPreviewTypographyAndFrontmatter()
{
    QCOMPARE(manager_->previewFontSize(), SettingsManager::kPreviewFontSizeDefault);
    QCOMPARE(manager_->frontmatterDisplay(), trimark::core::FrontmatterDisplay::Collapsed);

    manager_->setPreviewFontSize(18);
    manager_->setFrontmatterDisplay(trimark::core::FrontmatterDisplay::Hidden);
    manager_->sync();

    QCOMPARE(settings_->value(QStringLiteral("preview/fontSizePx")).toInt(), 18);
    QCOMPARE(settings_->value(QStringLiteral("preview/frontmatter")).toString(),
             QStringLiteral("hidden"));

    SettingsManager other(*settings_);
    QCOMPARE(other.previewFontSize(), 18);
    QCOMPARE(other.frontmatterDisplay(), trimark::core::FrontmatterDisplay::Hidden);

    // preview-polish AC-2: "Collapsed" is the documented default and persists.
    manager_->setFrontmatterDisplay(trimark::core::FrontmatterDisplay::Collapsed);
    manager_->sync();
    QCOMPARE(settings_->value(QStringLiteral("preview/frontmatter")).toString(),
             QStringLiteral("collapsed"));
    QCOMPARE(manager_->frontmatterDisplay(), trimark::core::FrontmatterDisplay::Collapsed);

    // Only new keys: the settings version stays 1.
    QCOMPARE(settings_->value(QStringLiteral("settings/version")).toInt(), 1);
}

// view-options AC-5: the full-width preview choice round-trips under
// preview/fullWidth and is restored by a new manager on the same file.
void TestSettingsManager::roundTripsPreviewFullWidth()
{
    QCOMPARE(manager_->previewFullWidth(), false);

    manager_->setPreviewFullWidth(true);
    manager_->sync();
    QCOMPARE(settings_->value(QStringLiteral("preview/fullWidth")).toBool(), true);

    QSettings reread(settings_->fileName(), QSettings::IniFormat);
    SettingsManager other(reread);
    QCOMPARE(other.previewFullWidth(), true);

    manager_->setPreviewFullWidth(false);
    manager_->sync();
    QCOMPARE(manager_->previewFullWidth(), false);
}

// view-options AC-5: a missing or invalid stored full-width value means off.
void TestSettingsManager::missingOrInvalidPreviewFullWidthIsFalse()
{
    QCOMPARE(manager_->previewFullWidth(), false);

    settings_->setValue(QStringLiteral("preview/fullWidth"), QStringLiteral("banana"));
    settings_->sync();
    QCOMPARE(manager_->previewFullWidth(), false);
}

// preview-polish AC-5: an out-of-range font size and an unknown front matter
// value fall back to the defaults.
void TestSettingsManager::invalidPreviewValuesFallBackToDefaults()
{
    settings_->setValue(QStringLiteral("preview/fontSizePx"), 99);
    settings_->setValue(QStringLiteral("preview/frontmatter"), QStringLiteral("expanded"));
    settings_->sync();
    QCOMPARE(manager_->previewFontSize(), SettingsManager::kPreviewFontSizeDefault);
    QCOMPARE(manager_->frontmatterDisplay(), trimark::core::FrontmatterDisplay::Collapsed);

    settings_->setValue(QStringLiteral("preview/fontSizePx"), QStringLiteral("large"));
    settings_->sync();
    QCOMPARE(manager_->previewFontSize(), SettingsManager::kPreviewFontSizeDefault);
}

// appearance AC-5: the editor font size round-trips under `editor/fontSizePt`,
// 0 means the platform default and only new keys were added.
void TestSettingsManager::roundTripsEditorFontSize()
{
    QCOMPARE(manager_->editorFontSize(), SettingsManager::kEditorFontSizeDefault);

    manager_->setEditorFontSize(17);
    manager_->sync();
    QCOMPARE(settings_->value(QStringLiteral("editor/fontSizePt")).toInt(), 17);

    SettingsManager other(*settings_);
    QCOMPARE(other.editorFontSize(), 17);

    // 0 removes the key again, so the platform's fixed-width font applies.
    manager_->setEditorFontSize(0);
    manager_->sync();
    QVERIFY(!settings_->contains(QStringLiteral("editor/fontSizePt")));
    QCOMPARE(manager_->editorFontSize(), SettingsManager::kEditorFontSizeDefault);
    QCOMPARE(settings_->value(QStringLiteral("settings/version")).toInt(), 1);
}

// appearance AC-5: a stored value outside 8-32 or not a number falls back to the
// platform default, while the setter clamps like the other typed settings.
void TestSettingsManager::invalidEditorFontSizeFallsBackToThePlatformDefault()
{
    for (const QVariant& stored : {QVariant(5), QVariant(99), QVariant(QStringLiteral("large"))}) {
        settings_->setValue(QStringLiteral("editor/fontSizePt"), stored);
        QCOMPARE(manager_->editorFontSize(), SettingsManager::kEditorFontSizeDefault);
    }

    manager_->setEditorFontSize(1);
    QCOMPARE(manager_->editorFontSize(), SettingsManager::kEditorFontSizeMin);
    manager_->setEditorFontSize(99);
    QCOMPARE(manager_->editorFontSize(), SettingsManager::kEditorFontSizeMax);
}

// document-outline AC-1: the Explorer tab round-trips under `explorer/tab`,
// defaults to Files and persists across managers.
void TestSettingsManager::roundTripsTheSidePanelTab()
{
    QCOMPARE(manager_->sidePanelTab(), trimark::core::SidePanelTab::Files);

    manager_->setSidePanelTab(trimark::core::SidePanelTab::Contents);
    manager_->sync();
    QCOMPARE(settings_->value(QStringLiteral("explorer/tab")).toString(),
             QStringLiteral("contents"));

    SettingsManager other(*settings_);
    QCOMPARE(other.sidePanelTab(), trimark::core::SidePanelTab::Contents);

    manager_->setSidePanelTab(trimark::core::SidePanelTab::Files);
    QCOMPARE(settings_->value(QStringLiteral("explorer/tab")).toString(),
             QStringLiteral("files"));
}

// document-outline AC-1: a missing or invalid stored value selects Files.
void TestSettingsManager::invalidSidePanelTabFallsBackToFiles()
{
    QCOMPARE(manager_->sidePanelTab(), trimark::core::SidePanelTab::Files);

    settings_->setValue(QStringLiteral("explorer/tab"), QStringLiteral("outline"));
    settings_->sync();
    QCOMPARE(manager_->sidePanelTab(), trimark::core::SidePanelTab::Files);

    settings_->setValue(QStringLiteral("explorer/tab"), 42);
    settings_->sync();
    QCOMPARE(manager_->sidePanelTab(), trimark::core::SidePanelTab::Files);
}

// custom-colours AC-9: the four colours persist under `colours/*`, an unset
// colour removes its key, and only new keys were added.
void TestSettingsManager::roundTripsCustomColours()
{
    QVERIFY(manager_->customColours(ColourTarget::Preview).isEmpty());
    QVERIFY(manager_->customColours(ColourTarget::Editor).isEmpty());

    CustomColours preview;
    preview.background = QColor(0x00, 0x00, 0x00);
    preview.text = QColor(0x00, 0xff, 0x00);
    CustomColours editor;
    editor.text = QColor(0xab, 0xcd, 0xef);
    manager_->setCustomColours(ColourTarget::Preview, preview);
    manager_->setCustomColours(ColourTarget::Editor, editor);
    manager_->sync();

    QCOMPARE(settings_->value(QStringLiteral("colours/previewBackground")).toString(),
             QStringLiteral("#000000"));
    QCOMPARE(settings_->value(QStringLiteral("colours/previewText")).toString(),
             QStringLiteral("#00ff00"));
    QCOMPARE(settings_->value(QStringLiteral("colours/editorText")).toString(),
             QStringLiteral("#abcdef"));
    QVERIFY(!settings_->contains(QStringLiteral("colours/editorBackground")));

    SettingsManager other(*settings_);
    QVERIFY(other.customColours(ColourTarget::Preview) == preview);
    const CustomColours restoredEditor = other.customColours(ColourTarget::Editor);
    QVERIFY(!restoredEditor.background.has_value());
    QVERIFY(restoredEditor.text.has_value());
    QCOMPARE(restoredEditor.text->name(QColor::HexRgb), QStringLiteral("#abcdef"));
    QCOMPARE(settings_->value(QStringLiteral("settings/version")).toInt(), 1);
}

// custom-colours AC-9: a stored value that is not an opaque `#RRGGBB` is
// ignored and the panel falls back to its default.
void TestSettingsManager::invalidStoredCustomColoursCountAsUnset()
{
    settings_->setValue(QStringLiteral("colours/previewBackground"),
                        QStringLiteral("red;} body{display:none"));
    settings_->setValue(QStringLiteral("colours/previewText"), QStringLiteral("#12345"));
    settings_->setValue(QStringLiteral("colours/editorBackground"), QStringLiteral("#ggg000"));
    settings_->setValue(QStringLiteral("colours/editorText"), QStringLiteral("#1234567"));
    QVERIFY(manager_->customColours(ColourTarget::Preview).isEmpty());
    QVERIFY(manager_->customColours(ColourTarget::Editor).isEmpty());

    settings_->setValue(QStringLiteral("colours/editorText"), QStringLiteral("red"));
    QVERIFY(manager_->customColours(ColourTarget::Editor).isEmpty());

    settings_->setValue(QStringLiteral("colours/previewBackground"), 42);
    QVERIFY(!manager_->customColours(ColourTarget::Preview).background.has_value());

    settings_->setValue(QStringLiteral("colours/previewBackground"), QStringLiteral("#0A0B0C"));
    QCOMPARE(manager_->customColours(ColourTarget::Preview).background->name(QColor::HexRgb),
             QStringLiteral("#0a0b0c"));
}

// custom-colours AC-7: resetting one target removes both of its keys and leaves
// the other panel's colours untouched.
void TestSettingsManager::resetRemovesBothKeysOfOneTargetOnly()
{
    CustomColours preview;
    preview.background = QColor(0x00, 0x00, 0x00);
    preview.text = QColor(0x00, 0xff, 0x00);
    CustomColours editor;
    editor.background = QColor(0xff, 0xff, 0xff);
    editor.text = QColor(0x00, 0x00, 0x00);
    manager_->setCustomColours(ColourTarget::Preview, preview);
    manager_->setCustomColours(ColourTarget::Editor, editor);

    manager_->setCustomColours(ColourTarget::Preview, CustomColours{});
    QVERIFY(!settings_->contains(QStringLiteral("colours/previewBackground")));
    QVERIFY(!settings_->contains(QStringLiteral("colours/previewText")));
    QVERIFY(settings_->contains(QStringLiteral("colours/editorBackground")));
    QVERIFY(settings_->contains(QStringLiteral("colours/editorText")));
    QVERIFY(manager_->customColours(ColourTarget::Preview).isEmpty());
    QVERIFY(manager_->customColours(ColourTarget::Editor) == editor);
}

// update-check AC-2: the preference (default on), the attempt time and the
// newest version seen survive a restart.
void TestSettingsManager::roundTripsTheUpdateCheckValues()
{
    QCOMPARE(manager_->checkForUpdates(), true);
    QVERIFY(!manager_->lastUpdateCheck().isValid());
    QVERIFY(manager_->latestKnownVersion().isNull());

    const QDateTime time =
        QDateTime::fromString(QStringLiteral("2026-12-12T10:30:00Z"), Qt::ISODate);
    manager_->setCheckForUpdates(false);
    manager_->setLastUpdateCheck(time);
    manager_->setLatestKnownVersion(QVersionNumber(0, 5, 0));
    manager_->sync();

    QSettings reread(settings_->fileName(), QSettings::IniFormat);
    SettingsManager other(reread);
    QCOMPARE(other.checkForUpdates(), false);
    QCOMPARE(other.lastUpdateCheck(), time);
    QCOMPARE(other.latestKnownVersion(), QVersionNumber(0, 5, 0));

    manager_->setLastUpdateCheck(QDateTime());
    manager_->setLatestKnownVersion(QVersionNumber());
    QVERIFY(!manager_->lastUpdateCheck().isValid());
    QVERIFY(manager_->latestKnownVersion().isNull());
}

// update-check AC-2: unreadable stored values count as unset.
void TestSettingsManager::invalidUpdateCheckValuesFallBack()
{
    settings_->setValue(QStringLiteral("updates/checkAtStart"), QStringLiteral("maybe"));
    settings_->setValue(QStringLiteral("updates/lastCheck"), QStringLiteral("yesterday"));
    settings_->setValue(QStringLiteral("updates/latestVersion"), QStringLiteral("0.5.0-rc1"));
    settings_->sync();
    QCOMPARE(manager_->checkForUpdates(), true);
    QVERIFY(!manager_->lastUpdateCheck().isValid());
    QVERIFY(manager_->latestKnownVersion().isNull());
}

QTEST_MAIN(TestSettingsManager)
#include "tst_settingsmanager.moc"
