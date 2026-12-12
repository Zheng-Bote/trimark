/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_updateinfo.cpp
 * @brief Tests of the release parsing and the check schedule (feature update-check).
 */
#include "core/UpdateInfo.hpp"

#include <QByteArray>
#include <QDateTime>
#include <QTest>
#include <QVersionNumber>

using trimark::core::isNewerVersion;
using trimark::core::isUpdateCheckDue;
using trimark::core::kMaxReleaseResponseBytes;
using trimark::core::latestReleaseVersion;
using trimark::core::parseReleaseVersion;

class TestUpdateInfo : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void acceptsReleaseTagsWithAndWithoutV();
    void rejectsMalformedTags();
    void readsTheTagOfAReleaseObject();
    void rejectsAnswersThatAreNoValidRelease();
    void rejectsAnswersAboveTheSizeLimit();
    void comparesVersions();
    void checkIsDueOncePerDay();
};

// update-check AC-1: x.y.z with an optional leading v is a release version.
void TestUpdateInfo::acceptsReleaseTagsWithAndWithoutV()
{
    QCOMPARE(parseReleaseVersion(QStringLiteral("v0.4.0")), QVersionNumber(0, 4, 0));
    QCOMPARE(parseReleaseVersion(QStringLiteral("1.10.3")), QVersionNumber(1, 10, 3));
    QCOMPARE(parseReleaseVersion(QStringLiteral("v0.0.0")), QVersionNumber(0, 0, 0));
    QCOMPARE(parseReleaseVersion(QStringLiteral("v123456.0.1")), QVersionNumber(123456, 0, 1));
}

// update-check AC-1: anything but exactly three plain numbers is rejected.
void TestUpdateInfo::rejectsMalformedTags()
{
    for (const QString& tag :
         {QString(), QStringLiteral("v"), QStringLiteral("0.4"), QStringLiteral("0.4.0.1"),
          QStringLiteral("v0.4.0-rc1"), QStringLiteral("V0.4.0"), QStringLiteral(" 0.4.0"),
          QStringLiteral("0.4.0 "), QStringLiteral("00.4.0"), QStringLiteral("0.04.0"),
          QStringLiteral("1234567.0.0"), QStringLiteral("vv0.4.0"), QStringLiteral("0.4.x"),
          QStringLiteral("0.4.0\n"), QStringLiteral("release-0.4.0")}) {
        QVERIFY2(!parseReleaseVersion(tag).has_value(), qPrintable(tag));
    }
}

// update-check AC-1: the version comes from tag_name of a JSON object only.
void TestUpdateInfo::readsTheTagOfAReleaseObject()
{
    const QByteArray withOtherFields = QByteArrayLiteral(
        "{\"tag_name\":\"v0.5.0\",\"name\":\"evil 9.9.9\",\"html_url\":\"https://evil.example/\"}");
    QCOMPARE(latestReleaseVersion(withOtherFields), QVersionNumber(0, 5, 0));
    const QByteArray withFlags = QByteArrayLiteral(
        "{\"tag_name\":\"0.5.1\",\"draft\":false,\"prerelease\":false}");
    QCOMPARE(latestReleaseVersion(withFlags), QVersionNumber(0, 5, 1));
}

// update-check AC-1: no object, a missing or non-string tag, a draft or a
// pre-release mean "no update known".
void TestUpdateInfo::rejectsAnswersThatAreNoValidRelease()
{
    for (const QByteArray& json :
         {QByteArray(), QByteArrayLiteral("not json"), QByteArrayLiteral(R"(["v0.5.0"])"),
          QByteArrayLiteral(R"("v0.5.0")"), QByteArrayLiteral(R"({})"),
          QByteArrayLiteral(R"({"tag_name":5})"), QByteArrayLiteral(R"({"tag_name":null})"),
          QByteArrayLiteral(R"({"tag_name":"v0.5.0","draft":true})"),
          QByteArrayLiteral(R"({"tag_name":"v0.5.0","prerelease":true})"),
          QByteArrayLiteral(R"({"tag_name":"v0.5.0-beta"})"),
          QByteArrayLiteral(R"({"message":"API rate limit exceeded"})"),
          QByteArrayLiteral(R"({"tag_name":"v0.5.0")")}) {
        QVERIFY2(!latestReleaseVersion(json).has_value(), json.constData());
    }
}

// update-check AC-1: an answer above 256 KiB is not parsed at all.
void TestUpdateInfo::rejectsAnswersAboveTheSizeLimit()
{
    const QByteArray head = QByteArrayLiteral(R"({"tag_name":"v0.5.0","body":")");
    const QByteArray tail = QByteArrayLiteral(R"("})");
    QByteArray fits = head + QByteArray(kMaxReleaseResponseBytes - head.size() - tail.size(), 'a')
                      + tail;
    QCOMPARE(fits.size(), kMaxReleaseResponseBytes);
    QCOMPARE(latestReleaseVersion(fits), QVersionNumber(0, 5, 0));
    const QByteArray tooLarge = head
                                + QByteArray(kMaxReleaseResponseBytes - head.size()
                                                 - tail.size() + 1,
                                             'a')
                                + tail;
    QVERIFY(!latestReleaseVersion(tooLarge).has_value());
}

// update-check AC-1: only a greater version is newer.
void TestUpdateInfo::comparesVersions()
{
    const QVersionNumber running(0, 4, 0);
    QVERIFY(isNewerVersion(QVersionNumber(0, 4, 1), running));
    QVERIFY(isNewerVersion(QVersionNumber(0, 10, 0), running));
    QVERIFY(isNewerVersion(QVersionNumber(1, 0, 0), running));
    QVERIFY(!isNewerVersion(QVersionNumber(0, 4, 0), running));
    QVERIFY(!isNewerVersion(QVersionNumber(0, 3, 9), running));
    QVERIFY(!isNewerVersion(QVersionNumber(), running));
}

// update-check AC-2: due without an attempt, after 24 hours or when the last
// attempt lies in the future; not due within 24 hours.
void TestUpdateInfo::checkIsDueOncePerDay()
{
    const QDateTime now = QDateTime::fromString(QStringLiteral("2026-12-12T12:00:00Z"), Qt::ISODate);
    QVERIFY(now.isValid());
    QVERIFY(isUpdateCheckDue(QDateTime(), now));
    QVERIFY(!isUpdateCheckDue(now, now));
    QVERIFY(!isUpdateCheckDue(now.addSecs(-23 * 3600 - 3599), now));
    QVERIFY(isUpdateCheckDue(now.addSecs(-24 * 3600), now));
    QVERIFY(isUpdateCheckDue(now.addDays(-30), now));
    QVERIFY(isUpdateCheckDue(now.addSecs(60), now));
}

QTEST_GUILESS_MAIN(TestUpdateInfo)
#include "tst_updateinfo.moc"
