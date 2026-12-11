/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SourceEditorWidget.hpp
 * @brief Source panel that emits textEdited only for user edits.
 */
#pragma once

#include "core/ColourScheme.hpp"

#include <QList>
#include <QPalette>
#include <QPlainTextEdit>
#include <QString>
#include <QUrl>
#include <QWidget>

class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QEvent;

namespace trimark::widgets {

/**
 * @brief Source editor panel.
 *
 * Programmatic document loading uses setText, which blocks the editor signals,
 * so loading never looks like a user edit. Only text typed by the user emits
 * textEdited. Dropped URLs never insert their text: the editor refuses them and
 * the panel forwards them as urlsDropped, so MainWindow alone decides which file
 * a drop opens.
 */
class SourceEditorWidget final : public QWidget {
    Q_OBJECT

public:
    explicit SourceEditorWidget(QWidget* parent = nullptr);
    ~SourceEditorWidget() override;

    /** @brief Replaces the editor content without emitting textEdited. */
    void setText(const QString& text);
    [[nodiscard]] QString text() const;

    /**
     * @brief Makes @p line the first visible line and puts the cursor there.
     *
     * The 1-based line is clamped to the document. The cursor is placed at the
     * start of the line without a selection and without taking the focus, so
     * the keyboard focus stays wherever the user activated the heading.
     */
    void revealLine(int line);

    void setReadOnly(bool readOnly);
    [[nodiscard]] bool isReadOnly() const;

    /**
     * @brief Applies custom colours to the editor.
     *
     * An empty choice restores the captured system palette. A partially set
     * choice takes the missing colour from that palette, then derives the
     * selection colours and sets Base, Text, Highlight and HighlightedText.
     */
    void setCustomColours(const core::CustomColours& colours);

    /** @brief The system palette captured before any custom colours. */
    [[nodiscard]] QPalette defaultPalette() const noexcept;

    [[nodiscard]] QPlainTextEdit* editor() const noexcept;

    /** @brief Forwards URLs dropped on the panel; emits urlsDropped. */
    void handleUrlDrop(const QList<QUrl>& urls);

Q_SIGNALS:
    void textEdited(const QString& text);
    /** @brief URLs were dropped onto the panel; MainWindow decides what opens. */
    void urlsDropped(const QList<QUrl>& urls);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void applyCustomColours();
    /** @brief Captures the system palette while no custom colours are active. */
    void captureDefaultPalette();

    QPlainTextEdit* editor_;
    QPalette defaultPalette_;
    core::CustomColours customColours_;
};

} // namespace trimark::widgets
