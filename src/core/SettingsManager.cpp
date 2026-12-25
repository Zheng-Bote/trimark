/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SettingsManager.cpp
 * @brief Implementation of the typed, validated settings access.
 */
#include "core/SettingsManager.hpp"

#include "core/UpdateInfo.hpp"

#include <QMetaType>
#include <QSettings>
#include <QVariant>

#include <algorithm>

namespace trimark::core {

namespace {

constexpr auto kWindowGeometryKey = "window/geometry";
constexpr auto kWindowMaximizedKey = "window/maximized";
constexpr auto kLayoutModeKey = "layout/mode";
constexpr auto kLayoutOrderKey = "layout/order";
constexpr auto kLayoutSizesPrefix = "layout/sizes/";
constexpr auto kExplorerWithPreviewKey = "layout/explorerWithPreview";
constexpr auto kExplorerWithSourceKey = "layout/explorerWithSource";
constexpr auto kLastFolderKey = "session/lastFolder";
constexpr auto kThemeKey = "appearance/theme";
constexpr auto kAutoSaveDelayKey = "editor/autosaveDelayMs";
constexpr auto kPreviewDebounceKey = "preview/debounceMs";
constexpr auto kPreviewFontSizeKey = "preview/fontSizePx";
constexpr auto kEditorFontSizeKey = "editor/fontSizePt";
constexpr auto kFrontmatterKey = "preview/frontmatter";
constexpr auto kPreviewFullWidthKey = "preview/fullWidth";
constexpr auto kSidePanelTabKey = "explorer/tab";
constexpr auto kPreviewColoursPrefix = "colours/preview";
constexpr auto kEditorColoursPrefix = "colours/editor";
constexpr auto kColoursBackgroundSuffix = "Background";
constexpr auto kColoursTextSuffix = "Text";
constexpr auto kCheckForUpdatesKey = "updates/checkAtStart";
constexpr auto kLastUpdateCheckKey = "updates/lastCheck";
constexpr auto kLatestVersionKey = "updates/latestVersion";
constexpr auto kSettingsVersionKey = "settings/version";

constexpr int kSettingsVersion = 1;
/** @brief Upper bound that rejects typos such as a wrong unit in a stored size. */
constexpr int kMaxPanelSize = 100000;

[[nodiscard]] QString themePreferenceToString(ThemePreference preference)
{
    switch (preference) {
    case ThemePreference::System:
        return QStringLiteral("system");
    case ThemePreference::Light:
        return QStringLiteral("light");
    case ThemePreference::Dark:
        return QStringLiteral("dark");
    }
    return QStringLiteral("system");
}

[[nodiscard]] ThemePreference themePreferenceFromString(const QString& name)
{
    if (name == QStringLiteral("light")) {
        return ThemePreference::Light;
    }
    if (name == QStringLiteral("dark")) {
        return ThemePreference::Dark;
    }
    return ThemePreference::System;
}

[[nodiscard]] QString frontmatterDisplayToString(FrontmatterDisplay display)
{
    switch (display) {
    case FrontmatterDisplay::Collapsed:
        return QStringLiteral("collapsed");
    case FrontmatterDisplay::Hidden:
        return QStringLiteral("hidden");
    }
    return QStringLiteral("collapsed");
}

[[nodiscard]] FrontmatterDisplay frontmatterDisplayFromString(const QString& name)
{
    if (name == QStringLiteral("hidden")) {
        return FrontmatterDisplay::Hidden;
    }
    return FrontmatterDisplay::Collapsed;
}

[[nodiscard]] QString sidePanelTabToString(SidePanelTab tab)
{
    switch (tab) {
    case SidePanelTab::Files:
        return QStringLiteral("files");
    case SidePanelTab::Contents:
        return QStringLiteral("contents");
    }
    return QStringLiteral("files");
}

[[nodiscard]] SidePanelTab sidePanelTabFromString(const QString& name)
{
    if (name == QStringLiteral("contents")) {
        return SidePanelTab::Contents;
    }
    return SidePanelTab::Files;
}

[[nodiscard]] QString colourKeyPrefix(ColourTarget target)
{
    return QString::fromLatin1(target == ColourTarget::Preview ? kPreviewColoursPrefix
                                                               : kEditorColoursPrefix);
}

void writeColours(QSettings& settings, const QString& key, const std::optional<QColor>& colour)
{
    if (colour.has_value()) {
        settings.setValue(key, toHex(*colour));
    } else {
        settings.remove(key);
    }
}

[[nodiscard]] bool readBool(const QSettings& settings, const char* key, bool fallback)
{
    const QVariant value = settings.value(QString::fromLatin1(key));
    if (value.typeId() == QMetaType::Bool) {
        return value.toBool();
    }
    const QString text = value.toString().trimmed();
    if (text.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0
        || text.compare(QStringLiteral("1"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (text.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0
        || text.compare(QStringLiteral("0"), Qt::CaseInsensitive) == 0) {
        return false;
    }
    return fallback;
}

[[nodiscard]] int readInRange(const QSettings& settings,
                              const char* key,
                              int minimum,
                              int maximum,
                              int fallback)
{
    bool ok = false;
    const int value = settings.value(QString::fromLatin1(key)).toInt(&ok);
    if (!ok || value < minimum || value > maximum) {
        return fallback;
    }
    return value;
}

} // namespace

SettingsManager::SettingsManager()
    : owned_(std::make_unique<QSettings>())
    , settings_(owned_.get())
{
    ensureSettingsVersion();
}

SettingsManager::SettingsManager(QSettings& settings)
    : settings_(&settings)
{
    ensureSettingsVersion();
}

SettingsManager::~SettingsManager() = default;

void SettingsManager::ensureSettingsVersion()
{
    if (!settings_->contains(QString::fromLatin1(kSettingsVersionKey))) {
        settings_->setValue(QString::fromLatin1(kSettingsVersionKey), kSettingsVersion);
    }
}

QSettings& SettingsManager::settings() const noexcept
{
    return *settings_;
}

QByteArray SettingsManager::windowGeometry() const
{
    return settings_->value(QString::fromLatin1(kWindowGeometryKey)).toByteArray();
}

void SettingsManager::setWindowGeometry(const QByteArray& geometry)
{
    settings_->setValue(QString::fromLatin1(kWindowGeometryKey), geometry);
}

bool SettingsManager::windowMaximized() const
{
    return readBool(*settings_, kWindowMaximizedKey, false);
}

void SettingsManager::setWindowMaximized(bool maximized)
{
    settings_->setValue(QString::fromLatin1(kWindowMaximizedKey), maximized);
}

LayoutState SettingsManager::layout() const
{
    LayoutState state = defaultLayout();

    const std::optional<LayoutMode> mode =
        layoutModeFromString(settings_->value(QString::fromLatin1(kLayoutModeKey)).toString());
    if (mode.has_value()) {
        state.mode = *mode;
    }

    const std::optional<std::array<PanelId, 3>> order =
        orderFromStrings(settings_->value(QString::fromLatin1(kLayoutOrderKey)).toStringList());
    if (order.has_value()) {
        state.order = *order;
    }

    state.explorerWithPreview = readBool(*settings_, kExplorerWithPreviewKey, false);
    state.explorerWithSource = readBool(*settings_, kExplorerWithSourceKey, false);

    for (const PanelId panel : {PanelId::Explorer, PanelId::Preview, PanelId::Source}) {
        const QString key =
            QString::fromLatin1(kLayoutSizesPrefix) + panelIdToString(panel);
        bool ok = false;
        const int size = settings_->value(key).toInt(&ok);
        if (!ok || size <= 0 || size > kMaxPanelSize) {
            // The three sizes are one relative weighting; mixing a default
            // weight with pixel widths would shrink or blow up a single panel.
            state.sizes = defaultLayout().sizes;
            break;
        }
        state.sizes[panel] = size;
    }
    return state;
}

void SettingsManager::setLayout(const LayoutState& state)
{
    settings_->setValue(QString::fromLatin1(kLayoutModeKey), layoutModeToString(state.mode));
    settings_->setValue(QString::fromLatin1(kLayoutOrderKey), orderToStrings(state.order));
    settings_->setValue(QString::fromLatin1(kExplorerWithPreviewKey), state.explorerWithPreview);
    settings_->setValue(QString::fromLatin1(kExplorerWithSourceKey), state.explorerWithSource);
    for (const PanelId panel : {PanelId::Explorer, PanelId::Preview, PanelId::Source}) {
        const auto found = state.sizes.find(panel);
        const int size = found == state.sizes.end() ? defaultPanelSize(panel) : found->second;
        settings_->setValue(QString::fromLatin1(kLayoutSizesPrefix) + panelIdToString(panel),
                            size);
    }
}

QString SettingsManager::lastFolder() const
{
    return settings_->value(QString::fromLatin1(kLastFolderKey)).toString();
}

void SettingsManager::setLastFolder(const QString& path)
{
    settings_->setValue(QString::fromLatin1(kLastFolderKey), path);
}

ThemePreference SettingsManager::themePreference() const
{
    return themePreferenceFromString(
        settings_->value(QString::fromLatin1(kThemeKey)).toString());
}

void SettingsManager::setThemePreference(ThemePreference preference)
{
    settings_->setValue(QString::fromLatin1(kThemeKey), themePreferenceToString(preference));
}

int SettingsManager::autoSaveDelayMs() const
{
    return readInRange(*settings_, kAutoSaveDelayKey, kAutoSaveDelayMin, kAutoSaveDelayMax,
                       kAutoSaveDelayDefault);
}

void SettingsManager::setAutoSaveDelayMs(int milliseconds)
{
    settings_->setValue(QString::fromLatin1(kAutoSaveDelayKey),
                        std::clamp(milliseconds, kAutoSaveDelayMin, kAutoSaveDelayMax));
}

int SettingsManager::previewDebounceMs() const
{
    return readInRange(*settings_, kPreviewDebounceKey, kPreviewDebounceMin,
                       kPreviewDebounceMax, kPreviewDebounceDefault);
}

void SettingsManager::setPreviewDebounceMs(int milliseconds)
{
    settings_->setValue(QString::fromLatin1(kPreviewDebounceKey),
                        std::clamp(milliseconds, kPreviewDebounceMin, kPreviewDebounceMax));
}

int SettingsManager::previewFontSize() const
{
    return readInRange(*settings_, kPreviewFontSizeKey, kPreviewFontSizeMin, kPreviewFontSizeMax,
                       kPreviewFontSizeDefault);
}

void SettingsManager::setPreviewFontSize(int pixels)
{
    settings_->setValue(QString::fromLatin1(kPreviewFontSizeKey),
                        std::clamp(pixels, kPreviewFontSizeMin, kPreviewFontSizeMax));
}

int SettingsManager::editorFontSize() const
{
    return readInRange(*settings_, kEditorFontSizeKey, kEditorFontSizeMin, kEditorFontSizeMax,
                       kEditorFontSizeDefault);
}

void SettingsManager::setEditorFontSize(int points)
{
    if (points <= kEditorFontSizeDefault) {
        // No explicit size follows the platform's fixed-width font again.
        settings_->remove(QString::fromLatin1(kEditorFontSizeKey));
        return;
    }
    settings_->setValue(QString::fromLatin1(kEditorFontSizeKey),
                        std::clamp(points, kEditorFontSizeMin, kEditorFontSizeMax));
}

FrontmatterDisplay SettingsManager::frontmatterDisplay() const
{
    return frontmatterDisplayFromString(
        settings_->value(QString::fromLatin1(kFrontmatterKey)).toString());
}

void SettingsManager::setFrontmatterDisplay(FrontmatterDisplay display)
{
    settings_->setValue(QString::fromLatin1(kFrontmatterKey), frontmatterDisplayToString(display));
}

bool SettingsManager::previewFullWidth() const
{
    return readBool(*settings_, kPreviewFullWidthKey, false);
}

void SettingsManager::setPreviewFullWidth(bool enabled)
{
    settings_->setValue(QString::fromLatin1(kPreviewFullWidthKey), enabled);
}

SidePanelTab SettingsManager::sidePanelTab() const
{
    return sidePanelTabFromString(
        settings_->value(QString::fromLatin1(kSidePanelTabKey)).toString());
}

void SettingsManager::setSidePanelTab(SidePanelTab tab)
{
    settings_->setValue(QString::fromLatin1(kSidePanelTabKey), sidePanelTabToString(tab));
}

bool SettingsManager::checkForUpdates() const
{
    return readBool(*settings_, kCheckForUpdatesKey, true);
}

void SettingsManager::setCheckForUpdates(bool enabled)
{
    settings_->setValue(QString::fromLatin1(kCheckForUpdatesKey), enabled);
}

QDateTime SettingsManager::lastUpdateCheck() const
{
    const QString text = settings_->value(QString::fromLatin1(kLastUpdateCheckKey)).toString();
    QDateTime time = QDateTime::fromString(text, Qt::ISODate);
    return time.isValid() ? time.toUTC() : QDateTime();
}

void SettingsManager::setLastUpdateCheck(const QDateTime& time)
{
    if (!time.isValid()) {
        settings_->remove(QString::fromLatin1(kLastUpdateCheckKey));
        return;
    }
    settings_->setValue(QString::fromLatin1(kLastUpdateCheckKey),
                        time.toUTC().toString(Qt::ISODate));
}

QVersionNumber SettingsManager::latestKnownVersion() const
{
    const std::optional<QVersionNumber> version = parseReleaseVersion(
        settings_->value(QString::fromLatin1(kLatestVersionKey)).toString());
    return version.value_or(QVersionNumber());
}

void SettingsManager::setLatestKnownVersion(const QVersionNumber& version)
{
    if (version.isNull()) {
        settings_->remove(QString::fromLatin1(kLatestVersionKey));
        return;
    }
    settings_->setValue(QString::fromLatin1(kLatestVersionKey), version.toString());
}

CustomColours SettingsManager::customColours(ColourTarget target) const
{
    const QString prefix = colourKeyPrefix(target);
    CustomColours colours;
    colours.background =
        parseHexColour(settings_->value(prefix + QString::fromLatin1(kColoursBackgroundSuffix))
                           .toString());
    colours.text =
        parseHexColour(settings_->value(prefix + QString::fromLatin1(kColoursTextSuffix)).toString());
    return colours;
}

void SettingsManager::setCustomColours(ColourTarget target, const CustomColours& colours)
{
    const QString prefix = colourKeyPrefix(target);
    writeColours(*settings_, prefix + QString::fromLatin1(kColoursBackgroundSuffix),
                 colours.background);
    writeColours(*settings_, prefix + QString::fromLatin1(kColoursTextSuffix), colours.text);
}

void SettingsManager::sync()
{
    settings_->sync();
}

} // namespace trimark::core
