/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_markdownrenderer.cpp
 * @brief Tests for GitHub-Flavored Markdown rendering and safe mode.
 */
#include "core/MarkdownRenderer.hpp"

#include "TestFiles.hpp"

#include <QDir>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

using trimark::core::MarkdownRenderer;

namespace {

[[nodiscard]] QString render(const QString& markdown,
                             const QString& documentPath = QStringLiteral("/tmp/doc.md"),
                             const QString& rootPath = QStringLiteral("/tmp"))
{
    const MarkdownRenderer renderer;
    return renderer.render(markdown, documentPath, rootPath).html;
}

} // namespace

class TestMarkdownRenderer : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void rendersHeadingsAndEmphasis();
    void rendersStrikethrough();
    void rendersFencedCodeWithLanguageClass();
    void rendersIndentedCode();
    void rendersTables();
    void rendersTaskLists();
    void rendersBlockQuotes();
    void rendersLinksAndAutolinks();
    void rendersHorizontalRules();
    void rendersNestedLists();
    void rendersLocalImages();
    void filtersScriptTags();
    void filtersIframeAndStyleTags();
    void dropsEventHandlerAttributes();
    void emptiesJavascriptLinks();
    void emptiesRemoteImages();
    void rewritesLocalMarkdownLinks();
    void emptiesEscapingLinks();
};

// mvp-reader-1-core AC-1: headings, emphasis and strong emphasis produce GFM HTML.
void TestMarkdownRenderer::rendersHeadingsAndEmphasis()
{
    const QString html = render(QStringLiteral("# Title\n\n*em* and **strong**\n"));
    QVERIFY(html.contains(QStringLiteral("<h1")));
    QVERIFY(html.contains(QStringLiteral("<em>em</em>")));
    QVERIFY(html.contains(QStringLiteral("<strong>strong</strong>")));
}

// mvp-reader-1-core AC-1: the strikethrough extension renders ~~text~~ as <del>.
void TestMarkdownRenderer::rendersStrikethrough()
{
    const QString html = render(QStringLiteral("~~gone~~\n"));
    QVERIFY(html.contains(QStringLiteral("<del>gone</del>")));
}

// mvp-reader-1-core AC-1: fenced code carries the language-<x> class.
void TestMarkdownRenderer::rendersFencedCodeWithLanguageClass()
{
    const QString html = render(QStringLiteral("```cpp\nint value = 1;\n```\n"));
    QVERIFY(html.contains(QStringLiteral("<pre><code class=\"language-cpp\">")));
}

// mvp-reader-1-core AC-1: indented code blocks render as pre/code.
void TestMarkdownRenderer::rendersIndentedCode()
{
    const QString html = render(QStringLiteral("    indented code\n"));
    QVERIFY(html.contains(QStringLiteral("<pre><code>")));
}

// mvp-reader-1-core AC-1: the table extension renders table, header and body cells.
void TestMarkdownRenderer::rendersTables()
{
    const QString html = render(
        QStringLiteral("| A | B |\n|---|---|\n| 1 | 2 |\n"));
    QVERIFY(html.contains(QStringLiteral("<table>")));
    QVERIFY(html.contains(QStringLiteral("<th")));
    QVERIFY(html.contains(QStringLiteral("<td")));
}

// mvp-reader-1-core AC-1: task lists render disabled checkboxes with checked state.
void TestMarkdownRenderer::rendersTaskLists()
{
    const QString html = render(QStringLiteral("- [x] done\n- [ ] todo\n"));
    QVERIFY(html.contains(QStringLiteral("type=\"checkbox\"")));
    QVERIFY(html.contains(QStringLiteral("checked")));
}

// mvp-reader-1-core AC-1: block quotes render as <blockquote>.
void TestMarkdownRenderer::rendersBlockQuotes()
{
    const QString html = render(QStringLiteral("> quoted text\n"));
    QVERIFY(html.contains(QStringLiteral("<blockquote>")));
}

// mvp-reader-1-core AC-1: inline links and GFM autolinks render as anchors.
void TestMarkdownRenderer::rendersLinksAndAutolinks()
{
    const QString inlineLink = render(QStringLiteral("[TriMark](https://example.com)\n"));
    QVERIFY(inlineLink.contains(QStringLiteral("<a href=\"https://example.com\">")));

    const QString bareLink = render(QStringLiteral("Visit https://example.org now\n"));
    QVERIFY(bareLink.contains(QStringLiteral("<a href=\"https://example.org\">")));
}

// mvp-reader-1-core AC-1: horizontal rules render as <hr />.
void TestMarkdownRenderer::rendersHorizontalRules()
{
    const QString html = render(QStringLiteral("above\n\n---\n\nbelow\n"));
    QVERIFY(html.contains(QStringLiteral("<hr")));
}

// mvp-reader-1-core AC-1: nested lists render nested <ul> elements.
void TestMarkdownRenderer::rendersNestedLists()
{
    const QString html = render(QStringLiteral("- outer\n  - inner\n"));
    const qsizetype first = html.indexOf(QStringLiteral("<ul>"));
    const qsizetype second = html.indexOf(QStringLiteral("<ul>"), first + 1);
    QVERIFY(first >= 0);
    QVERIFY(second > first);
}

// mvp-reader-1-core AC-5: an image in a document sub-directory is rewritten to trimark://doc/img.
void TestMarkdownRenderer::rendersLocalImages()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString documentDir = dir.filePath(QStringLiteral("docs"));
    QVERIFY(QDir().mkpath(documentDir + QStringLiteral("/images")));
    QVERIFY(trimark::test::writePng(documentDir + QStringLiteral("/images/logo.png")));

    const QString html = render(QStringLiteral("![logo](images/logo.png)\n"),
                                documentDir + QStringLiteral("/page.md"), dir.path());
    QVERIFY(html.contains(QStringLiteral("<img")));
    QVERIFY(html.contains(QStringLiteral("src=\"trimark://doc/img?path=")));
}

// mvp-reader-1-core AC-2: raw <script> tags never reach the rendered output.
void TestMarkdownRenderer::filtersScriptTags()
{
    const QString html = render(QStringLiteral("<script>alert(1)</script>\n"));
    QVERIFY(!html.contains(QStringLiteral("<script")));
    QVERIFY(!html.contains(QStringLiteral("alert(1)")));
}

// mvp-reader-1-core AC-2: <iframe> and <style> tags are filtered by safe mode.
void TestMarkdownRenderer::filtersIframeAndStyleTags()
{
    const QString iframe = render(QStringLiteral("<iframe src=\"https://evil\"></iframe>\n"));
    QVERIFY(!iframe.contains(QStringLiteral("<iframe")));

    const QString style = render(QStringLiteral("<style>body{display:none}</style>\n"));
    QVERIFY(!style.contains(QStringLiteral("<style")));
}

// mvp-reader-1-core AC-2: event-handler attributes on raw HTML never reach the output.
void TestMarkdownRenderer::dropsEventHandlerAttributes()
{
    const QString html = render(QStringLiteral("<img src=\"x\" onerror=\"alert(1)\">\n"));
    QVERIFY(!html.contains(QStringLiteral("onerror")));
}

// mvp-reader-1-core AC-2: javascript: link targets are emptied.
void TestMarkdownRenderer::emptiesJavascriptLinks()
{
    QString html = render(QStringLiteral("[click](javascript:alert(1))\n"));
    html.remove(QStringLiteral("<!-- raw HTML omitted -->"));
    QVERIFY(!html.contains(QStringLiteral("javascript:")));
    QVERIFY(html.contains(QStringLiteral("<a href=\"\">")));
}

// mvp-reader-1-core AC-5: remote images are refused, leaving an empty source.
void TestMarkdownRenderer::emptiesRemoteImages()
{
    const QString html = render(QStringLiteral("![remote](https://example.com/a.png)\n"));
    QVERIFY(!html.contains(QStringLiteral("https://example.com/a.png")));
    QVERIFY(html.contains(QStringLiteral("src=\"\"")));
}

// mvp-reader-1-core AC-6: a local Markdown link inside the opened root becomes trimark://doc/link.
void TestMarkdownRenderer::rewritesLocalMarkdownLinks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString rootPath = dir.filePath(QStringLiteral("root"));
    const QString documentDir = rootPath + QStringLiteral("/docs");
    QVERIFY(QDir().mkpath(documentDir));
    QVERIFY(trimark::test::writeFile(documentDir + QStringLiteral("/other.md"),
                                     QByteArray("# other\n")));

    const QString html = render(QStringLiteral("[other](other.md)\n"),
                                documentDir + QStringLiteral("/page.md"), rootPath);
    QVERIFY(html.contains(QStringLiteral("href=\"trimark://doc/link?path=")));
}

// mvp-reader-1-core AC-6: a link that leaves the opened root is emptied.
void TestMarkdownRenderer::emptiesEscapingLinks()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString rootPath = dir.filePath(QStringLiteral("root"));
    const QString documentDir = rootPath + QStringLiteral("/docs");
    QVERIFY(QDir().mkpath(documentDir));
    QVERIFY(trimark::test::writeFile(dir.filePath(QStringLiteral("outside.md")),
                                     QByteArray("# outside\n")));

    const QString html = render(QStringLiteral("[outside](../../outside.md)\n"),
                                documentDir + QStringLiteral("/page.md"), rootPath);
    QVERIFY(!html.contains(QStringLiteral("../../outside.md")));
    QVERIFY(html.contains(QStringLiteral("<a href=\"\">")));
}

QTEST_MAIN(TestMarkdownRenderer)
#include "tst_markdownrenderer.moc"
