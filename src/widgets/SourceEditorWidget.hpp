/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SourceEditorWidget.hpp
 * @brief Source panel that emits textEdited only for user edits.
 */
#pragma once

#include <QPlainTextEdit>
#include <QString>
#include <QWidget>

namespace trimark::widgets {

/**
 * @brief Source editor panel.
 *
 * Programmatic document loading uses setText, which blocks the editor signals,
 * so loading never looks like a user edit. Only text typed by the user emits
 * textEdited.
 */
class SourceEditorWidget final : public QWidget {
    Q_OBJECT

public:
    explicit SourceEditorWidget(QWidget* parent = nullptr);
    ~SourceEditorWidget() override;

    /** @brief Replaces the editor content without emitting textEdited. */
    void setText(const QString& text);
    [[nodiscard]] QString text() const;

    void setReadOnly(bool readOnly);
    [[nodiscard]] bool isReadOnly() const;

    [[nodiscard]] QPlainTextEdit* editor() const noexcept;

Q_SIGNALS:
    void textEdited(const QString& text);

private:
    QPlainTextEdit* editor_;
};

} // namespace trimark::widgets
