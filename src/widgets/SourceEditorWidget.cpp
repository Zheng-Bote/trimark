/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SourceEditorWidget.cpp
 * @brief Implementation of the source editor panel.
 */
#include "widgets/SourceEditorWidget.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFontDatabase>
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
    // QApplication::setPalette sends ApplicationPaletteChange to the windows
    // only, and Qt stops propagating palette changes to a widget with an
    // explicit palette. The panel therefore watches the application-wide event
    // itself to keep an active custom choice in step with the system.
    if (QCoreApplication* application = QCoreApplication::instance()) {
        application->installEventFilter(this);
    }

    connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
        Q_EMIT textEdited(editor_->toPlainText());
    });
}

SourceEditorWidget::~SourceEditorWidget()
{
    if (QCoreApplication* application = QCoreApplication::instance()) {
        application->removeEventFilter(this);
    }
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
        setEditorPalette(QPalette());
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
    setEditorPalette(applied);
}

void SourceEditorWidget::reapplyCustomColoursIfActive()
{
    // While custom colours are active the editor owns an explicit palette, so
    // a system switch has to be applied here; a partially set choice takes the
    // new default for its missing colour.
    if (applyingPalette_ || customColours_.isEmpty()) {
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

void SourceEditorWidget::setEditorPalette(const QPalette& palette)
{
    // setPalette is echoed as a PaletteChange event; the guard keeps the event
    // filter from applying the same change again in a loop.
    applyingPalette_ = true;
    editor_->setPalette(palette);
    applyingPalette_ = false;
}

QPlainTextEdit* SourceEditorWidget::editor() const noexcept
{
    return editor_;
}

QPalette SourceEditorWidget::defaultPalette() const noexcept
{
    return inheritedPalette();
}

void SourceEditorWidget::handleUrlDrop(const QList<QUrl>& urls)
{
    Q_EMIT urlsDropped(urls);
}

bool SourceEditorWidget::eventFilter(QObject* watched, QEvent* event)
{
    // A system light/dark switch changes the application palette. React to the
    // application-wide event (sent to the windows) and to the editor's own
    // palette change; an active choice is re-applied so a partial choice picks
    // up the new default.
    if (event->type() == QEvent::ApplicationPaletteChange
        || event->type() == QEvent::PaletteChange) {
        if (watched == editor_->window() || watched == editor_) {
            reapplyCustomColoursIfActive();
        }
        return false;
    }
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
