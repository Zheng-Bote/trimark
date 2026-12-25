/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_sourceeditorwidget.cpp
 * @brief Tests that only user edits emit textEdited.
 */
#include "widgets/SourceEditorWidget.hpp"

#include "core/ColourScheme.hpp"
#include "core/SettingsManager.hpp"

#include <QApplication>
#include <QFontDatabase>
#include <QFontInfo>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPoint>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QVBoxLayout>

using trimark::core::contrastRatio;
using trimark::core::CustomColours;
using trimark::core::deriveEditorPalette;
using trimark::widgets::SourceEditorWidget;

namespace {

/** @brief Restores the application palette when the test ends, also on failure. */
class ApplicationPaletteGuard {
public:
    ~ApplicationPaletteGuard()
    {
        QApplication::setPalette(original_);
    }

private:
    const QPalette original_ = QApplication::palette();
};

} // namespace

class TestSourceEditorWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void programmaticTextDoesNotEmit();
    void userEditEmits();
    void readOnlyToggle();
    void revealLinePutsTheLineAtTheTop();
    void revealLineClampsAndKeepsTheFocus();
    void fontSizeAppliesAndKeepsCursorAndScroll();
    void fontSizeZeroAppliesThePlatformDefault();
    void fontSizeClampsToTheConfiguredRange();
    void fontSizeResolvesPixelBasedFonts();
    void customColoursSetTheEditorPalette();
    void partialEditorColoursKeepTheDefaultForTheOther();
    void resettingEditorColoursRestoresTheDefaultPalette();
    void resettingEditorColoursFollowsALaterApplicationPalette();
    void partialEditorColoursFollowAnApplicationPaletteChange();
    void partialEditorColoursFollowAParentPaletteChange();
};

// mvp-reader-2-preview AC-3: loading a document with setText is not a user edit.
void TestSourceEditorWidget::programmaticTextDoesNotEmit()
{
    SourceEditorWidget widget;
    QSignalSpy spy(&widget, &SourceEditorWidget::textEdited);

    widget.setText(QStringLiteral("# Loaded\n\nBody\n"));

    QCOMPARE(spy.count(), 0);
    QCOMPARE(widget.text(), QStringLiteral("# Loaded\n\nBody\n"));
}

// mvp-reader-2-preview AC-3: typing in the source panel emits textEdited.
void TestSourceEditorWidget::userEditEmits()
{
    SourceEditorWidget widget;
    widget.setText(QStringLiteral("abc"));
    QSignalSpy spy(&widget, &SourceEditorWidget::textEdited);

    widget.editor()->setFocus();
    QTest::keyClicks(widget.editor(), QStringLiteral("x"));

    QTRY_VERIFY(spy.count() >= 1);
    QVERIFY(spy.last().at(0).toString().contains(QLatin1Char('x')));
}

// mvp-reader-2-preview AC-3: the read-only state follows the loaded document.
void TestSourceEditorWidget::readOnlyToggle()
{
    SourceEditorWidget widget;
    QVERIFY(!widget.isReadOnly());
    widget.setReadOnly(true);
    QVERIFY(widget.isReadOnly());
    widget.setReadOnly(false);
    QVERIFY(!widget.isReadOnly());
}

// document-outline AC-4: revealing a line puts the cursor at its start, without
// a selection, and scrolls so that the line is the first visible line.
void TestSourceEditorWidget::revealLinePutsTheLineAtTheTop()
{
    SourceEditorWidget widget;
    QString text;
    for (int line = 1; line <= 60; ++line) {
        text += QStringLiteral("line %1\n").arg(line);
    }
    widget.setText(text);
    widget.resize(400, 300);
    widget.show();

    widget.revealLine(20);

    QPlainTextEdit* editor = widget.editor();
    QCOMPARE(editor->textCursor().blockNumber(), 19);
    QCOMPARE(editor->textCursor().positionInBlock(), 0);
    QVERIFY(!editor->textCursor().hasSelection());
    QCOMPARE(editor->verticalScrollBar()->value(), 19);
    // The block under the top-left corner of the viewport is the revealed one.
    QCOMPARE(editor->cursorForPosition(QPoint(1, 1)).blockNumber(), 19);
}

// document-outline AC-4: the line is clamped to the document and the keyboard
// focus stays where it was (revealLine never calls setFocus).
void TestSourceEditorWidget::revealLineClampsAndKeepsTheFocus()
{
    SourceEditorWidget widget;
    widget.setText(QStringLiteral("one\ntwo\nthree"));

    QLineEdit other;
    other.show();
    other.setFocus();
    QTRY_VERIFY(other.hasFocus());

    widget.revealLine(1000);
    QCOMPARE(widget.editor()->textCursor().blockNumber(), 2);

    widget.revealLine(0);
    QCOMPARE(widget.editor()->textCursor().blockNumber(), 0);
    QVERIFY(other.hasFocus());
}

// appearance AC-5: setFontSize applies the point size and keeps the text cursor
// and the vertical scroll position.
void TestSourceEditorWidget::fontSizeAppliesAndKeepsCursorAndScroll()
{
    SourceEditorWidget widget;
    QString text;
    for (int line = 1; line <= 120; ++line) {
        text += QStringLiteral("line %1\n").arg(line);
    }
    widget.setText(text);
    widget.resize(400, 300);
    widget.show();

    QPlainTextEdit* editor = widget.editor();
    QTRY_VERIFY(editor->verticalScrollBar()->maximum() > 50);
    QTextCursor cursor(editor->document()->findBlockByNumber(60));
    cursor.movePosition(QTextCursor::EndOfBlock);
    editor->setTextCursor(cursor);
    editor->verticalScrollBar()->setValue(50);
    const int cursorPosition = editor->textCursor().position();
    const int scrollValue = editor->verticalScrollBar()->value();
    QVERIFY(scrollValue > 0);

    widget.setFontSize(22);

    QCOMPARE(widget.fontSize(), 22);
    QCOMPARE(editor->font().pointSize(), 22);
    QCOMPARE(editor->textCursor().position(), cursorPosition);
    QCOMPARE(editor->verticalScrollBar()->value(), scrollValue);
}

// appearance AC-5: 0 restores the platform's fixed-width font size.
void TestSourceEditorWidget::fontSizeZeroAppliesThePlatformDefault()
{
    const QFont systemFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    const int platformDefault =
        systemFont.pointSize() > 0 ? systemFont.pointSize() : QFontInfo(systemFont).pointSize();
    QVERIFY(platformDefault > 0);

    SourceEditorWidget widget;
    widget.setFontSize(25);
    QCOMPARE(widget.fontSize(), 25);

    widget.setFontSize(0);
    QCOMPARE(widget.fontSize(), platformDefault);
}

// appearance AC-5: positive sizes stay inside the configured 8-32 pt range.
void TestSourceEditorWidget::fontSizeClampsToTheConfiguredRange()
{
    SourceEditorWidget widget;

    widget.setFontSize(1);
    QCOMPARE(widget.fontSize(), trimark::core::SettingsManager::kEditorFontSizeMin);

    widget.setFontSize(200);
    QCOMPARE(widget.fontSize(), trimark::core::SettingsManager::kEditorFontSizeMax);

    widget.setFontSize(trimark::core::SettingsManager::kEditorFontSizeMin - 1);
    QCOMPARE(widget.fontSize(), trimark::core::SettingsManager::kEditorFontSizeMin);
}

// appearance AC-5: a font defined in pixels (some Linux systems) reports a
// positive point size instead of -1, both for the editor and for setFontSize(0).
void TestSourceEditorWidget::fontSizeResolvesPixelBasedFonts()
{
    SourceEditorWidget widget;
    QFont pixelFont = widget.editor()->font();
    pixelFont.setPixelSize(20);
    widget.editor()->setFont(pixelFont);
    QCOMPARE(widget.editor()->font().pointSize(), -1);

    const int resolved = QFontInfo(widget.editor()->font()).pointSize();
    if (resolved <= 0) {
        QSKIP("the offscreen platform on Windows reports no positive point size "
              "for a pixel font");
    }
    QCOMPARE(widget.fontSize(), resolved);

    // 0 resolves the platform fixed font the same way and keeps the editor at a
    // real point size.
    widget.setFontSize(0);
    QVERIFY(widget.fontSize() > 0);
    QVERIFY(widget.editor()->font().pointSize() > 0);
}

// custom-colours AC-6: background, text, selection and (through
// QPalette::Text) the cursor use the given colours or the derived ones, and
// the selection text stays readable in both colour groups.
void TestSourceEditorWidget::customColoursSetTheEditorPalette()
{
    SourceEditorWidget widget;
    const QColor background(0x00, 0x00, 0x00);
    const QColor text(0x00, 0xff, 0x00);
    CustomColours colours;
    colours.background = background;
    colours.text = text;

    widget.setCustomColours(colours);

    const trimark::core::EditorPalette derived = deriveEditorPalette(background, text);
    const QPalette palette = widget.editor()->palette();
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        QCOMPARE(palette.color(group, QPalette::Base), background);
        QCOMPARE(palette.color(group, QPalette::Text), text);
        QCOMPARE(palette.color(group, QPalette::Highlight), derived.selectionBackground);
        QCOMPARE(palette.color(group, QPalette::HighlightedText), derived.selectionText);
    }
    QVERIFY(contrastRatio(palette.color(QPalette::HighlightedText),
                          palette.color(QPalette::Highlight))
            >= 4.5);
}

// custom-colours AC-3: with only the text colour set, the background stays the
// inherited system palette colour.
void TestSourceEditorWidget::partialEditorColoursKeepTheDefaultForTheOther()
{
    SourceEditorWidget widget;
    const QColor defaultBackground = widget.editor()->palette().color(QPalette::Base);
    const QColor text(0xff, 0xff, 0xff);
    CustomColours colours;
    colours.text = text;

    widget.setCustomColours(colours);

    QCOMPARE(widget.editor()->palette().color(QPalette::Base), defaultBackground);
    QCOMPARE(widget.editor()->palette().color(QPalette::Text), text);
}

// custom-colours AC-7: an empty choice restores the inherited palette from
// before any custom colour was applied.
void TestSourceEditorWidget::resettingEditorColoursRestoresTheDefaultPalette()
{
    SourceEditorWidget widget;
    const QPalette defaults = widget.editor()->palette();
    CustomColours colours;
    colours.background = QColor(0x00, 0x00, 0x00);
    colours.text = QColor(0x00, 0xff, 0x00);
    widget.setCustomColours(colours);
    QCOMPARE(widget.editor()->palette().color(QPalette::Base), QColor(0x00, 0x00, 0x00));

    widget.setCustomColours(CustomColours{});

    const QPalette restored = widget.editor()->palette();
    QCOMPARE(restored.color(QPalette::Base), defaults.color(QPalette::Base));
    QCOMPARE(restored.color(QPalette::Text), defaults.color(QPalette::Text));
    QCOMPARE(restored.color(QPalette::Highlight), defaults.color(QPalette::Highlight));
    QCOMPARE(restored.color(QPalette::HighlightedText),
             defaults.color(QPalette::HighlightedText));
}

// custom-colours AC-7: after a reset the editor inherits again, so a later
// application palette change (a system light/dark switch) reaches it; and a
// switch while the custom colours are active leaves no stale default behind.
void TestSourceEditorWidget::resettingEditorColoursFollowsALaterApplicationPalette()
{
    const ApplicationPaletteGuard paletteGuard;
    CustomColours colours;
    colours.background = QColor(0x00, 0x00, 0x00);
    colours.text = QColor(0x00, 0xff, 0x00);
    {
        SourceEditorWidget widget;
        widget.resize(320, 200);
        widget.show();

        widget.setCustomColours(colours);
        QCOMPARE(widget.editor()->palette().color(QPalette::Base), QColor(0x00, 0x00, 0x00));
        widget.setCustomColours(CustomColours{});

        QPalette changed;
        changed.setColor(QPalette::Base, QColor(0x10, 0x20, 0x30));
        changed.setColor(QPalette::Text, QColor(0xd0, 0xe0, 0xf0));
        QApplication::setPalette(changed);

        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Base),
                     QColor(0x10, 0x20, 0x30));
        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Text),
                     QColor(0xd0, 0xe0, 0xf0));

        // The default the dialog shows follows the system as well; it is derived
        // anew on every call.
        widget.setCustomColours(colours);
        QPalette switched;
        switched.setColor(QPalette::Base, QColor(0x20, 0x30, 0x40));
        switched.setColor(QPalette::Text, QColor(0xe0, 0xf0, 0xff));
        QApplication::setPalette(switched);
        QTRY_COMPARE(widget.defaultPalette().color(QPalette::Base),
                     QColor(0x20, 0x30, 0x40));
        QTRY_COMPARE(widget.defaultPalette().color(QPalette::Text),
                     QColor(0xe0, 0xf0, 0xff));

        // A switch while the custom colours are active leaves no old default
        // behind: the reset shows the palette of the current system.
        widget.setCustomColours(CustomColours{});

        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Base),
                     QColor(0x20, 0x30, 0x40));
        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Text),
                     QColor(0xe0, 0xf0, 0xff));

        // And it keeps following the next switch.
        QPalette later;
        later.setColor(QPalette::Base, QColor(0x40, 0x50, 0x60));
        later.setColor(QPalette::Text, QColor(0x10, 0x20, 0x30));
        QApplication::setPalette(later);

        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Base),
                     QColor(0x40, 0x50, 0x60));
        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Text),
                     QColor(0x10, 0x20, 0x30));
    }
}

// custom-colours AC-3: only the text colour is set, so a later application
// palette change (a system light/dark switch) reaches the background, while the
// chosen text colour stays.
void TestSourceEditorWidget::partialEditorColoursFollowAnApplicationPaletteChange()
{
    const ApplicationPaletteGuard paletteGuard;
    const QColor text(0xff, 0x00, 0xff);
    CustomColours colours;
    colours.text = text;
    {
        SourceEditorWidget widget;
        widget.resize(320, 200);
        widget.show();

        widget.setCustomColours(colours);
        QCOMPARE(widget.editor()->palette().color(QPalette::Text), text);

        QPalette changed;
        changed.setColor(QPalette::Base, QColor(0x20, 0x30, 0x40));
        changed.setColor(QPalette::Text, QColor(0xe0, 0xf0, 0xff));
        QApplication::setPalette(changed);

        QTRY_COMPARE(widget.editor()->palette().color(QPalette::Base),
                     QColor(0x20, 0x30, 0x40));
        QCOMPARE(widget.editor()->palette().color(QPalette::Text), text);
    }
}

// custom-colours AC-3: the inherited palette reaches the editor through a
// parent window as well, so a system switch updates the missing default of a
// partially set choice in the productive widget hierarchy.
void TestSourceEditorWidget::partialEditorColoursFollowAParentPaletteChange()
{
    const ApplicationPaletteGuard paletteGuard;
    const QColor text(0xff, 0x00, 0xff);
    CustomColours colours;
    colours.text = text;

    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* widget = new SourceEditorWidget(&window);
    layout->addWidget(widget);
    window.resize(360, 240);
    window.show();

    widget->setCustomColours(colours);
    QCOMPARE(widget->editor()->palette().color(QPalette::Text), text);

    QPalette changed;
    changed.setColor(QPalette::Base, QColor(0x30, 0x40, 0x50));
    changed.setColor(QPalette::Text, QColor(0xd0, 0xe0, 0xf0));
    QApplication::setPalette(changed);

    QTRY_COMPARE(widget->editor()->palette().color(QPalette::Base),
                 QColor(0x30, 0x40, 0x50));
    QCOMPARE(widget->editor()->palette().color(QPalette::Text), text);
}

QTEST_MAIN(TestSourceEditorWidget)
#include "tst_sourceeditorwidget.moc"
