/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SourceEditorWidget.cpp
 * @brief Implementation of the source editor panel.
 */
#include "widgets/SourceEditorWidget.hpp"

#include <QFontDatabase>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace trimark::widgets {

SourceEditorWidget::SourceEditorWidget(QWidget* parent)
    : QWidget(parent)
    , editor_(new QPlainTextEdit(this))
{
    editor_->setLineWrapMode(QPlainTextEdit::NoWrap);
    editor_->setUndoRedoEnabled(true);
    editor_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(editor_);

    connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
        Q_EMIT textEdited(editor_->toPlainText());
    });
}

SourceEditorWidget::~SourceEditorWidget() = default;

void SourceEditorWidget::setText(const QString& text)
{
    const QSignalBlocker blocker(editor_);
    editor_->setPlainText(text);
}

QString SourceEditorWidget::text() const
{
    return editor_->toPlainText();
}

void SourceEditorWidget::setReadOnly(bool readOnly)
{
    editor_->setReadOnly(readOnly);
}

bool SourceEditorWidget::isReadOnly() const
{
    return editor_->isReadOnly();
}

QPlainTextEdit* SourceEditorWidget::editor() const noexcept
{
    return editor_;
}

} // namespace trimark::widgets
