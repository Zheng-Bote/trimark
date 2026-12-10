/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_sourceeditorwidget.cpp
 * @brief Tests that only user edits emit textEdited.
 */
#include "widgets/SourceEditorWidget.hpp"

#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPoint>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTextCursor>

using trimark::widgets::SourceEditorWidget;

class TestSourceEditorWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void programmaticTextDoesNotEmit();
    void userEditEmits();
    void readOnlyToggle();
    void revealLinePutsTheLineAtTheTop();
    void revealLineClampsAndKeepsTheFocus();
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

QTEST_MAIN(TestSourceEditorWidget)
#include "tst_sourceeditorwidget.moc"
