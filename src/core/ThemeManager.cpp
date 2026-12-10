/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ThemeManager.cpp
 * @brief Implementation of the effective preview theme resolution.
 */
#include "core/ThemeManager.hpp"

#include <QGuiApplication>
#include <QStyleHints>

namespace {

[[nodiscard]] trimark::core::Theme effectiveTheme(trimark::core::ThemePreference preference)
{
    const QStyleHints* hints = QGuiApplication::styleHints();
    const Qt::ColorScheme scheme =
        hints != nullptr ? hints->colorScheme() : Qt::ColorScheme::Unknown;
    return trimark::core::ThemeManager::resolve(preference, scheme);
}

} // namespace

namespace trimark::core {

Theme ThemeManager::resolve(ThemePreference preference, Qt::ColorScheme scheme)
{
    switch (preference) {
    case ThemePreference::Light:
        return Theme::Light;
    case ThemePreference::Dark:
        return Theme::Dark;
    case ThemePreference::System:
        break;
    }
    return scheme == Qt::ColorScheme::Dark ? Theme::Dark : Theme::Light;
}

ThemeManager::ThemeManager(QObject* parent)
    : QObject(parent)
    , currentTheme_(effectiveTheme(preference_))
{
    qRegisterMetaType<Theme>("trimark::core::Theme");
    qRegisterMetaType<ThemePreference>("trimark::core::ThemePreference");

    if (QStyleHints* hints = QGuiApplication::styleHints(); hints != nullptr) {
        connect(hints, &QStyleHints::colorSchemeChanged, this,
                &ThemeManager::handleSystemSchemeChanged);
    }
}

ThemeManager::~ThemeManager() = default;

ThemePreference ThemeManager::preference() const noexcept
{
    return preference_;
}

Theme ThemeManager::theme() const noexcept
{
    return currentTheme_;
}

void ThemeManager::setPreference(ThemePreference preference)
{
    if (preference == preference_) {
        return;
    }
    preference_ = preference;
    const Theme resolved = effectiveTheme(preference_);
    if (resolved != currentTheme_) {
        currentTheme_ = resolved;
        Q_EMIT themeChanged(currentTheme_);
    }
}

void ThemeManager::handleSystemSchemeChanged(Qt::ColorScheme scheme)
{
    if (preference_ != ThemePreference::System) {
        return;
    }
    const Theme resolved = resolve(preference_, scheme);
    if (resolved != currentTheme_) {
        currentTheme_ = resolved;
        Q_EMIT themeChanged(currentTheme_);
    }
}

} // namespace trimark::core
