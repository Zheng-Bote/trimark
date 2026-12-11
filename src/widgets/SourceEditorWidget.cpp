/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SourceEditorWidget.cpp
 * @brief Implementation of the source editor panel.
 */
#include "widgets/SourceEditorWidget.hpp"

#include "core/SettingsManager.hpp"

#include <QApplication>
#include <QColor>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QMimeData>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

#include <algorithm>

namespace {

/**
 * @brief Plain-text editor that refuses dropped URLs.
 *
 * A URL drop must never insert a path into the document; without the override
 * QPlainTextEdit would paste the URL text. Refused drops leave the panel free
 * to forward them to MainWindow through the viewport event filter.
 */
class UrlRefusingPlainTextEdit final : public QPlainTextEdit {
public:
    explicit UrlRefusingPlainTextEdit(QWidget* parent)
        : QPlainTextEdit(parent)
    {
    }

protected:
    [[nodiscard]] bool canInsertFromMimeData(const QMimeData* source) const override
    {
        if (source != nullptr && source->hasUrls()) {
            return false;
        }
        return QPlainTextEdit::canInsertFromMimeData(source);
    }
};

[[nodiscard]] bool carriesUrls(const QMimeData* mimeData)
{
    return mimeData != nullptr && mimeData->hasUrls();
}

/**
 * @brief The point size @p font really uses.
 *
 * A font defined in pixels (some Linux systems define the fixed font that way)
 * reports -1 points; QFontInfo resolves it to the size the font is rendered at.
 */
[[nodiscard]] int effectivePointSize(const QFont& font)
{
    const int points = font.pointSize();
    return points > 0 ? points : QFontInfo(font).pointSize();
}

} // namespace

namespace trimark::widgets {

SourceEditorWidget::SourceEditorWidget(QWidget* parent)
    : QWidget(parent)
    , editor_(new UrlRefusingPlainTextEdit(this))
{
    editor_->setLineWrapMode(QPlainTextEdit::NoWrap);
    editor_->setUndoRedoEnabled(true);
    editor_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(editor_);

    setAcceptDrops(true);
    editor_->installEventFilter(this);
    editor_->viewport()->installEventFilter(this);

    connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
        Q_EMIT textEdited(editor_->toPlainText());
    });
}

void SourceEditorWidget::setText(const QString& text)
{
    const QSignalBlocker blocker(editor_);
    editor_->setPlainText(text);
}

QString SourceEditorWidget::text() const
{
    return editor_->toPlainText();
}

void SourceEditorWidget::revealLine(int line)
{
    const QTextDocument* document = editor_->document();
    const int lastBlock = std::max(document->blockCount() - 1, 0);
    const int blockNumber = std::clamp(line - 1, 0, lastBlock);
    const QTextBlock block = document->findBlockByNumber(blockNumber);
    if (!block.isValid()) {
        return;
    }

    // A cursor at the block start, without selection and without setFocus: the
    // keyboard focus stays in the outline that asked for the jump.
    QTextCursor cursor(block);
    cursor.clearSelection();
    editor_->setTextCursor(cursor);

    // QPlainTextEdit scrolls in lines, so the block's first line number is the
    // scroll value that puts it at the top of the visible area.
    editor_->verticalScrollBar()->setValue(block.firstLineNumber());
}

void SourceEditorWidget::setFontSize(int points)
{
    const int requested =
        points > 0
            ? std::clamp(points, core::SettingsManager::kEditorFontSizeMin,
                         core::SettingsManager::kEditorFontSizeMax)
            : effectivePointSize(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    if (requested <= 0 || fontSize() == requested) {
        return;
    }

    QFont font = editor_->font();
    font.setPointSize(requested);

    // QPlainTextEdit scrolls in lines, so its scroll bar value is the first
    // visible block and stays valid when the font relayouts the document. The
    // cursor is not touched by setFont, so it keeps its position.
    const int scrollValue = editor_->verticalScrollBar()->value();
    editor_->setFont(font);
    editor_->verticalScrollBar()->setValue(scrollValue);
}

int SourceEditorWidget::fontSize() const
{
    return effectivePointSize(editor_->font());
}

void SourceEditorWidget::setReadOnly(bool readOnly)
{
    editor_->setReadOnly(readOnly);
}

bool SourceEditorWidget::isReadOnly() const
{
    return editor_->isReadOnly();
}

void SourceEditorWidget::setCustomColours(const core::CustomColours& colours)
{
    customColours_ = colours;
    applyCustomColours();
}

void SourceEditorWidget::applyCustomColours()
{
    if (customColours_.isEmpty()) {
        // A default palette clears the explicit palette, so the editor inherits
        // again and follows later system palette changes on its own.
        editor_->setPalette(QPalette());
        return;
    }

    const QPalette inherited = inheritedPalette();
    const QColor background = customColours_.background.value_or(inherited.color(QPalette::Base));
    const QColor text = customColours_.text.value_or(inherited.color(QPalette::Text));
    const core::EditorPalette palette = core::deriveEditorPalette(background, text);

    // Only the four roles are set; everything else keeps coming from the
    // inherited palette.
    QPalette applied;
    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        applied.setColor(group, QPalette::Base, palette.background);
        applied.setColor(group, QPalette::Text, palette.text);
        applied.setColor(group, QPalette::Highlight, palette.selectionBackground);
        applied.setColor(group, QPalette::HighlightedText, palette.selectionText);
    }
    editor_->setPalette(applied);
}

void SourceEditorWidget::reapplyCustomColoursIfActive()
{
    // While custom colours are active the editor owns an explicit palette, so
    // a system switch has to be applied here; a partially set choice takes the
    // new default for its missing colour.
    if (customColours_.isEmpty()) {
        return;
    }
    applyCustomColours();
}

QPalette SourceEditorWidget::inheritedPalette() const
{
    // Asking the editor itself would return the custom colours. The class
    // default is what the editor falls back to once no explicit palette is set.
    return QApplication::palette(editor_);
}

QPlainTextEdit* SourceEditorWidget::editor() const noexcept
{
    return editor_;
}

QPalette SourceEditorWidget::defaultPalette() const
{
    return inheritedPalette();
}

void SourceEditorWidget::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        // The wrapper has no explicit palette, so QApplication::setPalette (a
        // system light/dark switch) reaches it as PaletteChange after the new
        // palette has been propagated. The missing default of a partial choice
        // is therefore up to date when it is re-applied.
        reapplyCustomColoursIfActive();
    }
}

void SourceEditorWidget::handleUrlDrop(const QList<QUrl>& urls)
{
    Q_EMIT urlsDropped(urls);
}

bool SourceEditorWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != editor_ && watched != editor_->viewport()) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove: {
        auto* dragEvent = static_cast<QDragMoveEvent*>(event);
        if (carriesUrls(dragEvent->mimeData())) {
            dragEvent->acceptProposedAction();
            return true;
        }
        break;
    }
    case QEvent::Drop: {
        auto* dropEvent = static_cast<QDropEvent*>(event);
        if (carriesUrls(dropEvent->mimeData())) {
            const QList<QUrl> urls = dropEvent->mimeData()->urls();
            dropEvent->acceptProposedAction();
            handleUrlDrop(urls);
            return true;
        }
        break;
    }
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void SourceEditorWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (carriesUrls(event->mimeData())) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragEnterEvent(event);
}

void SourceEditorWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (carriesUrls(event->mimeData())) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragMoveEvent(event);
}

void SourceEditorWidget::dropEvent(QDropEvent* event)
{
    if (carriesUrls(event->mimeData())) {
        const QList<QUrl> urls = event->mimeData()->urls();
        event->acceptProposedAction();
        handleUrlDrop(urls);
        return;
    }
    QWidget::dropEvent(event);
}

} // namespace trimark::widgets
