/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_thememanager.cpp
 * @brief Tests for the effective preview theme resolution.
 */
#include "core/ThemeManager.hpp"

#include <QGuiApplication>
#include <QSignalSpy>
#include <QStyleHints>
#include <QTest>

using trimark::core::Theme;
using trimark::core::ThemeManager;
using trimark::core::ThemePreference;

namespace {

[[nodiscard]] QStyleHints* hints()
{
    return QGuiApplication::styleHints();
}

void resetColorScheme()
{
    hints()->setColorScheme(Qt::ColorScheme::Unknown);
}

} // namespace

class TestThemeManager : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void defaultsToSystemPreference();
    void forcedLightAndDark();
    void changeEmitsOnce();
    void samePreferenceDoesNotEmit();
    void systemPreferenceResolvesToKnownTheme();
    void unknownColorSchemeResolvesToLight();
    void systemFollowsColorSchemeChanges();
    void forcedPreferenceIgnoresColorSchemeChanges();
};

void TestThemeManager::init()
{
    resetColorScheme();
}

void TestThemeManager::cleanup()
{
    resetColorScheme();
}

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

// mvp-reader-2-preview AC-7: Qt::ColorScheme::Unknown counts as light.
void TestThemeManager::unknownColorSchemeResolvesToLight()
{
    QCOMPARE(ThemeManager::resolve(ThemePreference::System, Qt::ColorScheme::Unknown),
             Theme::Light);
    QCOMPARE(ThemeManager::resolve(ThemePreference::System, Qt::ColorScheme::Light),
             Theme::Light);
    QCOMPARE(ThemeManager::resolve(ThemePreference::System, Qt::ColorScheme::Dark),
             Theme::Dark);

    // A forced preference ignores the scheme in the mapping itself.
    QCOMPARE(ThemeManager::resolve(ThemePreference::Light, Qt::ColorScheme::Dark),
             Theme::Light);
    QCOMPARE(ThemeManager::resolve(ThemePreference::Dark, Qt::ColorScheme::Light),
             Theme::Dark);

    // The live manager uses the same mapping when the platform reports Unknown.
    if (hints()->colorScheme() == Qt::ColorScheme::Unknown) {
        const ThemeManager manager;
        QCOMPARE(manager.theme(), Theme::Light);
    }
}

// mvp-reader-2-preview AC-7: System follows QStyleHints colour-scheme changes.
void TestThemeManager::systemFollowsColorSchemeChanges()
{
    hints()->setColorScheme(Qt::ColorScheme::Light);
    if (hints()->colorScheme() != Qt::ColorScheme::Light) {
        QSKIP("QStyleHints::setColorScheme has no effect on this platform");
    }

    ThemeManager manager;
    QCOMPARE(manager.preference(), ThemePreference::System);
    QCOMPARE(manager.theme(), Theme::Light);

    QSignalSpy spy(&manager, &ThemeManager::themeChanged);
    hints()->setColorScheme(Qt::ColorScheme::Dark);
    QTRY_COMPARE(manager.theme(), Theme::Dark);
    QCOMPARE(spy.count(), 1);

    hints()->setColorScheme(Qt::ColorScheme::Unknown);
    QTRY_COMPARE(manager.theme(), Theme::Light);
}

// mvp-reader-2-preview AC-7: forced Light/Dark ignore system colour-scheme changes.
void TestThemeManager::forcedPreferenceIgnoresColorSchemeChanges()
{
    ThemeManager manager;
    manager.setPreference(ThemePreference::Light);

    hints()->setColorScheme(Qt::ColorScheme::Light);
    if (hints()->colorScheme() != Qt::ColorScheme::Light) {
        QSKIP("QStyleHints::setColorScheme has no effect on this platform");
    }

    QSignalSpy spy(&manager, &ThemeManager::themeChanged);
    hints()->setColorScheme(Qt::ColorScheme::Dark);
    QCoreApplication::processEvents();
    QCOMPARE(manager.theme(), Theme::Light);
    QCOMPARE(spy.count(), 0);
}

QTEST_MAIN(TestThemeManager)
#include "tst_thememanager.moc"
