/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ThemeManager.hpp
 * @brief Effective preview theme from the system colour scheme or a preference.
 */
#pragma once

#include "core/Theme.hpp"

#include <QObject>

namespace trimark::core {

/**
 * @brief Resolves the effective preview theme.
 *
 * The default preference is System, which follows
 * QStyleHints::colorScheme(); Unknown counts as light. A forced preference
 * overrides the system scheme. themeChanged is emitted only when the effective
 * theme actually changes.
 */
class ThemeManager : public QObject {
    Q_OBJECT

public:
    explicit ThemeManager(QObject* parent = nullptr);
    ~ThemeManager() override;

    [[nodiscard]] ThemePreference preference() const noexcept;
    [[nodiscard]] Theme theme() const noexcept;

    /**
     * @brief Resolves the effective theme for @p preference and @p scheme.
     *
     * Unknown counts as light; a forced preference ignores the system scheme.
     */
    [[nodiscard]] static Theme resolve(ThemePreference preference, Qt::ColorScheme scheme);

public Q_SLOTS:
    void setPreference(trimark::core::ThemePreference preference);

Q_SIGNALS:
    void themeChanged(trimark::core::Theme theme);

private:
    void handleSystemSchemeChanged(Qt::ColorScheme scheme);

    ThemePreference preference_{ThemePreference::System};
    Theme currentTheme_{Theme::Light};
};

} // namespace trimark::core
