/**
 * SPDX-License-Identifier: Apache-2.0
 * @file FrontmatterExtension.cpp
 * @brief Implementation of the front matter pre- and post-processor.
 */
#include "extensions/FrontmatterExtension.hpp"

#include <QCoreApplication>
#include <QLatin1Char>
#include <QLatin1String>
#include <QStringView>

#include <optional>
#include <utility>

namespace trimark::extensions {

namespace {

constexpr auto kExtensionId = "builtin.frontmatter";

/** @brief The whole line that starts at @p start, without its line break. */
[[nodiscard]] QStringView lineAt(QStringView text, qsizetype start)
{
    const qsizetype end = text.indexOf(QLatin1Char('\n'), start);
    return text.sliced(start, end < 0 ? text.size() - start : end - start);
}

/** @brief Offset of the first character of the line after the one at @p start. */
[[nodiscard]] qsizetype nextLineStart(QStringView text, qsizetype start)
{
    const qsizetype newline = text.indexOf(QLatin1Char('\n'), start);
    return newline < 0 ? text.size() : newline + 1;
}

[[nodiscard]] bool isOpeningDelimiter(QStringView line)
{
    return line == QLatin1String("---");
}

[[nodiscard]] bool isClosingDelimiter(QStringView line)
{
    return line == QLatin1String("---") || line == QLatin1String("...");
}

[[nodiscard]] bool isKeyCharacter(QChar character)
{
    return (character >= QLatin1Char('A') && character <= QLatin1Char('Z'))
           || (character >= QLatin1Char('a') && character <= QLatin1Char('z'))
           || (character >= QLatin1Char('0') && character <= QLatin1Char('9'))
           || character == QLatin1Char('_') || character == QLatin1Char('-')
           || character == QLatin1Char('.');
}

/** @brief A value without its matching surrounding single or double quotes. */
[[nodiscard]] QStringView unquoted(QStringView value)
{
    if (value.size() < 2) {
        return value;
    }
    const QChar first = value.front();
    if ((first == QLatin1Char('"') || first == QLatin1Char('\'')) && value.back() == first) {
        return value.sliced(1, value.size() - 2);
    }
    return value;
}

/** @brief True for a value that only marks a block scalar (`|`, `>-`, …). */
[[nodiscard]] bool isBlockScalarIndicator(QStringView value)
{
    const QStringView trimmed = value.trimmed();
    if (trimmed.isEmpty()
        || (trimmed.front() != QLatin1Char('|') && trimmed.front() != QLatin1Char('>'))) {
        return false;
    }
    for (const QChar character : trimmed.sliced(1)) {
        if (character != QLatin1Char('+') && character != QLatin1Char('-') && !character.isDigit()) {
            return false;
        }
    }
    return true;
}

struct SimplePair {
    QStringView key;
    QStringView value;
};

/**
 * @brief Splits a top-level `key: value` line; nullopt for every other line.
 *
 * The key is `[A-Za-z0-9_.-]+` at the very start of the line and must be
 * followed by `: ` and a non-blank value. Blank values, indented lines, lists,
 * comments and block scalar markers are not simple pairs.
 */
[[nodiscard]] std::optional<SimplePair> simplePair(QStringView line)
{
    if (line.isEmpty() || line.front().isSpace()) {
        return std::nullopt;
    }
    const qsizetype colon = line.indexOf(QLatin1Char(':'));
    if (colon <= 0) {
        return std::nullopt;
    }
    const QStringView key = line.first(colon);
    for (const QChar character : key) {
        if (!isKeyCharacter(character)) {
            return std::nullopt;
        }
    }
    if (colon + 2 > line.size() || line.at(colon + 1) != QLatin1Char(' ')) {
        return std::nullopt;
    }
    const QStringView value = line.sliced(colon + 2);
    if (value.trimmed().isEmpty() || isBlockScalarIndicator(value)) {
        return std::nullopt;
    }
    return SimplePair{key, unquoted(value)};
}

/**
 * @brief Start of the closing delimiter line, or -1 when the block never ends.
 *
 * A single allocation-free pass over @p markdown: no line is copied while the
 * block is still unconfirmed, so a huge document that starts with `---` but
 * has no closing line costs no string allocations per render.
 */
[[nodiscard]] qsizetype closingDelimiterStart(QStringView markdown)
{
    qsizetype lineStart = nextLineStart(markdown, 0);
    while (lineStart < markdown.size()) {
        const qsizetype newline = markdown.indexOf(QLatin1Char('\n'), lineStart);
        const qsizetype lineEnd = newline < 0 ? markdown.size() : newline;
        if (isClosingDelimiter(markdown.sliced(lineStart, lineEnd - lineStart))) {
            return lineStart;
        }
        lineStart = newline < 0 ? markdown.size() : newline + 1;
    }
    return -1;
}

} // namespace

std::optional<FrontmatterBlock> splitFrontmatter(QStringView markdown)
{
    if (markdown.isEmpty() || !isOpeningDelimiter(lineAt(markdown, 0))) {
        return std::nullopt;
    }

    const qsizetype closingStart = closingDelimiterStart(markdown);
    if (closingStart < 0) {
        return std::nullopt;
    }

    FrontmatterBlock block;
    block.bodyStart = nextLineStart(markdown, closingStart);
    qsizetype lineStart = nextLineStart(markdown, 0);
    while (lineStart < closingStart) {
        const qsizetype newline = markdown.indexOf(QLatin1Char('\n'), lineStart);
        const qsizetype lineEnd = newline < 0 ? markdown.size() : newline;
        block.lines.append(markdown.sliced(lineStart, lineEnd - lineStart).toString());
        lineStart = newline < 0 ? markdown.size() : newline + 1;
    }
    return block;
}

QString frontmatterHtml(const FrontmatterBlock& block)
{
    QString rows;
    QStringList otherLines;
    otherLines.reserve(block.lines.size());
    for (const QString& line : block.lines) {
        const std::optional<SimplePair> pair = simplePair(QStringView(line));
        if (!pair.has_value()) {
            otherLines.append(line.toHtmlEscaped());
            continue;
        }
        rows += QStringLiteral("<tr><th>%1</th><td>%2</td></tr>")
                    .arg(pair->key.toString().toHtmlEscaped(),
                         pair->value.toString().toHtmlEscaped());
    }

    const QString summary =
        QCoreApplication::translate("trimark::extensions::FrontmatterExtension", "Front matter");
    QString html = QStringLiteral("<details class=\"trimark-frontmatter\"><summary>%1</summary>")
                       .arg(summary.toHtmlEscaped());
    if (!rows.isEmpty()) {
        html += QStringLiteral("<table><tbody>") + rows + QStringLiteral("</tbody></table>");
    }
    if (!otherLines.isEmpty()) {
        html += QStringLiteral("<pre>%1</pre>").arg(otherLines.join(QLatin1Char('\n')));
    }
    html += QStringLiteral("</details>");
    return html;
}

QString FrontmatterExtension::Preprocessor::id() const
{
    return QString::fromLatin1(kExtensionId);
}

QString FrontmatterExtension::Preprocessor::process(QString markdown,
                                                    const ext::RenderInput&) const
{
    const std::optional<FrontmatterBlock> block = splitFrontmatter(markdown);
    if (!block.has_value()) {
        return markdown;
    }
    // The block keeps its line count: cmark-gfm never sees it, and every body
    // line keeps the number it has in the source document (outline line
    // numbers, amendment of docs/design/document-outline.md).
    const QStringView prefix = QStringView(markdown).first(block->bodyStart);
    const QString emptyLines(prefix.count(QLatin1Char('\n')), QLatin1Char('\n'));
    return emptyLines + markdown.sliced(block->bodyStart);
}

QString FrontmatterExtension::Postprocessor::id() const
{
    return QString::fromLatin1(kExtensionId);
}

QString FrontmatterExtension::Postprocessor::process(QString html, const ext::RenderInput& input) const
{
    const std::optional<FrontmatterBlock> block = splitFrontmatter(input.markdown);
    if (!block.has_value()) {
        return html;
    }
    return frontmatterHtml(*block) + html;
}

std::shared_ptr<const ext::IMarkdownPreprocessor> FrontmatterExtension::preprocessor()
{
    return std::make_shared<const Preprocessor>();
}

std::shared_ptr<const ext::IHtmlPostprocessor> FrontmatterExtension::postprocessor()
{
    return std::make_shared<const Postprocessor>();
}

} // namespace trimark::extensions
