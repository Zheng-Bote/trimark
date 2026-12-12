/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_singleinstance.cpp
 * @brief Tests for the single-instance channel (feature open-with, ADR 0005).
 */
#include "app/OpenRequest.hpp"
#include "app/SingleInstance.hpp"

#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QUuid>

using trimark::app::SingleInstance;

namespace {

/** @brief A server name no other test run or TriMark instance uses. */
[[nodiscard]] QString uniqueServerName()
{
    return QStringLiteral("trimark-test-") + QUuid::createUuid().toString(QUuid::Id128).left(12);
}

/**
 * @brief Sends raw bytes as a client and closes the connection.
 *
 * Asynchronous: the event loop keeps running, so the server in the same thread
 * reads while the client writes, as two processes would.
 */
void sendRaw(const QString& serverName, const QByteArray& bytes)
{
    QLocalSocket socket;
    socket.connectToServer(serverName);
    QTRY_COMPARE(socket.state(), QLocalSocket::ConnectedState);
    socket.write(bytes);
    socket.disconnectFromServer();
    // The server closes an oversized client itself.
    QTRY_COMPARE(socket.state(), QLocalSocket::UnconnectedState);
}

} // namespace

class TestSingleInstance : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void defaultServerNameIsStableAndUserSpecific();
    void forwardWithoutInstanceFails();
    void forwardReachesTheRunningInstance();
    void forwardWithoutFilesOnlyActivates();
    void invalidClientsAreIgnored();
    void staleSocketDoesNotBlockListening();
};

// open-with AC-5: the server name is derived, not chosen by the caller, and
// differs between users.
void TestSingleInstance::defaultServerNameIsStableAndUserSpecific()
{
    const QString name = SingleInstance::defaultServerName();
    QVERIFY(name.startsWith(QStringLiteral("trimark-")));
    QCOMPARE(name.size(), 8 + 16);
    QCOMPARE(SingleInstance::defaultServerName(), name);

    const QByteArray userVariable = qEnvironmentVariableIsSet("USER") ? "USER" : "USERNAME";
    const QByteArray original = qgetenv(userVariable.constData());
    qputenv(userVariable.constData(), original + "-someone-else");
    const QString otherUser = SingleInstance::defaultServerName();
    qputenv(userVariable.constData(), original);
    QVERIFY(otherUser != name);
}

// open-with AC-3: without a running instance the process starts normally.
void TestSingleInstance::forwardWithoutInstanceFails()
{
    const SingleInstance client(uniqueServerName());
    QVERIFY(!client.forwardToRunning({QStringLiteral("/tmp/a.md")}, 200));
}

// open-with AC-3: a second start hands its paths to the listening instance.
void TestSingleInstance::forwardReachesTheRunningInstance()
{
    const QString name = uniqueServerName();
    SingleInstance running(name);
    QVERIFY(running.listen());
    QVERIFY(running.isListening());
    QSignalSpy spy(&running, &SingleInstance::openRequested);

    const QStringList paths{QStringLiteral("/tmp/first.md"), QStringLiteral("/tmp/zweite Datei.md")};
    const SingleInstance second(name);
    QVERIFY(second.forwardToRunning(paths));

    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), paths);
}

// open-with AC-3: a second start without files only activates the instance.
void TestSingleInstance::forwardWithoutFilesOnlyActivates()
{
    const QString name = uniqueServerName();
    SingleInstance running(name);
    QVERIFY(running.listen());
    QSignalSpy spy(&running, &SingleInstance::openRequested);

    QVERIFY(SingleInstance(name).forwardToRunning({}));
    QTRY_COMPARE(spy.count(), 1);
    QVERIFY(spy.at(0).at(0).toStringList().isEmpty());
}

// open-with AC-5: garbage, a foreign protocol, a message cut short and an
// oversized message emit nothing, and the instance keeps serving valid clients afterwards.
void TestSingleInstance::invalidClientsAreIgnored()
{
    const QString name = uniqueServerName();
    SingleInstance running(name);
    QVERIFY(running.listen());
    QSignalSpy spy(&running, &SingleInstance::openRequested);

    sendRaw(name, QByteArray("GET / HTTP/1.1\r\n\r\n"));
    sendRaw(name, QByteArray("trimark-open/9\n/tmp/a.md\n"));
    sendRaw(name, QByteArray("trimark-open/1\n/tmp/cut"));
    QByteArray oversized("trimark-open/1\n/");
    oversized.append(QByteArray(trimark::app::kMaxOpenMessageBytes, 'a'));
    oversized.append(".md\n");
    sendRaw(name, oversized);

    // The invalid clients connected first, so they are handled before the
    // valid one: the only signal must carry the valid message.
    QVERIFY(SingleInstance(name).forwardToRunning({QStringLiteral("/tmp/ok.md")}));
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{QStringLiteral("/tmp/ok.md")});
    QCoreApplication::processEvents();
    QCOMPARE(spy.count(), 1);
}

// open-with AC-5: a socket left behind by a crashed instance does not stop the
// next start from becoming the instance.
void TestSingleInstance::staleSocketDoesNotBlockListening()
{
#ifdef Q_OS_WIN
    QSKIP("Named pipes vanish with their process; there is no stale socket on Windows.");
#else
    const QString name = uniqueServerName();
    QString socketPath;
    {
        QLocalServer crashed;
        QVERIFY(crashed.listen(name));
        socketPath = crashed.fullServerName();
    }
    // A crash leaves the socket file; recreate it as a plain file in its place.
    QFile stale(socketPath);
    QVERIFY(stale.open(QIODevice::WriteOnly));
    stale.close();
    QVERIFY(QFile::exists(socketPath));

    SingleInstance next(name);
    QVERIFY(!next.forwardToRunning({}, 200));
    QVERIFY(next.listen());
    QSignalSpy spy(&next, &SingleInstance::openRequested);
    QVERIFY(SingleInstance(name).forwardToRunning({QStringLiteral("/tmp/a.md")}));
    QTRY_COMPARE(spy.count(), 1);
#endif
}

QTEST_GUILESS_MAIN(TestSingleInstance)
#include "tst_singleinstance.moc"
