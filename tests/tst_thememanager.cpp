/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_thememanager.cpp
 * @brief Tests for the effective preview theme resolution.
 */
#include "core/ThemeManager.hpp"

#include <QSignalSpy>
#include <QTest>

using trimark::core::Theme;
using trimark::core::ThemeManager;
using trimark::core::ThemePreference;

class TestThemeManager : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void defaultsToSystemPreference();
    void forcedLightAndDark();
    void changeEmitsOnce();
    void samePreferenceDoesNotEmit();
    void systemPreferenceResolvesToKnownTheme();
};

// mvp-reader-2-preview AC-7: the default preference follows the system scheme.
void TestThemeManager::defaultsToSystemPreference()
{
    const ThemeManager manager;
    QVERIFY(manager.preference() == ThemePreference::System);
    QVERIFY(manager.theme() == Theme::Light || manager.theme() == Theme::Dark);
}

// mvp-reader-2-preview AC-7: a forced light or dark preference wins over the system.
void TestThemeManager::forcedLightAndDark()
{
    ThemeManager manager;
    manager.setPreference(ThemePreference::Light);
    QVERIFY(manager.theme() == Theme::Light);

    manager.setPreference(ThemePreference::Dark);
    QVERIFY(manager.theme() == Theme::Dark);
}

// mvp-reader-2-preview AC-7: switching the preference emits the new effective theme once.
void TestThemeManager::changeEmitsOnce()
{
    ThemeManager manager;
    manager.setPreference(ThemePreference::Light);

    QSignalSpy spy(&manager, &ThemeManager::themeChanged);
    manager.setPreference(ThemePreference::Dark);

    QCOMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(0).value<Theme>() == Theme::Dark);
}

// mvp-reader-2-preview AC-7: setting the current preference again emits nothing.
void TestThemeManager::samePreferenceDoesNotEmit()
{
    ThemeManager manager;
    manager.setPreference(ThemePreference::Dark);

    QSignalSpy spy(&manager, &ThemeManager::themeChanged);
    manager.setPreference(ThemePreference::Dark);

    QCOMPARE(spy.count(), 0);
}

// mvp-reader-2-preview AC-7: System resolves to light or dark, never to an unknown state.
void TestThemeManager::systemPreferenceResolvesToKnownTheme()
{
    ThemeManager manager;
    manager.setPreference(ThemePreference::Dark);
    manager.setPreference(ThemePreference::System);

    QVERIFY(manager.preference() == ThemePreference::System);
    QVERIFY(manager.theme() == Theme::Light || manager.theme() == Theme::Dark);
}

QTEST_MAIN(TestThemeManager)
#include "tst_thememanager.moc"
