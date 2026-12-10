/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_translations.cpp
 * @brief Tests for the completeness and installation of the translations.
 */
#include "app/Application.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QLocale>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTranslator>
#include <QWebEngineUrlScheme>
#include <QXmlStreamReader>

#include <memory>
#include <optional>

namespace {

struct TranslationEntry {
    QString context;
    QString source;
    QString translation;
    bool unfinished{false};
    bool plural{false};
};

/** @brief Reads every <message> of a .ts file. */
[[nodiscard]] std::optional<QList<TranslationEntry>> readTranslations(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    QXmlStreamReader xml(&file);
    QList<TranslationEntry> entries;
    QString contextName;
    bool inContext = false;
    TranslationEntry current;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QStringView name = xml.name();
            if (name == QLatin1String("context")) {
                inContext = true;
                contextName.clear();
            } else if (name == QLatin1String("name") && inContext && contextName.isEmpty()) {
                contextName = xml.readElementText();
            } else if (name == QLatin1String("message")) {
                current = TranslationEntry{};
                current.plural = xml.attributes().value(QStringLiteral("numerus"))
                                 == QStringLiteral("yes");
            } else if (name == QLatin1String("source")) {
                current.source = xml.readElementText();
            } else if (name == QLatin1String("translation")) {
                current.unfinished =
                    xml.attributes().value(QStringLiteral("type")) == QStringLiteral("unfinished");
                current.translation = xml.readElementText();
            }
        } else if (xml.isEndElement()) {
            const QStringView name = xml.name();
            if (name == QLatin1String("message")) {
                current.context = contextName;
                entries.append(current);
            } else if (name == QLatin1String("context")) {
                inContext = false;
            }
        }
    }
    if (xml.hasError()) {
        return std::nullopt;
    }
    return entries;
}

} // namespace

class TestTranslations : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void germanFileIsComplete();
    void englishFileHoldsOnlyPluralForms();
    void germanQmTranslatesUiStrings();
    void germanLocaleInstallsTheGermanTranslator();
    void unknownLocaleFallsBackToEnglish();

private:
    [[nodiscard]] QString filePath(const QString& name) const;
    [[nodiscard]] QString translate(const QString& context, const QString& source) const;
};

QString TestTranslations::filePath(const QString& name) const
{
    return QString::fromUtf8(TRIMARK_I18N_DIR) + QLatin1Char('/') + name;
}

QString TestTranslations::translate(const QString& context, const QString& source) const
{
    return QCoreApplication::translate(context.toUtf8().constData(),
                                       source.toUtf8().constData());
}

// mvp-reader-4-persistence AC-6: the German .ts file has no unfinished and no
// empty translation, and covers the UI.
void TestTranslations::germanFileIsComplete()
{
    const auto entries = readTranslations(filePath(QStringLiteral("trimark_de.ts")));
    QVERIFY(entries.has_value());
    QVERIFY2(entries->size() > 50, "the German translation must cover the whole UI");

    QStringList problems;
    for (const TranslationEntry& entry : *entries) {
        if (entry.unfinished) {
            problems.append(QStringLiteral("unfinished: %1").arg(entry.source));
        }
        if (entry.translation.trimmed().isEmpty()) {
            problems.append(QStringLiteral("empty: %1").arg(entry.source));
        }
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
}

// mvp-reader-4-persistence AC-6: trimark_en.ts holds only plural forms; the
// source language itself needs no full English translation file.
void TestTranslations::englishFileHoldsOnlyPluralForms()
{
    const auto entries = readTranslations(filePath(QStringLiteral("trimark_en.ts")));
    QVERIFY(entries.has_value());

    QStringList problems;
    for (const TranslationEntry& entry : *entries) {
        if (!entry.plural) {
            problems.append(entry.source);
        }
        if (entry.unfinished) {
            problems.append(QStringLiteral("unfinished: %1").arg(entry.source));
        }
    }
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
}

// mvp-reader-4-persistence AC-6: the compiled German translation turns a sample
// of UI strings into German.
void TestTranslations::germanQmTranslatesUiStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&File")),
             QStringLiteral("&Datei"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&Save")),
             QStringLiteral("&Speichern"));
    QCOMPARE(translate(QStringLiteral("trimark::core::DocumentManager"),
                       QStringLiteral("No document to save.")),
             QStringLiteral("Kein Dokument zum Speichern."));

    QCoreApplication::removeTranslator(&translator);
}

// mvp-reader-4-persistence AC-6: Application installs the German translator for
// a German locale.
void TestTranslations::germanLocaleInstallsTheGermanTranslator()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);

    trimark::app::Application application(&settings);
    QVERIFY(application.installTranslators(QLocale(QStringLiteral("de_DE"))));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&Reload")),
             QStringLiteral("&Neu laden"));
}

// mvp-reader-4-persistence AC-6: an English or unknown locale keeps the English
// source strings, which is the documented fallback.
void TestTranslations::unknownLocaleFallsBackToEnglish()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings settings(dir.filePath(QStringLiteral("settings.ini")), QSettings::IniFormat);

    trimark::app::Application application(&settings);
    QVERIFY(!application.installTranslators(QLocale(QStringLiteral("en_US"))));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&Reload")),
             QStringLiteral("&Reload"));

    QVERIFY(!application.installTranslators(QLocale(QStringLiteral("zz_ZZ"))));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&Reload")),
             QStringLiteral("&Reload"));
}

int main(int argc, char* argv[])
{
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);

    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    TestTranslations test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_translations.moc"
