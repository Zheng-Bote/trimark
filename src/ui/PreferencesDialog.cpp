/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreferencesDialog.cpp
 * @brief Implementation of the preferences dialog.
 */
#include "ui/PreferencesDialog.hpp"

#include "core/SettingsManager.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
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
                                     QWidget* parent)
    : QDialog(parent)
{
    createUi(theme);
    writeOrderToCombos(core::isValidOrder(layout.order) ? layout.order
                                                        : core::defaultLayout().order);
    setAutoSaveDelayMs(autoSaveDelayMs);
    setPreviewDebounceMs(previewDebounceMs);
    setPreviewFontSize(previewFontSize);
    setFrontmatterDisplay(frontmatterDisplay);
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

} // namespace trimark::ui
