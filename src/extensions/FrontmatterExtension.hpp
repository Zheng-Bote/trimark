/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FrontmatterExtension.hpp
 * @brief Built-in YAML front matter support for the Markdown render pipeline.
 */
#pragma once

#include "core/extensions/IHtmlPostprocessor.hpp"
#include "core/extensions/IMarkdownPreprocessor.hpp"

#include <QString>
#include <QStringList>
#include <QStringView>

#include <memory>
#include <optional>

namespace trimark::extensions {

/** @brief YAML front matter found at the very start of a document. */
struct FrontmatterBlock {
    /** @brief Lines between the opening and the closing delimiter, verbatim. */
    QStringList lines;
    /** @brief Offset of the first character after the closing delimiter line. */
    qsizetype bodyStart{0};
};

/**
 * @brief Splits a document into its front matter block and the Markdown body.
 *
 * The text is expected to be UTF-8 decoded, BOM-free and normalised to `\n`, as
 * TextCodec delivers it. The first line must be exactly `---`; the block ends
 * at the first later line that is exactly `---` or `...`. A document without
 * such a closing line, or with `---` anywhere but on the first line, has no
 * front matter and @p markdown stays unchanged.
 */
[[nodiscard]] std::optional<FrontmatterBlock> splitFrontmatter(QStringView markdown);

/**
 * @brief The collapsed `details` block for @p block, all text HTML-escaped.
 *
 * Simple `key: value` lines become a table; every other line (lists, nested
 * maps, block scalars, comments) goes verbatim into a monospace block. Quoted
 * simple values lose their matching single or double quotes.
 */
[[nodiscard]] QString frontmatterHtml(const FrontmatterBlock& block);

/**
 * @brief Built-in front matter extension: a pre- and a post-processor.
 *
 * The pre-processor removes the block before cmark-gfm sees it, so Markdown
 * never turns the closing delimiter into a setext heading. The post-processor
 * re-runs the detection on the original document and puts the escaped block in
 * front of the rendered body. Both stages are stateless and thread-safe: they
 * only read their arguments and the immutable render input, which the render
 * pool allows.
 *
 * IMarkdownPreprocessor and IHtmlPostprocessor declare process() with the same
 * signature, so one C++ object cannot tell the two stages apart in a single
 * override. The extension therefore publishes one object per stage; both share
 * the helpers above.
 */
class FrontmatterExtension final {
public:
    FrontmatterExtension() = delete;
    FrontmatterExtension(const FrontmatterExtension&) = delete;
    FrontmatterExtension& operator=(const FrontmatterExtension&) = delete;
    ~FrontmatterExtension() = delete;

    /** @brief Stateless stage that removes the block from the Markdown. */
    class Preprocessor final : public ext::IMarkdownPreprocessor {
    public:
        Preprocessor() = default;
        ~Preprocessor() override = default;

        [[nodiscard]] QString id() const override;
        [[nodiscard]] QString process(QString markdown,
                                      const ext::RenderInput& input) const override;
    };

    /** @brief Stateless stage that puts the escaped block in front of the html. */
    class Postprocessor final : public ext::IHtmlPostprocessor {
    public:
        Postprocessor() = default;
        ~Postprocessor() override = default;

        [[nodiscard]] QString id() const override;
        [[nodiscard]] QString process(QString html, const ext::RenderInput& input) const override;
    };

    /** @brief A new pre-processor for the render pipeline. */
    [[nodiscard]] static std::shared_ptr<const ext::IMarkdownPreprocessor> preprocessor();
    /** @brief A new post-processor for the render pipeline. */
    [[nodiscard]] static std::shared_ptr<const ext::IHtmlPostprocessor> postprocessor();
};

} // namespace trimark::extensions
