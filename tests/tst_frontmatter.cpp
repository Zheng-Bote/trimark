/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_frontmatter.cpp
 * @brief Tests for front matter detection, stripping and the escaped block.
 */
#include "core/TextCodec.hpp"
#include "core/MarkdownRenderer.hpp"
#include "extensions/FrontmatterExtension.hpp"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QTest>

#include <memory>
#include <optional>

using trimark::core::TextCodec;
using trimark::ext::RenderInput;
using trimark::extensions::FrontmatterBlock;
using trimark::extensions::FrontmatterExtension;
using trimark::extensions::splitFrontmatter;

namespace {

[[nodiscard]] RenderInput inputFor(const QString& markdown)
{
    RenderInput input;
    input.markdown = markdown;
    input.documentPath = QStringLiteral("/docs/page.md");
    input.rootPath = QStringLiteral("/docs");
    return input;
}

[[nodiscard]] QString preprocessed(const QString& markdown)
{
    return FrontmatterExtension::Preprocessor().process(markdown, inputFor(markdown));
}

[[nodiscard]] QString postprocessed(const QString& markdown, const QString& html)
{
    return FrontmatterExtension::Postprocessor().process(html, inputFor(markdown));
}

} // namespace

class TestFrontmatter : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void detectsBlockClosedByDashes();
    void detectsBlockClosedByDots();
    void requiresTheDelimiterOnTheFirstLine();
    void requiresAClosingDelimiter();
    void acceptsEmptyFrontmatter();
    void keepsOtherLinesInTheirOrder();
    void stripsMatchingQuotesFromSimpleValues();
    void escapesHtmlInGeneratedText();
    void preprocessorRemovesOnlyTheBlock();
    void preprocessorKeepsLineNumbers();
    void preprocessorKeepsTheRenderedHtml();
    void postprocessorPrependsTheBlockToTheBody();
    void detectsTheBlockAfterTextCodecNormalisation();
    void ignoresDelimitersInsideALaterFence();
    void rejectsAHugeUnterminatedBlock();
    void leavesPlainDocumentsUntouched();
};

// preview-polish AC-1: a document starting with `---` and a later `---` line
// carries front matter; the lines in between belong to the block.
void TestFrontmatter::detectsBlockClosedByDashes()
{
    const QString document = QStringLiteral("---\ntitle: Hello\n---\n\n# Body\n");

    const std::optional<FrontmatterBlock> block = splitFrontmatter(document);
    QVERIFY(block.has_value());
    QCOMPARE(block->lines, QStringList({QStringLiteral("title: Hello")}));
    QCOMPARE(document.sliced(block->bodyStart), QStringLiteral("\n# Body\n"));
}

// preview-polish AC-1: `...` is the second valid closing delimiter.
void TestFrontmatter::detectsBlockClosedByDots()
{
    const QString document = QStringLiteral("---\ntitle: Hello\n...\n# Body\n");

    const std::optional<FrontmatterBlock> block = splitFrontmatter(document);
    QVERIFY(block.has_value());
    QCOMPARE(block->lines, QStringList({QStringLiteral("title: Hello")}));
    QCOMPARE(document.sliced(block->bodyStart), QStringLiteral("# Body\n"));
}

// preview-polish AC-1: a document with `---` anywhere but the first line has no
// front matter and renders exactly as before.
void TestFrontmatter::requiresTheDelimiterOnTheFirstLine()
{
    QVERIFY(!splitFrontmatter(QStringLiteral("# Title\n---\nkey: value\n---\n")).has_value());
    QVERIFY(!splitFrontmatter(QStringLiteral("\n---\nkey: value\n---\n")).has_value());
    QVERIFY(!splitFrontmatter(QStringLiteral(" ---\nkey: value\n---\n")).has_value());
    QVERIFY(!splitFrontmatter(QStringLiteral("---not-a-delimiter\nkey: value\n---\n")).has_value());
}

// preview-polish AC-1: without a closing `---` or `...` line the document has
// no front matter.
void TestFrontmatter::requiresAClosingDelimiter()
{
    QVERIFY(!splitFrontmatter(QStringLiteral("---\ntitle: Hello\n# Body\n")).has_value());
    QVERIFY(!splitFrontmatter(QStringLiteral("---\ntitle: Hello\n")).has_value());
    QVERIFY(!splitFrontmatter(QStringLiteral("---")).has_value());
    QVERIFY(!splitFrontmatter(QString()).has_value());
}

// preview-polish AC-1: an empty block between the delimiters is valid and has
// neither a table nor a monospace block.
void TestFrontmatter::acceptsEmptyFrontmatter()
{
    const QString document = QStringLiteral("---\n---\n# Body\n");

    const std::optional<FrontmatterBlock> block = splitFrontmatter(document);
    QVERIFY(block.has_value());
    QVERIFY(block->lines.isEmpty());
    QCOMPARE(document.sliced(block->bodyStart), QStringLiteral("# Body\n"));

    const QString html = frontmatterHtml(*block);
    QVERIFY(html.contains(QStringLiteral("<summary>Front matter</summary>")));
    QVERIFY(!html.contains(QStringLiteral("<table")));
    QVERIFY(!html.contains(QStringLiteral("<pre")));
}

// preview-polish AC-1: top-level key/value lines become table rows; nested
// lines, lists and comments keep their order in the monospace block.
void TestFrontmatter::keepsOtherLinesInTheirOrder()
{
    const QString markdown = QStringLiteral("---\n"
                                            "title: TriMark\n"
                                            "tags:\n"
                                            "  - markdown\n"
                                            "  - preview\n"
                                            "# a comment\n"
                                            "description: |\n"
                                            "  two lines\n"
                                            "draft: false\n"
                                            "---\n");

    const QString html = postprocessed(markdown, QString());
    QVERIFY(html.startsWith(QStringLiteral("<details class=\"trimark-frontmatter\">")));
    QVERIFY(html.contains(QStringLiteral("<tr><th>title</th><td>TriMark</td></tr>")));
    QVERIFY(html.contains(QStringLiteral("<tr><th>draft</th><td>false</td></tr>")));

    const qsizetype pre = html.indexOf(QStringLiteral("<pre>"));
    QVERIFY(pre > 0);
    QCOMPARE(html.mid(pre),
             QStringLiteral("<pre>tags:\n  - markdown\n  - preview\n# a comment\n"
                            "description: |\n  two lines</pre></details>"));
}

// preview-polish AC-1: matching single or double quotes around a simple value
// are shown without the quotes.
void TestFrontmatter::stripsMatchingQuotesFromSimpleValues()
{
    const QString markdown = QStringLiteral("---\n"
                                            "title: \"Quoted title\"\n"
                                            "single: 'plain'\n"
                                            "unbalanced: \"open\n"
                                            "---\n");

    const QString html = postprocessed(markdown, QString());
    QVERIFY(html.contains(QStringLiteral("<tr><th>title</th><td>Quoted title</td></tr>")));
    QVERIFY(html.contains(QStringLiteral("<tr><th>single</th><td>plain</td></tr>")));
    QVERIFY(html.contains(QStringLiteral("<tr><th>unbalanced</th><td>&quot;open</td></tr>")));
}

// preview-polish AC-6: the block is built from escaped text only, so a document
// cannot inject markup through its front matter.
void TestFrontmatter::escapesHtmlInGeneratedText()
{
    const QString markdown = QStringLiteral("---\n"
                                            "title: <script>alert(1)</script>\n"
                                            "image: <img onerror=\"alert(2)\">\n"
                                            "nested:\n"
                                            "  - <script>alert(3)</script>\n"
                                            "---\n");

    const QString html = postprocessed(markdown, QString());
    QVERIFY(!html.contains(QStringLiteral("<script>")));
    QVERIFY(!html.contains(QStringLiteral("<img")));
    QVERIFY(html.contains(
        QStringLiteral("<td>&lt;script&gt;alert(1)&lt;/script&gt;</td>")));
    QVERIFY(html.contains(
        QStringLiteral("<td>&lt;img onerror=&quot;alert(2)&quot;&gt;</td>")));
    QVERIFY(html.contains(QStringLiteral("<pre>nested:\n  - &lt;script&gt;alert(3)"
                                         "&lt;/script&gt;</pre>")));
}

// preview-polish AC-1: the pre-processor replaces the block by empty lines, so
// cmark-gfm never sees it, every body line keeps its source line number and the
// document text itself stays untouched.
void TestFrontmatter::preprocessorRemovesOnlyTheBlock()
{
    const QString markdown = QStringLiteral("---\ntitle: Hello\n---\n\n# Body\n");
    QCOMPARE(preprocessed(markdown), QStringLiteral("\n\n\n\n# Body\n"));
    QCOMPARE(markdown, QStringLiteral("---\ntitle: Hello\n---\n\n# Body\n"));
}

// document-outline AC-4: the block is replaced by as many empty lines as it had
// (delimiters included), so every body line keeps its source line number.
void TestFrontmatter::preprocessorKeepsLineNumbers()
{
    const QString markdown = QStringLiteral("---\n"
                                            "title: Hello\n"
                                            "tags:\n"
                                            "  - one\n"
                                            "---\n"
                                            "\n"
                                            "# Heading\n");
    const QString result = preprocessed(markdown);
    QCOMPARE(result.count(QLatin1Char('\n')), markdown.count(QLatin1Char('\n')));
    QCOMPARE(result.section(QLatin1Char('\n'), 6, 6), QStringLiteral("# Heading"));
}

// document-outline AC-4: the leading empty lines never change what cmark-gfm
// renders, so the preview HTML is exactly the body HTML.
void TestFrontmatter::preprocessorKeepsTheRenderedHtml()
{
    const QString markdown = QStringLiteral("---\ntitle: Hello\n---\n\n# Body\n\nText\n");
    const trimark::core::MarkdownRenderer renderer;
    const QString body = QStringLiteral("\n# Body\n\nText\n");

    QCOMPARE(renderer.render(preprocessed(markdown), QString(), QString()).html,
             renderer.render(body, QString(), QString()).html);
}

// preview-polish AC-1: the post-processor runs the detection on the original
// document and puts the block in front of the rendered body.
void TestFrontmatter::postprocessorPrependsTheBlockToTheBody()
{
    const QString markdown = QStringLiteral("---\ntitle: Hello\n---\n\n# Body\n");
    const QString html = QStringLiteral("<h1>Body</h1>\n");

    const QString result = postprocessed(markdown, html);
    QVERIFY(result.endsWith(html));
    QVERIFY(result.startsWith(QStringLiteral("<details class=\"trimark-frontmatter\">")));
    QVERIFY(result.contains(QStringLiteral("<summary>Front matter</summary>")));
}

// preview-polish AC-1: a CRLF document is detected after TextCodec removed the
// line endings, and a UTF-8 BOM is gone too, so the first line is exactly `---`.
void TestFrontmatter::detectsTheBlockAfterTextCodecNormalisation()
{
    const QByteArray bytes("---\r\ntitle: Hello\r\n---\r\n# Body\r\n");
    const auto decoded = TextCodec::decode(bytes);
    QVERIFY(decoded.has_value());

    const std::optional<FrontmatterBlock> block = splitFrontmatter(decoded->text);
    QVERIFY(block.has_value());
    QCOMPARE(block->lines, QStringList({QStringLiteral("title: Hello")}));
    QCOMPARE(preprocessed(decoded->text), QStringLiteral("\n\n\n# Body\n"));

    const QByteArray withBom = QByteArray::fromHex("efbbbf") + bytes;
    const auto bomDecoded = TextCodec::decode(withBom);
    QVERIFY(bomDecoded.has_value());
    QVERIFY(bomDecoded->format.hasBom);
    QVERIFY(bomDecoded->text.startsWith(QStringLiteral("---")));

    const std::optional<FrontmatterBlock> bomBlock = splitFrontmatter(bomDecoded->text);
    QVERIFY(bomBlock.has_value());
    QCOMPARE(bomBlock->lines, QStringList({QStringLiteral("title: Hello")}));
    QCOMPARE(preprocessed(bomDecoded->text), QStringLiteral("\n\n\n# Body\n"));
}

// preview-polish AC-1: the first closing delimiter ends the block; a `---` that
// only appears inside a fenced code block later in the body stays untouched.
void TestFrontmatter::ignoresDelimitersInsideALaterFence()
{
    const QString markdown = QStringLiteral("---\n"
                                            "title: Hello\n"
                                            "---\n"
                                            "\n"
                                            "```\n"
                                            "---\n"
                                            "```\n");

    const std::optional<FrontmatterBlock> block = splitFrontmatter(markdown);
    QVERIFY(block.has_value());
    QCOMPARE(block->lines, QStringList({QStringLiteral("title: Hello")}));
    QCOMPARE(markdown.sliced(block->bodyStart), QStringLiteral("\n```\n---\n```\n"));
    QCOMPARE(preprocessed(markdown), QStringLiteral("\n\n\n\n```\n---\n```\n"));
}

// preview-polish AC-1: a huge document that opens with `---` and never closes
// the block has no front matter, so both stages leave it untouched. (The scan
// is allocation-free by construction; Qt's own string storage bypasses
// operator new, so the absence of copies is not measurable from a test.)
void TestFrontmatter::rejectsAHugeUnterminatedBlock()
{
    QString document = QStringLiteral("---\n");
    document.reserve(200000 * 32);
    for (int index = 0; index < 200000; ++index) {
        document += QStringLiteral("line %1: value\n").arg(index);
    }
    QVERIFY(!document.endsWith(QStringLiteral("---\n")));

    QVERIFY(!splitFrontmatter(document).has_value());
    QCOMPARE(preprocessed(document), document);
    QCOMPARE(postprocessed(document, QStringLiteral("<p>body</p>")),
             QStringLiteral("<p>body</p>"));
}

// preview-polish AC-1: documents without front matter pass through both stages
// unchanged.
void TestFrontmatter::leavesPlainDocumentsUntouched()
{
    const QString markdown = QStringLiteral("# Title\n\n---\n\nkey: value\n");
    QCOMPARE(preprocessed(markdown), markdown);
    QCOMPARE(postprocessed(markdown, QStringLiteral("<h1>Title</h1>")),
             QStringLiteral("<h1>Title</h1>"));
}

QTEST_GUILESS_MAIN(TestFrontmatter)
#include "tst_frontmatter.moc"
