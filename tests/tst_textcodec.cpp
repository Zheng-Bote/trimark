/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_textcodec.cpp
 * @brief Tests for UTF-8 decoding and encoding with BOM and line endings.
 */
#include "core/TextCodec.hpp"

#include <QByteArray>
#include <QString>
#include <QTest>

using trimark::core::DecodedText;
using trimark::core::LineEnding;
using trimark::core::TextCodec;
using trimark::core::TextFormat;

class TestTextCodec : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void plainTextDefaultsToLf();
    void utf8BomIsStrippedAndRemembered();
    void crLfIsDetectedAndNormalised();
    void dominantLineEndingWins();
    void encodeRestoresBomAndCrLf();
    void decodeEncodeRoundTrip();
    void truncatedTrailingUtf8IsReadOnly();
    void invalidUtf8UsesReplacementCharacters();
};

// mvp-reader-1-core AC-7: plain UTF-8 without BOM decodes to LF and stays writable.
void TestTextCodec::plainTextDefaultsToLf()
{
    const auto result = TextCodec::decode(QByteArray("line one\nline two\n"));
    QVERIFY(result.has_value());
    QCOMPARE(result->text, QStringLiteral("line one\nline two\n"));
    QCOMPARE(result->format.hasBom, false);
    QCOMPARE(result->format.lineEnding, LineEnding::Lf);
    QCOMPARE(result->readOnly, false);
}

// mvp-reader-1-core AC-7: a UTF-8 BOM is stripped from the text and remembered.
void TestTextCodec::utf8BomIsStrippedAndRemembered()
{
    QByteArray data("\xEF\xBB\xBF", 3);
    data.append("hello");
    const auto result = TextCodec::decode(data);
    QVERIFY(result.has_value());
    QCOMPARE(result->text, QStringLiteral("hello"));
    QCOMPARE(result->format.hasBom, true);
}

// mvp-reader-1-core AC-7: CRLF files are detected and normalised to LF in memory.
void TestTextCodec::crLfIsDetectedAndNormalised()
{
    const auto result = TextCodec::decode(QByteArray("a\r\nb\r\n"));
    QVERIFY(result.has_value());
    QCOMPARE(result->format.lineEnding, LineEnding::CrLf);
    QCOMPARE(result->text, QStringLiteral("a\nb\n"));
}

// mvp-reader-1-core AC-7: the dominant line ending decides the stored format.
void TestTextCodec::dominantLineEndingWins()
{
    const auto mostlyCrLf = TextCodec::decode(QByteArray("a\r\nb\r\nc\n"));
    QVERIFY(mostlyCrLf.has_value());
    QCOMPARE(mostlyCrLf->format.lineEnding, LineEnding::CrLf);

    const auto mostlyLf = TextCodec::decode(QByteArray("a\nb\nc\r\n"));
    QVERIFY(mostlyLf.has_value());
    QCOMPARE(mostlyLf->format.lineEnding, LineEnding::Lf);
}

// mvp-reader-1-core AC-7: encoding restores the BOM and CRLF line endings.
void TestTextCodec::encodeRestoresBomAndCrLf()
{
    const TextFormat format{true, LineEnding::CrLf};
    const QByteArray encoded = TextCodec::encode(QStringLiteral("a\nb\n"), format);
    QByteArray expected("\xEF\xBB\xBF", 3);
    expected.append("a\r\nb\r\n");
    QCOMPARE(encoded, expected);
}

// mvp-reader-1-core AC-7: decode(encode(text)) round-trips text and format.
void TestTextCodec::decodeEncodeRoundTrip()
{
    const TextFormat format{true, LineEnding::CrLf};
    const QString source = QStringLiteral("first\nsecond\n");
    const QByteArray encoded = TextCodec::encode(source, format);
    const auto decoded = TextCodec::decode(encoded);
    QVERIFY(decoded.has_value());
    QCOMPARE(decoded->text, source);
    QCOMPARE(decoded->format, format);
}

// mvp-reader-1-core AC-7: a truncated trailing UTF-8 sequence makes the file read-only.
void TestTextCodec::truncatedTrailingUtf8IsReadOnly()
{
    const QByteArray data("abc\xC3", 4);
    const auto result = TextCodec::decode(data);
    QVERIFY(result.has_value());
    QCOMPARE(result->readOnly, true);
}

// mvp-reader-1-core AC-7: invalid UTF-8 decodes with replacement characters and is read-only.
void TestTextCodec::invalidUtf8UsesReplacementCharacters()
{
    const auto result = TextCodec::decode(QByteArray("\xFF", 1));
    QVERIFY(result.has_value());
    QCOMPARE(result->readOnly, true);
    QVERIFY(result->text.contains(QChar(0xFFFD)));
}

QTEST_MAIN(TestTextCodec)
#include "tst_textcodec.moc"
