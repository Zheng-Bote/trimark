/**
 * SPDX-License-Identifier: Apache-2.0
 * @file MarkdownRenderer.cpp
 * @brief Implementation of the cmark-gfm based Markdown renderer.
 */
#include "core/MarkdownRenderer.hpp"

#include "core/LocalUrlRewriter.hpp"

#include <QByteArray>
#include <QFileInfo>

#include <cmark-gfm-core-extensions.h>
#include <cmark-gfm-extension_api.h>
#include <cmark-gfm.h>

#include <array>
#include <memory>
#include <mutex>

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

using ParserPtr = std::unique_ptr<cmark_parser, ParserDeleter>;
using NodePtr = std::unique_ptr<cmark_node, NodeDeleter>;
using HtmlPtr = std::unique_ptr<char, HtmlDeleter>;

constexpr int kRenderOptions = CMARK_OPT_DEFAULT | CMARK_OPT_VALIDATE_UTF8;

constexpr std::array<const char*, 5> kExtensionNames{
    "table", "strikethrough", "tasklist", "autolink", "tagfilter",
};

void ensureCoreExtensionsRegistered()
{
    static std::once_flag once;
    std::call_once(once, [] { cmark_gfm_core_extensions_ensure_registered(); });
}

} // namespace

namespace trimark::core {

QString MarkdownRenderer::render(const QString& markdown,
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

    HtmlPtr html(cmark_render_html(document.get(), kRenderOptions,
                                   cmark_parser_get_syntax_extensions(parser.get())));
    if (!html) {
        return {};
    }
    return QString::fromUtf8(html.get());
}

} // namespace trimark::core
