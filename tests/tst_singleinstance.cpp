/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_singleinstance.cpp
 * @brief Tests for the single-instance channel (feature open-with, ADR 0005).
 */
#include "app/OpenRequest.hpp"
#include "app/SingleInstance.hpp"

#include <QByteArray>
#include <QFileInfo>
#include <QCoreApplication>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QThread>
#include <QUuid>

#include <atomic>
#include <memory>
#include <utility>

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

/**
 * @brief Forwards paths from a worker thread while the main event loop runs.
 *
 * On Windows a write to the named pipe only finishes once the server in the
 * main thread reads it, which cannot happen while forwardToRunning() blocks
 * that same thread. A separate thread mirrors the real two-process setup.
 */
[[nodiscard]] bool forwardFromAnotherThread(const QString& serverName,
                                            const QStringList& paths)
{
    std::atomic_bool forwarded{false};
    const std::unique_ptr<QThread> thread(
        QThread::create([serverName, paths, &forwarded] {
            const SingleInstance client(serverName);
            forwarded.store(client.forwardToRunning(paths), std::memory_order_release);
        }));
    thread->start();
    if (!QTest::qWaitFor([&thread] { return thread->isFinished(); }, 10000)) {
        qWarning("the forwarding thread did not finish in time");
    }
    thread->wait();
    return forwarded.load(std::memory_order_acquire);
}

/** @brief Restores an environment variable when the test ends, also on failure. */
class EnvironmentGuard {
public:
    explicit EnvironmentGuard(QByteArray name)
        : name_(std::move(name))
        , wasSet_(qEnvironmentVariableIsSet(name_.constData()))
        , value_(qgetenv(name_.constData()))
    {
    }
    ~EnvironmentGuard()
    {
        if (wasSet_) {
            qputenv(name_.constData(), value_);
        } else {
            qunsetenv(name_.constData());
        }
    }
    EnvironmentGuard(const EnvironmentGuard&) = delete;
    EnvironmentGuard& operator=(const EnvironmentGuard&) = delete;

private:
    QByteArray name_;
    bool wasSet_;
    QByteArray value_;
};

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
    void liveInstanceKeepsItsSocket();
    void stalledClientIsDroppedAfterTheTimeout();
    void unsendableMessageStartsNormally();
};

// open-with AC-5: the server name is derived, not chosen by the caller, differs
// between users and, on Linux, lies in the user's own runtime directory.
void TestSingleInstance::defaultServerNameIsStableAndUserSpecific()
{
    const QString name = SingleInstance::defaultServerName();
    const QString fileName = QFileInfo(name).fileName();
    QVERIFY(fileName.startsWith(QStringLiteral("trimark-")));
    QCOMPARE(fileName.size(), 8 + 16);
    QCOMPARE(SingleInstance::defaultServerName(), name);
#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
    QVERIFY(QFileInfo(name).isAbsolute());
    QVERIFY(!name.startsWith(QStringLiteral("/tmp/trimark-")));
#else
    QCOMPARE(fileName, name);
#endif

    const QByteArray userVariable = qEnvironmentVariableIsSet("USER") ? "USER" : "USERNAME";
    const EnvironmentGuard guard(userVariable);
    qputenv(userVariable.constData(), qgetenv(userVariable.constData()) + "-someone-else");
    QVERIFY(SingleInstance::defaultServerName() != name);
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
    QVERIFY(forwardFromAnotherThread(name, paths));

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

    QVERIFY(forwardFromAnotherThread(name, {}));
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
    QVERIFY(forwardFromAnotherThread(name, {QStringLiteral("/tmp/ok.md")}));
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
    QVERIFY(forwardFromAnotherThread(name, {QStringLiteral("/tmp/a.md")}));
    QTRY_COMPARE(spy.count(), 1);
#endif
}

// open-with AC-5: a second instance that starts at the same moment never
// removes the socket of a live instance; it runs without the channel.
void TestSingleInstance::liveInstanceKeepsItsSocket()
{
    const QString name = uniqueServerName();
    SingleInstance first(name);
    QVERIFY(first.listen());
    QSignalSpy spy(&first, &SingleInstance::openRequested);

    SingleInstance second(name);
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(QStringLiteral("another instance listens")));
    QVERIFY(!second.listen());
    QVERIFY(first.isListening());

    QVERIFY(forwardFromAnotherThread(name, {QStringLiteral("/tmp/a.md")}));
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{QStringLiteral("/tmp/a.md")});
}

// open-with AC-5: a client that connects and never finishes is dropped after the
// timeout, emits nothing, and the instance keeps serving.
void TestSingleInstance::stalledClientIsDroppedAfterTheTimeout()
{
    const QString name = uniqueServerName();
    SingleInstance running(name);
    QVERIFY(running.listen());
    QSignalSpy spy(&running, &SingleInstance::openRequested);

    QLocalSocket stalled;
    stalled.connectToServer(name);
    QTRY_COMPARE(stalled.state(), QLocalSocket::ConnectedState);
    stalled.write(QByteArray("trimark-open/1\n/tmp/never-finished.md\n"));
    // The instance closes the connection itself after its two-second timeout.
    QTRY_COMPARE_WITH_TIMEOUT(stalled.state(), QLocalSocket::UnconnectedState, 3500);
    QCOMPARE(spy.count(), 0);

    QVERIFY(forwardFromAnotherThread(name, {QStringLiteral("/tmp/ok.md")}));
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toStringList(), QStringList{QStringLiteral("/tmp/ok.md")});
}

// open-with AC-3, AC-5: a request the instance would drop is not handed over, so
// the new process starts and opens the file itself instead of exiting silently.
void TestSingleInstance::unsendableMessageStartsNormally()
{
    const QString name = uniqueServerName();
    SingleInstance running(name);
    QVERIFY(running.listen());
    QSignalSpy spy(&running, &SingleInstance::openRequested);

    QVERIFY(!SingleInstance(name).forwardToRunning({QStringLiteral("/tmp/a\nb.md")}));
    QCoreApplication::processEvents();
    QCOMPARE(spy.count(), 0);
}

QTEST_GUILESS_MAIN(TestSingleInstance)
#include "tst_singleinstance.moc"
