/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_outline.cpp
 * @brief Tests for the heading slug, the outline collection and the anchors.
 */
#include "core/MarkdownRenderer.hpp"
#include "core/Outline.hpp"
#include "core/RenderPipeline.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "extensions/FrontmatterExtension.hpp"

#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTest>

#include <memory>

using trimark::core::MarkdownRenderer;
using trimark::core::Outline;
using trimark::core::OutlineEntry;
using trimark::core::RenderResult;
using trimark::core::RenderedMarkdown;
using trimark::core::headingSlug;

namespace {

[[nodiscard]] RenderedMarkdown render(const QString& markdown)
{
    return MarkdownRenderer().render(markdown, QString(), QString());
}

[[nodiscard]] RenderResult renderWithFrontmatter(const QString& markdown)
{
    trimark::core::ExtensionRegistry registry;
    registry.registerPreprocessor(trimark::extensions::FrontmatterExtension::preprocessor());
    registry.registerPostprocessor(trimark::extensions::FrontmatterExtension::postprocessor());
    const std::shared_ptr<const trimark::core::RenderPipeline> pipeline = registry.createPipeline();

    trimark::ext::RenderInput input;
    input.markdown = markdown;
    input.documentPath = QStringLiteral("/docs/page.md");
    input.rootPath = QStringLiteral("/docs");
    return pipeline->render(input);
}

} // namespace

class TestOutline : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void slugsFollowGitHubRules();
    void collectsHeadingsInDocumentOrder();
    void collectsSetextAndNestedHeadings();
    void ignoresHashesInCodeBlocks();
    void reducesInlineMarkupToPlainText();
    void showsInlineHtmlAsText();
    void insertsUniqueAnchorsAsTheFirstChild();
    void slugsStayUniqueWhenNumberedHeadingsCollide();
    void anchorIdsNeedNoEscaping();
    void pipelineCarriesTheOutline();
    void frontmatterKeepsTheHeadingLines();
};

// document-outline AC-5: lower case, punctuation dropped, spaces hyphenated,
// umlauts kept, underscores kept and an empty result becomes `heading`.
void TestOutline::slugsFollowGitHubRules()
{
    QCOMPARE(headingSlug(QStringLiteral("Hello World")), QStringLiteral("hello-world"));
    QCOMPARE(headingSlug(QStringLiteral("Hello, World!")), QStringLiteral("hello-world"));
    QCOMPARE(headingSlug(QStringLiteral("Ärger & Co.")), QStringLiteral("ärger--co"));
    QCOMPARE(headingSlug(QStringLiteral("Under_score-1")), QStringLiteral("under_score-1"));
    QCOMPARE(headingSlug(QStringLiteral("C++ / C#")), QStringLiteral("c--c"));
    QCOMPARE(headingSlug(QStringLiteral("!!!")), QStringLiteral("heading"));
    QCOMPARE(headingSlug(QString()), QStringLiteral("heading"));
}

// document-outline AC-2: every ATX heading appears in document order with its
// level, its plain text and its 1-based source line.
void TestOutline::collectsHeadingsInDocumentOrder()
{
    const RenderedMarkdown rendered = render(QStringLiteral("# One\n"
                                                            "\n"
                                                            "text\n"
                                                            "\n"
                                                            "### Deep\n"
                                                            "\n"
                                                            "## Two\n"));

    const Outline expected{
        OutlineEntry{1, QStringLiteral("One"), QStringLiteral("user-content-one"), 1},
        OutlineEntry{3, QStringLiteral("Deep"), QStringLiteral("user-content-deep"), 5},
        OutlineEntry{2, QStringLiteral("Two"), QStringLiteral("user-content-two"), 7},
    };
    QCOMPARE(rendered.outline, expected);
}

// document-outline AC-2: setext headings, headings inside lists and block
// quotes are listed like the preview shows them.
void TestOutline::collectsSetextAndNestedHeadings()
{
    const RenderedMarkdown rendered = render(QStringLiteral("Setext One\n"
                                                            "==========\n"
                                                            "\n"
                                                            "> ## Quoted\n"
                                                            "\n"
                                                            "- ### Listed\n"));

    QCOMPARE(rendered.outline.size(), 3);
    QCOMPARE(rendered.outline.at(0).level, 1);
    QCOMPARE(rendered.outline.at(0).text, QStringLiteral("Setext One"));
    QCOMPARE(rendered.outline.at(0).line, 1);
    QCOMPARE(rendered.outline.at(1).level, 2);
    QCOMPARE(rendered.outline.at(1).text, QStringLiteral("Quoted"));
    QCOMPARE(rendered.outline.at(1).line, 4);
    QCOMPARE(rendered.outline.at(2).level, 3);
    QCOMPARE(rendered.outline.at(2).text, QStringLiteral("Listed"));
    QCOMPARE(rendered.outline.at(2).line, 6);
}

// document-outline AC-2: `#` lines in fenced and indented code are not headings.
void TestOutline::ignoresHashesInCodeBlocks()
{
    const RenderedMarkdown rendered = render(QStringLiteral("# Real\n"
                                                            "\n"
                                                            "```\n"
                                                            "# Not a heading\n"
                                                            "```\n"
                                                            "\n"
                                                            "    # Indented code\n"));

    QCOMPARE(rendered.outline.size(), 1);
    QCOMPARE(rendered.outline.first().text, QStringLiteral("Real"));
}

// document-outline AC-2: inline emphasis, code and link text become plain text.
void TestOutline::reducesInlineMarkupToPlainText()
{
    const RenderedMarkdown rendered =
        render(QStringLiteral("# *em* and **strong** and `code` and [link](#x)\n"));

    QCOMPARE(rendered.outline.size(), 1);
    QCOMPARE(rendered.outline.first().text,
             QStringLiteral("em and strong and code and link"));
}

// document-outline AC-6: inline HTML in a heading is shown as text in the
// outline, while the preview keeps omitting raw HTML.
void TestOutline::showsInlineHtmlAsText()
{
    const RenderedMarkdown rendered =
        render(QStringLiteral("# Hello <img src=x onerror=\"alert(1)\">\n"));

    QCOMPARE(rendered.outline.size(), 1);
    QVERIFY(rendered.outline.first().text.contains(QStringLiteral("<img")));
    QVERIFY(rendered.outline.first().text.contains(QStringLiteral("onerror")));
    QVERIFY(!rendered.html.contains(QStringLiteral("<img")));
    QVERIFY(!rendered.html.contains(QStringLiteral("onerror=")));
}

// document-outline AC-5: every heading carries the anchor as its first child;
// a repeated slug gets -1, -2 and the empty heading becomes `heading`.
void TestOutline::insertsUniqueAnchorsAsTheFirstChild()
{
    const RenderedMarkdown rendered =
        render(QStringLiteral("# Same\n\n# Same\n\n# Same\n\n# ???\n"));

    QCOMPARE(rendered.outline.size(), 4);
    QCOMPARE(rendered.outline.at(0).anchor, QStringLiteral("user-content-same"));
    QCOMPARE(rendered.outline.at(1).anchor, QStringLiteral("user-content-same-1"));
    QCOMPARE(rendered.outline.at(2).anchor, QStringLiteral("user-content-same-2"));
    QCOMPARE(rendered.outline.at(3).anchor, QStringLiteral("user-content-heading"));

    QVERIFY(rendered.html.contains(
        QStringLiteral("<h1><a id=\"user-content-same\" class=\"trimark-anchor\" "
                       "aria-hidden=\"true\"></a>Same</h1>")));
    QVERIFY(rendered.html.contains(QStringLiteral("<a id=\"user-content-same-1\"")));
}

// document-outline AC-5: a heading whose own slug already ends in a number
// cannot claim an id a duplicate counter would generate; every id stays unique
// (GitHub's github-slugger behaviour).
void TestOutline::slugsStayUniqueWhenNumberedHeadingsCollide()
{
    const auto anchorsOf = [](const RenderedMarkdown& rendered) {
        QStringList anchors;
        for (const OutlineEntry& entry : rendered.outline) {
            anchors.append(entry.anchor);
        }
        return anchors;
    };

    // `# Foo`, `# Foo 1`, `# Foo`: the third heading counts past the taken id.
    const RenderedMarkdown numberedMiddle =
        render(QStringLiteral("# Foo\n\n# Foo 1\n\n# Foo\n"));
    QCOMPARE(anchorsOf(numberedMiddle),
             QStringList({QStringLiteral("user-content-foo"), QStringLiteral("user-content-foo-1"),
                          QStringLiteral("user-content-foo-2")}));

    // `# Foo`, `# Foo`, `# Foo 1`: the duplicate gets `-1`, so the numbered
    // heading counts on from there.
    const RenderedMarkdown numberedLast =
        render(QStringLiteral("# Foo\n\n# Foo\n\n# Foo 1\n"));
    QCOMPARE(anchorsOf(numberedLast),
             QStringList({QStringLiteral("user-content-foo"), QStringLiteral("user-content-foo-1"),
                          QStringLiteral("user-content-foo-1-1")}));

    for (const RenderedMarkdown& rendered : {numberedMiddle, numberedLast}) {
        const QStringList anchors = anchorsOf(rendered);
        QCOMPARE(QSet<QString>(anchors.begin(), anchors.end()).size(), anchors.size());
        for (const QString& anchor : anchors) {
            QVERIFY(rendered.html.contains(QStringLiteral("<a id=\"") + anchor + QLatin1Char('"')));
        }
    }
}

// document-outline AC-6: an anchor id consists only of letters, digits, `-`
// and `_` after the prefix, so it needs no escaping.
void TestOutline::anchorIdsNeedNoEscaping()
{
    const RenderedMarkdown rendered = render(
        QStringLiteral("# </script><img src=x onerror=alert(1)>\n"
                       "# Ümlaut & Sonderzeichen: „Zitat“\n"));

    static const QRegularExpression safeId(
        QStringLiteral("^user-content-[\\p{L}\\p{N}_-]+$"));
    QVERIFY(safeId.match(rendered.outline.at(0).anchor).hasMatch());
    QVERIFY(safeId.match(rendered.outline.at(1).anchor).hasMatch());
    QVERIFY(!rendered.outline.at(0).anchor.contains(QLatin1Char('<')));
    QVERIFY(!rendered.html.contains(QStringLiteral("<img")));
}

// document-outline AC-7: the pipeline result carries the outline collected on
// the render side, together with the HTML.
void TestOutline::pipelineCarriesTheOutline()
{
    const RenderResult result = renderWithFrontmatter(QStringLiteral("# A\n\n## B\n"));

    QCOMPARE(result.outline.size(), 2);
    QCOMPARE(result.outline.at(0).text, QStringLiteral("A"));
    QCOMPARE(result.outline.at(1).text, QStringLiteral("B"));
    QVERIFY(result.html.contains(QStringLiteral("user-content-a")));
}

// document-outline AC-4: a document with front matter lists no YAML line, and
// the body heading keeps its source line number.
void TestOutline::frontmatterKeepsTheHeadingLines()
{
    const RenderResult result = renderWithFrontmatter(QStringLiteral("---\n"
                                                                     "title: Hello\n"
                                                                     "tags:\n"
                                                                     "  - one\n"
                                                                     "---\n"
                                                                     "\n"
                                                                     "# Body\n"));

    QCOMPARE(result.outline.size(), 1);
    QCOMPARE(result.outline.first().text, QStringLiteral("Body"));
    QCOMPARE(result.outline.first().line, 7);
    QCOMPARE(result.outline.first().anchor, QStringLiteral("user-content-body"));
}

QTEST_MAIN(TestOutline)
#include "tst_outline.moc"
