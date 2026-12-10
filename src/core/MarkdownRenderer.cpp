/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MarkdownRenderer.cpp
 * @brief Implementation of the cmark-gfm based Markdown renderer.
 */
#include "core/MarkdownRenderer.hpp"

#include "core/LocalUrlRewriter.hpp"

#include <QByteArray>
#include <QFileInfo>
#include <QHash>
#include <QSet>

#include <cmark-gfm-core-extensions.h>
#include <cmark-gfm-extension_api.h>
#include <cmark-gfm.h>

#include <array>
#include <memory>
#include <mutex>
#include <utility>

namespace {

struct ParserDeleter {
    void operator()(cmark_parser* parser) const noexcept
    {
        if (parser != nullptr) {
            cmark_parser_free(parser);
        }
    }
};

struct NodeDeleter {
    void operator()(cmark_node* node) const noexcept
    {
        if (node != nullptr) {
            cmark_node_free(node);
        }
    }
};

struct HtmlDeleter {
    void operator()(char* html) const noexcept
    {
        if (html != nullptr) {
            cmark_get_default_mem_allocator()->free(html);
        }
    }
};

struct IterDeleter {
    void operator()(cmark_iter* iterator) const noexcept
    {
        if (iterator != nullptr) {
            cmark_iter_free(iterator);
        }
    }
};

using ParserPtr = std::unique_ptr<cmark_parser, ParserDeleter>;
using NodePtr = std::unique_ptr<cmark_node, NodeDeleter>;
using HtmlPtr = std::unique_ptr<char, HtmlDeleter>;
using IterPtr = std::unique_ptr<cmark_iter, IterDeleter>;

constexpr int kRenderOptions = CMARK_OPT_DEFAULT | CMARK_OPT_VALIDATE_UTF8;

constexpr std::array<const char*, 5> kExtensionNames{
    "table", "strikethrough", "tasklist", "autolink", "tagfilter",
};

void ensureCoreExtensionsRegistered()
{
    static std::once_flag once;
    std::call_once(once, [] { cmark_gfm_core_extensions_ensure_registered(); });
}

/** @brief Appends the literal text of @p node and its descendants to @p text. */
void appendInlineText(cmark_node* node, QString& text)
{
    for (cmark_node* child = cmark_node_first_child(node); child != nullptr;
         child = cmark_node_next(child)) {
        switch (cmark_node_get_type(child)) {
        case CMARK_NODE_TEXT:
        case CMARK_NODE_CODE:
        case CMARK_NODE_HTML_INLINE: {
            const char* literal = cmark_node_get_literal(child);
            if (literal != nullptr) {
                text += QString::fromUtf8(literal);
            }
            break;
        }
        case CMARK_NODE_SOFTBREAK:
        case CMARK_NODE_LINEBREAK:
            text += QLatin1Char(' ');
            break;
        default:
            appendInlineText(child, text);
            break;
        }
    }
}

/** @brief Heading text with every whitespace run collapsed and the ends trimmed. */
[[nodiscard]] QString simplifyWhitespace(const QString& text)
{
    QString result;
    result.reserve(text.size());
    bool pendingSpace = false;
    for (const QChar character : text) {
        if (character.isSpace()) {
            pendingSpace = !result.isEmpty();
            continue;
        }
        if (pendingSpace) {
            result.append(QLatin1Char(' '));
            pendingSpace = false;
        }
        result.append(character);
    }
    return result;
}

/**
 * @brief Slug for the next heading, unique across the document.
 *
 * The first occurrence keeps its slug; later ones get `-1`, `-2`, … as long as
 * the candidate is still unused, so a heading that already ends in `-1` (or a
 * numbered `# Foo 1`) cannot make two headings share one id.
 */
[[nodiscard]] QString uniqueSlug(QHash<QString, int>& occurrences, QSet<QString>& used,
                                 const QString& text)
{
    const QString base = trimark::core::headingSlug(QStringView(text));
    QString candidate = base;
    int suffix = occurrences.value(base, 0);
    while (used.contains(candidate)) {
        ++suffix;
        candidate = base + QLatin1Char('-') + QString::number(suffix);
    }
    occurrences.insert(base, suffix);
    used.insert(candidate);
    return candidate;
}

/** @brief Inserts the anchor as the first child of @p heading. */
void insertAnchor(cmark_node* heading, const QString& slug)
{
    const QString literal = QStringLiteral("<a id=\"user-content-")
                            + slug
                            + QStringLiteral("\" class=\"trimark-anchor\" "
                                             "aria-hidden=\"true\"></a>");
    const QByteArray onEnter = literal.toUtf8();
    cmark_node* anchor = cmark_node_new(CMARK_NODE_CUSTOM_INLINE);
    if (anchor == nullptr) {
        return;
    }
    cmark_node_set_on_enter(anchor, onEnter.constData());
    cmark_node_set_on_exit(anchor, "");

    cmark_node* first = cmark_node_first_child(heading);
    if (first != nullptr) {
        cmark_node_insert_before(first, anchor);
    } else {
        cmark_node_append_child(heading, anchor);
    }
}

/** @brief Collects the headings of @p document and anchors them in place. */
[[nodiscard]] trimark::core::Outline collectOutline(cmark_node* document)
{
    trimark::core::Outline outline;
    QHash<QString, int> occurrences;
    QSet<QString> used;

    IterPtr iterator(cmark_iter_new(document));
    if (!iterator) {
        return outline;
    }
    while (cmark_iter_next(iterator.get()) != CMARK_EVENT_DONE) {
        cmark_node* node = cmark_iter_get_node(iterator.get());
        if (node == nullptr || cmark_iter_get_event_type(iterator.get()) != CMARK_EVENT_ENTER
            || cmark_node_get_type(node) != CMARK_NODE_HEADING) {
            continue;
        }

        QString text;
        appendInlineText(node, text);
        trimark::core::OutlineEntry entry;
        entry.level = cmark_node_get_heading_level(node);
        entry.text = simplifyWhitespace(text);
        const QString slug = uniqueSlug(occurrences, used, entry.text);
        entry.anchor = QStringLiteral("user-content-") + slug;
        entry.line = cmark_node_get_start_line(node);
        insertAnchor(node, slug);
        outline.append(entry);
    }
    return outline;
}

} // namespace

namespace trimark::core {

RenderedMarkdown MarkdownRenderer::render(const QString& markdown,
                                          const QString& documentPath,
                                          const QString& rootPath) const
{
    ensureCoreExtensionsRegistered();

    ParserPtr parser(cmark_parser_new(kRenderOptions));
    if (!parser) {
        return {};
    }

    for (const char* name : kExtensionNames) {
        cmark_syntax_extension* extension = cmark_find_syntax_extension(name);
        if (extension != nullptr) {
            cmark_parser_attach_syntax_extension(parser.get(), extension);
        }
    }

    const QByteArray utf8 = markdown.toUtf8();
    cmark_parser_feed(parser.get(), utf8.constData(), static_cast<size_t>(utf8.size()));

    NodePtr document(cmark_parser_finish(parser.get()));
    if (!document) {
        return {};
    }

    // An empty path yields an empty document directory so nothing resolves
    // against the process working directory.
    const QString documentDir = documentPath.isEmpty() ? QString()
                                                       : QFileInfo(documentPath).absolutePath();
    LocalUrlRewriter::rewrite(document.get(), {documentDir, rootPath});

    // The same AST pass collects the headings and anchors them, so the preview
    // and the outline cannot disagree and the GUI thread parses nothing.
    RenderedMarkdown rendered;
    rendered.outline = collectOutline(document.get());

    HtmlPtr html(cmark_render_html(document.get(), kRenderOptions,
                                   cmark_parser_get_syntax_extensions(parser.get())));
    if (!html) {
        return {};
    }
    rendered.html = QString::fromUtf8(html.get());
    return rendered;
}

} // namespace trimark::core
