/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreferencesDialog.cpp
 * @brief Implementation of the preferences dialog.
 */
#include "ui/PreferencesDialog.hpp"

#include "core/SettingsManager.hpp"

#include <QColorDialog>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include <optional>

namespace trimark::ui {

namespace {

constexpr std::array<core::PanelId, 3> kPanels{core::PanelId::Explorer, core::PanelId::Preview,
                                               core::PanelId::Source};

[[nodiscard]] QString panelLabel(core::PanelId panel)
{
    switch (panel) {
    case core::PanelId::Explorer:
        return QObject::tr("Explorer");
    case core::PanelId::Preview:
        return QObject::tr("Preview");
    case core::PanelId::Source:
        return QObject::tr("Source");
    }
    return {};
}

} // namespace

PreferencesDialog::PreferencesDialog(core::LayoutState layout, core::ThemePreference theme,
                                     int autoSaveDelayMs, int previewDebounceMs,
                                     int previewFontSize,
                                     core::FrontmatterDisplay frontmatterDisplay,
                                     int editorFontSize, QWidget* parent)
    : QDialog(parent)
{
    createUi(theme);
    writeOrderToCombos(core::isValidOrder(layout.order) ? layout.order
                                                        : core::defaultLayout().order);
    setAutoSaveDelayMs(autoSaveDelayMs);
    setPreviewDebounceMs(previewDebounceMs);
    setPreviewFontSize(previewFontSize);
    setFrontmatterDisplay(frontmatterDisplay);
    setEditorFontSize(editorFontSize);
}

PreferencesDialog::~PreferencesDialog() = default;

void PreferencesDialog::createUi(core::ThemePreference theme)
{
    setWindowTitle(tr("Preferences"));
    auto* form = new QFormLayout(this);

    auto* orderRow = new QHBoxLayout();
    for (std::size_t i = 0; i < orderCombos_.size(); ++i) {
        auto* combo = new QComboBox(this);
        combo->setObjectName(QStringLiteral("orderCombo%1").arg(i + 1));
        for (const core::PanelId panel : kPanels) {
            combo->addItem(panelLabel(panel), core::panelIdToString(panel));
        }
        orderCombos_[i] = combo;
        orderRow->addWidget(combo);
        connect(combo, &QComboBox::currentIndexChanged, this,
                [this, index = static_cast<int>(i)] { handleOrderChanged(index); });
    }
    form->addRow(tr("Panel order:"), orderRow);

    themeCombo_ = new QComboBox(this);
    themeCombo_->setObjectName(QStringLiteral("themeCombo"));
    themeCombo_->addItem(tr("System"), static_cast<int>(core::ThemePreference::System));
    themeCombo_->addItem(tr("Light"), static_cast<int>(core::ThemePreference::Light));
    themeCombo_->addItem(tr("Dark"), static_cast<int>(core::ThemePreference::Dark));
    form->addRow(tr("Theme:"), themeCombo_);
    setThemePreference(theme);
    connect(themeCombo_, &QComboBox::currentIndexChanged, this,
            [this] { Q_EMIT themePreferenceChanged(themePreference()); });

    autoSaveSpin_ = new QSpinBox(this);
    autoSaveSpin_->setObjectName(QStringLiteral("autoSaveDelaySpin"));
    autoSaveSpin_->setRange(core::SettingsManager::kAutoSaveDelayMin,
                            core::SettingsManager::kAutoSaveDelayMax);
    autoSaveSpin_->setSingleStep(100);
    autoSaveSpin_->setSuffix(tr(" ms"));
    form->addRow(tr("Auto-save delay:"), autoSaveSpin_);
    connect(autoSaveSpin_, &QSpinBox::valueChanged, this,
            [this](int value) { Q_EMIT autoSaveDelayChanged(value); });

    debounceSpin_ = new QSpinBox(this);
    debounceSpin_->setObjectName(QStringLiteral("previewDebounceSpin"));
    debounceSpin_->setRange(core::SettingsManager::kPreviewDebounceMin,
                            core::SettingsManager::kPreviewDebounceMax);
    debounceSpin_->setSingleStep(10);
    debounceSpin_->setSuffix(tr(" ms"));
    form->addRow(tr("Preview debounce:"), debounceSpin_);
    connect(debounceSpin_, &QSpinBox::valueChanged, this,
            [this](int value) { Q_EMIT previewDebounceChanged(value); });

    auto* previewGroup = new QGroupBox(tr("Preview"), this);
    auto* previewForm = new QFormLayout(previewGroup);

    fontSizeSpin_ = new QSpinBox(previewGroup);
    fontSizeSpin_->setObjectName(QStringLiteral("previewFontSizeSpin"));
    fontSizeSpin_->setRange(core::SettingsManager::kPreviewFontSizeMin,
                            core::SettingsManager::kPreviewFontSizeMax);
    fontSizeSpin_->setSingleStep(1);
    fontSizeSpin_->setSuffix(tr(" px"));
    previewForm->addRow(tr("Font size:"), fontSizeSpin_);
    connect(fontSizeSpin_, &QSpinBox::valueChanged, this,
            [this](int value) { Q_EMIT previewFontSizeChanged(value); });

    frontmatterCombo_ = new QComboBox(previewGroup);
    frontmatterCombo_->setObjectName(QStringLiteral("frontmatterCombo"));
    frontmatterCombo_->addItem(tr("Collapsed"),
                               static_cast<int>(core::FrontmatterDisplay::Collapsed));
    frontmatterCombo_->addItem(tr("Hidden"),
                               static_cast<int>(core::FrontmatterDisplay::Hidden));
    previewForm->addRow(tr("Front matter:"), frontmatterCombo_);
    connect(frontmatterCombo_, &QComboBox::currentIndexChanged, this,
            [this] { Q_EMIT frontmatterDisplayChanged(frontmatterDisplay()); });

    form->addRow(previewGroup);

    auto* editorGroup = new QGroupBox(tr("Source editor"), this);
    editorGroup->setObjectName(QStringLiteral("sourceEditorGroup"));
    auto* editorForm = new QFormLayout(editorGroup);

    editorFontSizeSpin_ = new QSpinBox(editorGroup);
    editorFontSizeSpin_->setObjectName(QStringLiteral("editorFontSizeSpin"));
    editorFontSizeSpin_->setRange(core::SettingsManager::kEditorFontSizeMin,
                                  core::SettingsManager::kEditorFontSizeMax);
    editorFontSizeSpin_->setSingleStep(1);
    editorFontSizeSpin_->setSuffix(tr(" pt"));
    editorForm->addRow(tr("Font size:"), editorFontSizeSpin_);
    connect(editorFontSizeSpin_, &QSpinBox::valueChanged, this,
            [this](int value) { Q_EMIT editorFontSizeChanged(value); });

    form->addRow(editorGroup);

    auto* coloursGroup = new QGroupBox(tr("Colours"), this);
    coloursGroup->setObjectName(QStringLiteral("coloursGroup"));
    auto* coloursLayout = new QVBoxLayout(coloursGroup);
    createColourGroup(core::ColourTarget::Preview, coloursGroup, coloursLayout);
    createColourGroup(core::ColourTarget::Editor, coloursGroup, coloursLayout);
    form->addRow(coloursGroup);

    auto* updatesGroup = new QGroupBox(tr("Updates"), this);
    updatesGroup->setObjectName(QStringLiteral("updatesGroup"));
    auto* updatesLayout = new QVBoxLayout(updatesGroup);
    checkForUpdatesCheck_ = new QCheckBox(tr("Check for updates at start"), updatesGroup);
    checkForUpdatesCheck_->setObjectName(QStringLiteral("checkForUpdatesCheck"));
    checkForUpdatesCheck_->setChecked(true);
    checkForUpdatesCheck_->setToolTip(
        tr("Asks GitHub at most once a day whether a newer TriMark release exists."));
    updatesLayout->addWidget(checkForUpdatesCheck_);
    connect(checkForUpdatesCheck_, &QCheckBox::toggled, this,
            [this](bool checked) { Q_EMIT checkForUpdatesChanged(checked); });
    form->addRow(updatesGroup);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    form->addRow(buttons);
}

std::array<core::PanelId, 3> PreferencesDialog::panelOrder() const
{
    std::array<core::PanelId, 3> order{};
    for (std::size_t i = 0; i < order.size(); ++i) {
        const std::optional<core::PanelId> panel =
            core::panelIdFromString(orderCombos_[i]->currentData().toString());
        if (!panel.has_value()) {
            return core::defaultLayout().order;
        }
        order[i] = *panel;
    }
    return core::isValidOrder(order) ? order : core::defaultLayout().order;
}

void PreferencesDialog::setPanelOrder(const std::array<core::PanelId, 3>& order)
{
    writeOrderToCombos(core::isValidOrder(order) ? order : core::defaultLayout().order);
}

void PreferencesDialog::writeOrderToCombos(const std::array<core::PanelId, 3>& order)
{
    const QSignalBlocker blocker1(orderCombos_[0]);
    const QSignalBlocker blocker2(orderCombos_[1]);
    const QSignalBlocker blocker3(orderCombos_[2]);
    for (std::size_t i = 0; i < order.size(); ++i) {
        orderNames_[i] = core::panelIdToString(order[i]);
        orderCombos_[i]->setCurrentIndex(orderCombos_[i]->findData(orderNames_[i]));
    }
}

void PreferencesDialog::handleOrderChanged(int comboIndex)
{
    if (updating_ || comboIndex < 0 || comboIndex >= static_cast<int>(orderCombos_.size())) {
        return;
    }

    const std::size_t changed = static_cast<std::size_t>(comboIndex);
    const QString newName = orderCombos_[changed]->currentData().toString();
    const QString oldName = orderNames_[changed];
    if (newName.isEmpty() || newName == oldName) {
        return;
    }

    // Keep the order a permutation: the combo that showed the new panel takes
    // the previous one.
    updating_ = true;
    for (std::size_t other = 0; other < orderNames_.size(); ++other) {
        if (other != changed && orderNames_[other] == newName) {
            orderNames_[other] = oldName;
            const QSignalBlocker blocker(orderCombos_[other]);
            orderCombos_[other]->setCurrentIndex(orderCombos_[other]->findData(oldName));
        }
    }
    orderNames_[changed] = newName;
    updating_ = false;

    notifyOrderChanged();
}

void PreferencesDialog::notifyOrderChanged()
{
    Q_EMIT panelOrderChanged(QStringList{orderNames_[0], orderNames_[1], orderNames_[2]});
}

core::ThemePreference PreferencesDialog::themePreference() const
{
    const int index = themeCombo_->currentIndex();
    if (index < 0) {
        return core::ThemePreference::System;
    }
    return static_cast<core::ThemePreference>(themeCombo_->itemData(index).toInt());
}

void PreferencesDialog::setThemePreference(core::ThemePreference preference)
{
    const QSignalBlocker blocker(themeCombo_);
    const int index = themeCombo_->findData(static_cast<int>(preference));
    themeCombo_->setCurrentIndex(index >= 0 ? index : 0);
}

int PreferencesDialog::autoSaveDelayMs() const
{
    return autoSaveSpin_->value();
}

void PreferencesDialog::setAutoSaveDelayMs(int milliseconds)
{
    const QSignalBlocker blocker(autoSaveSpin_);
    autoSaveSpin_->setValue(milliseconds);
}

int PreferencesDialog::previewDebounceMs() const
{
    return debounceSpin_->value();
}

void PreferencesDialog::setPreviewDebounceMs(int milliseconds)
{
    const QSignalBlocker blocker(debounceSpin_);
    debounceSpin_->setValue(milliseconds);
}

int PreferencesDialog::previewFontSize() const
{
    return fontSizeSpin_->value();
}

void PreferencesDialog::setPreviewFontSize(int pixels)
{
    const QSignalBlocker blocker(fontSizeSpin_);
    fontSizeSpin_->setValue(pixels);
}

core::FrontmatterDisplay PreferencesDialog::frontmatterDisplay() const
{
    const int index = frontmatterCombo_->currentIndex();
    if (index < 0) {
        return core::FrontmatterDisplay::Collapsed;
    }
    return static_cast<core::FrontmatterDisplay>(frontmatterCombo_->itemData(index).toInt());
}

void PreferencesDialog::setFrontmatterDisplay(core::FrontmatterDisplay display)
{
    const QSignalBlocker blocker(frontmatterCombo_);
    const int index = frontmatterCombo_->findData(static_cast<int>(display));
    frontmatterCombo_->setCurrentIndex(index >= 0 ? index : 0);
}

int PreferencesDialog::editorFontSize() const
{
    return editorFontSizeSpin_->value();
}

void PreferencesDialog::setEditorFontSize(int points)
{
    const QSignalBlocker blocker(editorFontSizeSpin_);
    editorFontSizeSpin_->setValue(points);
}

std::size_t PreferencesDialog::groupIndex(core::ColourTarget target)
{
    return target == core::ColourTarget::Preview ? 0 : 1;
}

QString PreferencesDialog::groupTitle(core::ColourTarget target)
{
    return target == core::ColourTarget::Preview ? tr("Preview") : tr("Source editor");
}

void PreferencesDialog::createColourGroup(core::ColourTarget target, QGroupBox* parent,
                                          QVBoxLayout* layout)
{
    const bool preview = target == core::ColourTarget::Preview;
    ColourGroup& group = colourGroups_[groupIndex(target)];

    auto* box = new QGroupBox(groupTitle(target), parent);
    box->setObjectName(preview ? QStringLiteral("previewColoursGroup")
                               : QStringLiteral("editorColoursGroup"));
    auto* form = new QFormLayout(box);

    group.backgroundButton = new QPushButton(box);
    group.backgroundButton->setObjectName(
        preview ? QStringLiteral("previewBackgroundButton")
                : QStringLiteral("editorBackgroundButton"));
    form->addRow(tr("Background:"), group.backgroundButton);

    group.textButton = new QPushButton(box);
    group.textButton->setObjectName(preview ? QStringLiteral("previewTextButton")
                                            : QStringLiteral("editorTextButton"));
    form->addRow(tr("Text:"), group.textButton);

    group.resetButton = new QPushButton(tr("Reset"), box);
    group.resetButton->setObjectName(
        preview ? QStringLiteral("previewResetButton") : QStringLiteral("editorResetButton"));
    form->addRow(QString(), group.resetButton);

    group.hint = new QLabel(tr("Text and background are hard to read (contrast below 4.5:1)."),
                            box);
    group.hint->setObjectName(preview ? QStringLiteral("previewContrastHint")
                                      : QStringLiteral("editorContrastHint"));
    group.hint->setWordWrap(true);
    group.hint->setVisible(false);
    form->addRow(group.hint);

    layout->addWidget(box);

    connect(group.backgroundButton, &QPushButton::clicked, this,
            [this, target] { chooseColour(target, true); });
    connect(group.textButton, &QPushButton::clicked, this,
            [this, target] { chooseColour(target, false); });
    connect(group.resetButton, &QPushButton::clicked, this, [this, target] {
        setCustomColours(target, core::CustomColours{});
        Q_EMIT customColoursChanged(target, core::CustomColours{});
    });

    updateColourGroup(target);
}

void PreferencesDialog::setCustomColours(core::ColourTarget target,
                                         const core::CustomColours& colours)
{
    colourGroups_[groupIndex(target)].colours = colours;
    updateColourGroup(target);
}

core::CustomColours PreferencesDialog::customColours(core::ColourTarget target) const
{
    return colourGroups_[groupIndex(target)].colours;
}

void PreferencesDialog::setDefaultColours(core::ColourTarget target, const QColor& background,
                                          const QColor& text)
{
    ColourGroup& group = colourGroups_[groupIndex(target)];
    group.defaultBackground = background;
    group.defaultText = text;
    updateColourGroup(target);
}

void PreferencesDialog::chooseColour(core::ColourTarget target, bool background)
{
    ColourGroup& group = colourGroups_[groupIndex(target)];
    const std::optional<QColor>& current =
        background ? group.colours.background : group.colours.text;
    const QColor fallback = background ? group.defaultBackground : group.defaultText;
    const QColor initial = current.value_or(fallback);

    QString title;
    if (target == core::ColourTarget::Preview) {
        title = background ? tr("Preview background") : tr("Preview text");
    } else {
        title = background ? tr("Source editor background") : tr("Source editor text");
    }

    const QColor chosen = QColorDialog::getColor(initial, this, title);
    if (!chosen.isValid()) {
        return;
    }

    core::CustomColours colours = group.colours;
    if (background) {
        colours.background = chosen;
    } else {
        colours.text = chosen;
    }
    setCustomColours(target, colours);
    Q_EMIT customColoursChanged(target, colours);
}

void PreferencesDialog::updateColourGroup(core::ColourTarget target)
{
    ColourGroup& group = colourGroups_[groupIndex(target)];
    updateColourButton(group.backgroundButton, group.colours.background);
    updateColourButton(group.textButton, group.colours.text);

    const QColor background = group.colours.background.value_or(group.defaultBackground);
    const QColor text = group.colours.text.value_or(group.defaultText);
    const bool known = background.isValid() && text.isValid();
    group.hint->setVisible(known && core::contrastRatio(background, text) < 4.5);
}

void PreferencesDialog::updateColourButton(QPushButton* button,
                                           const std::optional<QColor>& colour)
{
    if (!colour.has_value()) {
        button->setIcon(QIcon());
        button->setText(tr("Default"));
        return;
    }

    QPixmap swatch(14, 14);
    swatch.fill(*colour);
    button->setIcon(QIcon(swatch));
    button->setText(core::toHex(*colour));
}

bool PreferencesDialog::checkForUpdates() const
{
    return checkForUpdatesCheck_->isChecked();
}

void PreferencesDialog::setCheckForUpdates(bool enabled)
{
    const QSignalBlocker blocker(checkForUpdatesCheck_);
    checkForUpdatesCheck_->setChecked(enabled);
}

} // namespace trimark::ui
