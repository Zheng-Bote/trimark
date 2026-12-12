/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SingleInstance.cpp
 * @brief Implementation of the single-instance channel.
 */
#include "app/SingleInstance.hpp"

#include "app/OpenRequest.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QStandardPaths>
#include <QTimer>
#include <QtGlobal>

#include <utility>

namespace trimark::app {

namespace {

/** @brief Time a client gets to deliver its whole message. */
constexpr int kClientTimeoutMs = 2000;

/** @brief Time an existing socket gets to prove that an instance listens on it. */
constexpr int kStaleProbeTimeoutMs = 200;

/** @brief How long a start waits for another start that is setting up the channel. */
constexpr int kLockTimeoutMs = 2000;

/** @brief Age after which a lock file left by a crashed start is taken over. */
constexpr int kLockStaleMs = 10000;

} // namespace

SingleInstance::SingleInstance(QString serverName, QObject* parent)
    : QObject(parent)
    , serverName_(std::move(serverName))
{
}

SingleInstance::~SingleInstance() = default;

QString SingleInstance::defaultServerName()
{
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty()) {
        user = qEnvironmentVariable("USERNAME");
    }
    const QString identity = QCoreApplication::organizationDomain() + QLatin1Char('/')
                             + QCoreApplication::applicationName() + QLatin1Char('/') + user;
    const QByteArray hash =
        QCryptographicHash::hash(identity.toUtf8(), QCryptographicHash::Sha256).toHex();
    const QString name = QStringLiteral("trimark-") + QString::fromLatin1(hash.left(16));
#if defined(Q_OS_UNIX) && !defined(Q_OS_DARWIN)
    // A relative name would put the socket into the world-writable /tmp, where
    // another user could create it first. The runtime directory (usually
    // /run/user/<uid>) belongs to the user alone; Qt creates it with mode 0700
    // when XDG_RUNTIME_DIR is not set. macOS already uses the per-user $TMPDIR
    // for relative names, and Windows names a pipe, not a file.
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (!runtime.isEmpty()) {
        return runtime + QLatin1Char('/') + name;
    }
#endif
    return name;
}

QString SingleInstance::serverName() const
{
    return serverName_;
}

bool SingleInstance::forwardToRunning(const QStringList& paths, int timeoutMs) const
{
    // A message the instance would drop (a path with a newline, too many
    // paths) is not sent: this process then starts and opens the file itself.
    const std::optional<QByteArray> message = encodeOpenMessage(paths);
    if (!message.has_value()) {
        return false;
    }
    QLocalSocket socket;
    socket.connectToServer(serverName_);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }
    socket.write(*message);
    if (!socket.waitForBytesWritten(timeoutMs)) {
        socket.abort();
        return false;
    }
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState) {
        socket.waitForDisconnected(timeoutMs);
    }
    return true;
}

bool SingleInstance::listen()
{
    if (server_ != nullptr) {
        return server_->isListening();
    }

    // QLocalServer replaces an existing socket file instead of failing, so the
    // check "does an instance answer?" and the listen must not interleave with
    // another start: a lock file next to the socket serialises them.
    QLockFile lock(lockFilePath());
    lock.setStaleLockTime(kLockStaleMs);
    if (!lock.tryLock(kLockTimeoutMs)) {
        qWarning("TriMark: single-instance channel unavailable: lock %s is held",
                 qPrintable(lockFilePath()));
        return false;
    }

    QLocalSocket probe;
    probe.connectToServer(serverName_);
    if (probe.waitForConnected(kStaleProbeTimeoutMs)) {
        // An instance that started at the same moment owns the channel; this
        // process runs without it (ADR 0005).
        probe.abort();
        qWarning("TriMark: single-instance channel unavailable: another instance listens");
        return false;
    }
    // Nobody answers: whatever is left at the name belongs to a crashed instance.
    QLocalServer::removeServer(serverName_);

    server_ = new QLocalServer(this);
    server_->setSocketOptions(QLocalServer::UserAccessOption);
    connect(server_, &QLocalServer::newConnection, this, &SingleInstance::acceptConnections);
    if (server_->listen(serverName_)) {
        return true;
    }
    qWarning("TriMark: single-instance channel unavailable: %s",
             qPrintable(server_->errorString()));
    return false;
}

QString SingleInstance::lockFilePath() const
{
    const QFileInfo info(serverName_);
    const QString base = info.isAbsolute() ? serverName_
                                           : QDir(QDir::tempPath()).filePath(serverName_);
    return base + QStringLiteral(".lock");
}

bool SingleInstance::isListening() const
{
    return server_ != nullptr && server_->isListening();
}

void SingleInstance::acceptConnections()
{
    while (QLocalSocket* socket = server_->nextPendingConnection()) {
        clients_.insert(socket, QByteArray());
        connect(socket, &QLocalSocket::readyRead, this, [this, socket] { readClient(socket); });
        connect(socket, &QLocalSocket::disconnected, this,
                [this, socket] { finishClient(socket); });
        auto* timer = new QTimer(socket);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [this, socket] {
            // Too slow: the message is dropped together with the client. The
            // socket is released here, independent of a disconnected() signal.
            clients_.remove(socket);
            socket->abort();
            socket->deleteLater();
        });
        timer->start(kClientTimeoutMs);
        // Data and the disconnect may already have arrived.
        readClient(socket);
        if (socket->state() == QLocalSocket::UnconnectedState) {
            finishClient(socket);
        }
    }
}

void SingleInstance::readClient(QLocalSocket* socket)
{
    const auto client = clients_.find(socket);
    if (client == clients_.end() || !client->has_value()) {
        socket->readAll();
        return;
    }
    QByteArray& buffer = client->value();
    buffer.append(socket->readAll());
    if (buffer.size() > kMaxOpenMessageBytes) {
        // Oversized: the message is dropped together with the client.
        *client = std::nullopt;
        socket->abort();
    }
}

void SingleInstance::finishClient(QLocalSocket* socket)
{
    if (!clients_.contains(socket)) {
        return;
    }
    readClient(socket);
    const std::optional<QByteArray> message = clients_.take(socket);
    if (auto* timer = socket->findChild<QTimer*>()) {
        timer->stop();
    }
    socket->deleteLater();
    if (!message.has_value()) {
        return;
    }
    if (const std::optional<QStringList> paths = decodeOpenMessage(*message)) {
        Q_EMIT openRequested(*paths);
    }
}

} // namespace trimark::app
