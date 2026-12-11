/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_sourceeditorwidget.cpp
 * @brief Tests that only user edits emit textEdited.
 */
#include "widgets/SourceEditorWidget.hpp"

#include "core/ColourScheme.hpp"

#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPoint>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTextCursor>

using trimark::core::contrastRatio;
using trimark::core::CustomColours;
using trimark::core::deriveEditorPalette;
using trimark::widgets::SourceEditorWidget;

class TestSourceEditorWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void programmaticTextDoesNotEmit();
    void userEditEmits();
    void readOnlyToggle();
    void revealLinePutsTheLineAtTheTop();
    void revealLineClampsAndKeepsTheFocus();
    void customColoursSetTheEditorPalette();
    void partialEditorColoursKeepTheDefaultForTheOther();
    void resettingEditorColoursRestoresTheDefaultPalette();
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
// captured system palette colour.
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

// custom-colours AC-7: an empty choice restores the palette captured before any
// custom colour was applied.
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

QTEST_MAIN(TestSourceEditorWidget)
#include "tst_sourceeditorwidget.moc"
