/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_sourceeditorwidget.cpp
 * @brief Tests that only user edits emit textEdited.
 */
#include "widgets/SourceEditorWidget.hpp"

#include <QPlainTextEdit>
#include <QSignalSpy>
#include <QTest>

using trimark::widgets::SourceEditorWidget;

class TestSourceEditorWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void programmaticTextDoesNotEmit();
    void userEditEmits();
    void readOnlyToggle();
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

QTEST_MAIN(TestSourceEditorWidget)
#include "tst_sourceeditorwidget.moc"
