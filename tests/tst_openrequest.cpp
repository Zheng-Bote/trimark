/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_openrequest.cpp
 * @brief Tests for the command-line paths and the single-instance message.
 */
#include "app/OpenRequest.hpp"

#include <QByteArray>
#include <QDir>
#include <QString>
#include <QStringList>
#include <QTest>

using trimark::app::decodeOpenMessage;
using trimark::app::encodeOpenMessage;
using trimark::app::filePathsFromArguments;
using trimark::app::kMaxOpenMessageBytes;

class TestOpenRequest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void argumentsSkipProgramAndOptions();
    void argumentsResolveRelativePathsInOrder();
    void messageRoundTrip();
    void emptyMessageOnlyActivates();
    void encodeRefusesMessagesTheInstanceWouldDrop();
    void invalidMessagesAreRejected();
    void oversizedMessageIsRejected();
};

// open-with AC-1: the program name and options are skipped; files stay in order.
void TestOpenRequest::argumentsSkipProgramAndOptions()
{
    const QString base = QDir::rootPath() + QStringLiteral("work");
    const QStringList paths = filePathsFromArguments(
        {QStringLiteral("TriMark"), QStringLiteral("-psn_0_12345"),
         QStringLiteral("--style=fusion"), QStringLiteral("a.md"), QString()},
        base);
    QCOMPARE(paths, QStringList{QDir::cleanPath(base + QStringLiteral("/a.md"))});
    QVERIFY(filePathsFromArguments({QStringLiteral("TriMark")}, base).isEmpty());
    QVERIFY(filePathsFromArguments({}, base).isEmpty());
}

// open-with AC-1: relative paths are resolved against the working directory,
// absolute paths are kept, and the result is cleaned and ordered.
void TestOpenRequest::argumentsResolveRelativePathsInOrder()
{
    const QString base = QDir::rootPath() + QStringLiteral("work/docs");
    const QString absolute = QDir::rootPath() + QStringLiteral("other/b.markdown");
    const QStringList paths = filePathsFromArguments(
        {QStringLiteral("TriMark"), QStringLiteral("sub/../c.md"), absolute,
         QStringLiteral("./d.mdown")},
        base);
    QCOMPARE(paths, (QStringList{QDir::cleanPath(base + QStringLiteral("/c.md")), absolute,
                                 QDir::cleanPath(base + QStringLiteral("/d.mdown"))}));
}

// open-with AC-5: the protocol carries the paths unchanged, including non-ASCII names.
void TestOpenRequest::messageRoundTrip()
{
    const QStringList paths{QStringLiteral("/tmp/Notizen über Bäume.md"),
                            QStringLiteral("/tmp/second file.markdown")};
    const auto message = encodeOpenMessage(paths);
    QVERIFY(message.has_value());
    QVERIFY(message->startsWith("trimark-open/1\n"));
    const auto decoded = decodeOpenMessage(*message);
    QVERIFY(decoded.has_value());
    QCOMPARE(*decoded, paths);
}

// open-with AC-3: a message without paths is valid and only activates the window.
void TestOpenRequest::emptyMessageOnlyActivates()
{
    const auto message = encodeOpenMessage({});
    QVERIFY(message.has_value());
    const auto decoded = decodeOpenMessage(*message);
    QVERIFY(decoded.has_value());
    QVERIFY(decoded->isEmpty());
}

// open-with AC-5: the sender refuses what the instance would drop (a newline or
// NUL in a path, more than the size limit), so that start opens the file itself.
void TestOpenRequest::encodeRefusesMessagesTheInstanceWouldDrop()
{
    QVERIFY(!encodeOpenMessage({QStringLiteral("/tmp/a\nb.md")}).has_value());
    QString withNul = QStringLiteral("/tmp/a.md");
    withNul.append(QChar(u'\0'));
    QVERIFY(!encodeOpenMessage({withNul}).has_value());

    const QString longPath = QLatin1Char('/') + QString(kMaxOpenMessageBytes / 2, QLatin1Char('a'));
    QVERIFY(encodeOpenMessage({longPath}).has_value());
    QVERIFY(!encodeOpenMessage({longPath, longPath}).has_value());
}

// open-with AC-5: a wrong protocol line, invalid UTF-8, a NUL character or a
// missing final newline rejects the whole message.
void TestOpenRequest::invalidMessagesAreRejected()
{
    QVERIFY(!decodeOpenMessage(QByteArray()).has_value());
    QVERIFY(!decodeOpenMessage(QByteArray("/tmp/a.md\n")).has_value());
    QVERIFY(!decodeOpenMessage(QByteArray("trimark-open/2\n/tmp/a.md\n")).has_value());
    QVERIFY(!decodeOpenMessage(QByteArray(" trimark-open/1\n/tmp/a.md\n")).has_value());
    QVERIFY(!decodeOpenMessage(QByteArray("trimark-open/1\n/tmp/\xff\xfe.md\n")).has_value());
    QByteArray withNul("trimark-open/1\n/tmp/a.md");
    withNul.append('\0');
    withNul.append("/etc/passwd\n");
    QVERIFY(!decodeOpenMessage(withNul).has_value());
    // A message cut short (no final newline) is rejected, not read as a path.
    QVERIFY(!decodeOpenMessage(QByteArray("trimark-open/1\n/tmp/a.md\n/tmp/b")).has_value());
    QVERIFY(!decodeOpenMessage(QByteArray("trimark-open/1")).has_value());
}

// open-with AC-5: a message above the size limit is rejected, one at the limit is read.
void TestOpenRequest::oversizedMessageIsRejected()
{
    QByteArray atLimit("trimark-open/1\n/");
    atLimit.append(QByteArray(kMaxOpenMessageBytes - atLimit.size() - 1, 'a'));
    atLimit.append('\n');
    QCOMPARE(atLimit.size(), kMaxOpenMessageBytes);
    QVERIFY(decodeOpenMessage(atLimit).has_value());

    QByteArray oversized = atLimit;
    oversized.append('b');
    QVERIFY(!decodeOpenMessage(oversized).has_value());
}

QTEST_GUILESS_MAIN(TestOpenRequest)
#include "tst_openrequest.moc"
