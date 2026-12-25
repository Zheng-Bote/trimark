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
#include <QMap>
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
    void germanViewMenuAcceleratorsAreUnique();
    void englishFileHoldsOnlyPluralForms();
    void germanQmTranslatesUiStrings();
    void germanTranslatesPreviewStrings();
    void germanTranslatesOutlineStrings();
    void germanTranslatesColourStrings();
    void germanTranslatesAppearanceStrings();
    void germanTranslatesFileCreationStrings();
    void germanTranslatesNewFileAccessStrings();
    void germanTranslatesFileDeletionStrings();
    void germanTranslatesOpenWithStrings();
    void germanTranslatesUpdateCheckStrings();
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

// mvp-reader-4-persistence AC-6: every entry of the German View menu has its
// own accelerator, so pressing it does not cycle between two entries.
// view-options AC-6: the renamed and new View entries keep unique accelerators.
void TestTranslations::germanViewMenuAcceleratorsAreUnique()
{
    const auto entries = readTranslations(filePath(QStringLiteral("trimark_de.ts")));
    QVERIFY(entries.has_value());

    const QStringList viewMenuSources{
        QStringLiteral("&Single Panel"), QStringLiteral("&Preview+Source"),
        QStringLiteral("E&xplorer"), QStringLiteral("Full-&Width Preview"),
        QStringLiteral("T&hree Panel"), QStringLiteral("&Swap Preview and Source"),
        QStringLiteral("&Reset Layout"), QStringLiteral("&Files"),
        QStringLiteral("&Contents")};

    QStringList problems;
    QMap<QChar, QString> used;
    for (const QString& source : viewMenuSources) {
        QString translation;
        for (const TranslationEntry& entry : *entries) {
            if (entry.context == QStringLiteral("trimark::ui::MainWindow")
                && entry.source == source) {
                translation = entry.translation;
                break;
            }
        }
        if (translation.isEmpty()) {
            problems.append(QStringLiteral("missing translation: %1").arg(source));
            continue;
        }
        const qsizetype ampersand = translation.indexOf(QLatin1Char('&'));
        if (ampersand < 0 || ampersand + 1 >= translation.size()) {
            problems.append(QStringLiteral("no accelerator: %1").arg(translation));
            continue;
        }
        const QChar key = translation.at(ampersand + 1).toLower();
        if (used.contains(key)) {
            problems.append(QStringLiteral("accelerator %1 used by \"%2\" and \"%3\"")
                                .arg(key)
                                .arg(used.value(key), translation));
            continue;
        }
        used.insert(key, translation);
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
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"),
                       QStringLiteral("&Preview+Source")),
             QStringLiteral("&Vorschau+Quelltext"));
    QCOMPARE(translate(QStringLiteral("trimark::core::DocumentManager"),
                       QStringLiteral("No document to save.")),
             QStringLiteral("Kein Dokument zum Speichern."));

    QCoreApplication::removeTranslator(&translator);
}

// preview-polish AC-7: the new preview strings are translatable and translated
// into German, including the summary of the front matter block.
void TestTranslations::germanTranslatesPreviewStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::extensions::FrontmatterExtension"),
                       QStringLiteral("Front matter")),
             QStringLiteral("Frontmatter"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"), QStringLiteral("Preview")),
             QStringLiteral("Vorschau"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"), QStringLiteral("Font size:")),
             QStringLiteral("Schriftgröße:"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"),
                       QStringLiteral("Front matter:")),
             QStringLiteral("Frontmatter:"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"), QStringLiteral("Collapsed")),
             QStringLiteral("Eingeklappt"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"), QStringLiteral("Hidden")),
             QStringLiteral("Ausgeblendet"));

    QCoreApplication::removeTranslator(&translator);
}

// document-outline AC-8: the tabs, the View actions and the outline
// placeholders are translated into German.
void TestTranslations::germanTranslatesOutlineStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::widgets::SidePanelWidget"),
                       QStringLiteral("Files")),
             QStringLiteral("Dateien"));
    QCOMPARE(translate(QStringLiteral("trimark::widgets::SidePanelWidget"),
                       QStringLiteral("Contents")),
             QStringLiteral("Inhalt"));
    QCOMPARE(translate(QStringLiteral("trimark::widgets::OutlineWidget"),
                       QStringLiteral("No document open")),
             QStringLiteral("Kein Dokument geöffnet"));
    QCOMPARE(translate(QStringLiteral("trimark::widgets::OutlineWidget"),
                       QStringLiteral("No headings")),
             QStringLiteral("Keine Überschriften"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&Files")),
             QStringLiteral("&Dateien"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"), QStringLiteral("&Contents")),
             QStringLiteral("&Inhalt"));

    QCoreApplication::removeTranslator(&translator);
}

// custom-colours AC-11: every new colour string is translated into German.
void TestTranslations::germanTranslatesColourStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    const QString context = QStringLiteral("trimark::ui::PreferencesDialog");
    QCOMPARE(translate(context, QStringLiteral("Colours")), QStringLiteral("Farben"));
    QCOMPARE(translate(context, QStringLiteral("Source editor")),
             QStringLiteral("Quelltext-Editor"));
    QCOMPARE(translate(context, QStringLiteral("Background:")),
             QStringLiteral("Hintergrund:"));
    QCOMPARE(translate(context, QStringLiteral("Text:")), QStringLiteral("Text:"));
    QCOMPARE(translate(context, QStringLiteral("Reset")), QStringLiteral("Zurücksetzen"));
    QCOMPARE(translate(context,
                       QStringLiteral("Text and background are hard to read "
                                      "(contrast below 4.5:1).")),
             QStringLiteral("Text und Hintergrund sind schlecht lesbar "
                            "(Kontrast unter 4,5:1)."));
    QCOMPARE(translate(context, QStringLiteral("Preview background")),
             QStringLiteral("Vorschau-Hintergrund"));
    QCOMPARE(translate(context, QStringLiteral("Preview text")),
             QStringLiteral("Vorschau-Text"));
    QCOMPARE(translate(context, QStringLiteral("Source editor background")),
             QStringLiteral("Quelltext-Editor-Hintergrund"));
    QCOMPARE(translate(context, QStringLiteral("Source editor text")),
             QStringLiteral("Quelltext-Editor-Text"));
    QCOMPARE(translate(context, QStringLiteral("Default")), QStringLiteral("Standard"));

    QCoreApplication::removeTranslator(&translator);
}

// appearance AC-6: the editor font size strings are translated into German.
void TestTranslations::germanTranslatesAppearanceStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    const QString context = QStringLiteral("trimark::ui::PreferencesDialog");
    QCOMPARE(translate(context, QStringLiteral("Source editor")),
             QStringLiteral("Quelltext-Editor"));
    QCOMPARE(translate(context, QStringLiteral("Font size:")), QStringLiteral("Schriftgröße:"));
    QCOMPARE(translate(context, QStringLiteral(" pt")), QStringLiteral(" pt"));

    QCoreApplication::removeTranslator(&translator);
}

// file-creation AC-6: the new-file and version strings are translated into German.
void TestTranslations::germanTranslatesFileCreationStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    const QString context = QStringLiteral("trimark::ui::MainWindow");
    QCOMPARE(translate(context, QStringLiteral("&New Markdown File…")),
             QStringLiteral("Neue &Markdown-Datei…"));
    QCOMPARE(translate(context, QStringLiteral("New Markdown File")),
             QStringLiteral("Neue Markdown-Datei"));
    QCOMPARE(translate(context, QStringLiteral("TriMark %1")), QStringLiteral("TriMark %1"));
    QCOMPARE(translate(context,
                       QStringLiteral("%1 already exists. Choose another name.")),
             QStringLiteral("%1 existiert bereits. Bitte einen anderen Namen wählen."));
    QCOMPARE(
        translate(context, QStringLiteral("Name of the new file in %1:")),
        QStringLiteral("Name der neuen Datei in %1:"));

    QCoreApplication::removeTranslator(&translator);
}

// new-file-access AC-4: the Explorer context menu entry is translated into
// German.
void TestTranslations::germanTranslatesNewFileAccessStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::widgets::ExplorerWidget"),
                       QStringLiteral("New Markdown File…")),
             QStringLiteral("Neue Markdown-Datei…"));

    QCoreApplication::removeTranslator(&translator);
}

// file-deletion AC-5: the context entry, the confirmation, the status messages
// and the trash refusals are translated into German.
void TestTranslations::germanTranslatesFileDeletionStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::widgets::ExplorerWidget"),
                       QStringLiteral("Move to Trash")),
             QStringLiteral("In den Papierkorb verschieben"));

    const QString window = QStringLiteral("trimark::ui::MainWindow");
    QCOMPARE(translate(window, QStringLiteral("Move to Trash")),
             QStringLiteral("In den Papierkorb verschieben"));
    QCOMPARE(translate(window, QStringLiteral("Move \"%1\" to the trash?")),
             QStringLiteral("„%1“ in den Papierkorb verschieben?"));
    QCOMPARE(translate(window, QStringLiteral("Its unsaved changes will be lost.")),
             QStringLiteral("Die ungespeicherten Änderungen gehen verloren."));
    QCOMPARE(translate(window, QStringLiteral("Moved \"%1\" to the trash.")),
             QStringLiteral("„%1“ in den Papierkorb verschoben."));
    QCOMPARE(translate(window,
                       QStringLiteral("The file is being saved or loaded. Try again in a "
                                      "moment.")),
             QStringLiteral("Die Datei wird gerade gespeichert oder geladen. Bitte in einem "
                            "Moment erneut versuchen."));

    const QString trash = QStringLiteral("trimark::core::FileTrash");
    QCOMPARE(translate(trash, QStringLiteral("Not a valid file path.")),
             QStringLiteral("Kein gültiger Dateipfad."));
    QCOMPARE(translate(trash, QStringLiteral("The folder is not available.")),
             QStringLiteral("Der Ordner ist nicht verfügbar."));
    QCOMPARE(translate(trash, QStringLiteral("Only a file can be moved to the trash.")),
             QStringLiteral("Nur eine Datei kann in den Papierkorb verschoben werden."));
    QCOMPARE(translate(trash, QStringLiteral("The file is outside the opened folder.")),
             QStringLiteral("Die Datei liegt außerhalb des geöffneten Ordners."));
    QCOMPARE(translate(trash, QStringLiteral("The file could not be moved to the trash.")),
             QStringLiteral("Die Datei konnte nicht in den Papierkorb verschoben werden."));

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

// open-with AC-7: the message for a file that cannot be opened from outside is
// translated into German.
void TestTranslations::germanTranslatesOpenWithStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"),
                       QStringLiteral("Cannot open \"%1\": not an existing Markdown file.")),
             QStringLiteral("„%1“ kann nicht geöffnet werden: keine vorhandene Markdown-Datei."));

    QCoreApplication::removeTranslator(&translator);
}

// update-check AC-7: the status-bar entry and the preference are German.
void TestTranslations::germanTranslatesUpdateCheckStrings()
{
    QTranslator translator;
    QVERIFY(translator.load(QStringLiteral(":/i18n/trimark_de.qm")));
    QVERIFY(QCoreApplication::installTranslator(&translator));

    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"),
                       QStringLiteral("Version %1 available")),
             QStringLiteral("Version %1 verfügbar"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::MainWindow"),
                       QStringLiteral("Open the latest release in the browser")),
             QStringLiteral("Neueste Version im Browser öffnen"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"),
                       QStringLiteral("Updates")),
             QStringLiteral("Aktualisierungen"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"),
                       QStringLiteral("Check for updates at start")),
             QStringLiteral("Beim Start nach Aktualisierungen suchen"));
    QCOMPARE(translate(QStringLiteral("trimark::ui::PreferencesDialog"),
                       QStringLiteral("Asks GitHub at most once a day whether a newer TriMark "
                                      "release exists.")),
             QStringLiteral("Fragt höchstens einmal am Tag bei GitHub nach, ob es eine neuere "
                            "TriMark-Version gibt."));

    QCoreApplication::removeTranslator(&translator);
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
