/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SingleInstance.cpp
 * @brief Implementation of the single-instance channel.
 */
#include "app/SingleInstance.hpp"

#include "app/OpenRequest.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
#include <QtGlobal>

#include <utility>

namespace trimark::app {

namespace {

/** @brief Time a client gets to deliver its whole message. */
constexpr int kClientTimeoutMs = 2000;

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
    return QStringLiteral("trimark-") + QString::fromLatin1(hash.left(16));
}

QString SingleInstance::serverName() const
{
    return serverName_;
}

bool SingleInstance::forwardToRunning(const QStringList& paths, int timeoutMs) const
{
    QLocalSocket socket;
    socket.connectToServer(serverName_);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }
    socket.write(encodeOpenMessage(paths));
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
    server_ = new QLocalServer(this);
    server_->setSocketOptions(QLocalServer::UserAccessOption);
    connect(server_, &QLocalServer::newConnection, this, &SingleInstance::acceptConnections);

    if (server_->listen(serverName_)) {
        return true;
    }
    // forwardToRunning() found no instance, so a name in use is a socket left
    // behind by a crashed instance.
    if (server_->serverError() == QAbstractSocket::AddressInUseError) {
        QLocalServer::removeServer(serverName_);
        if (server_->listen(serverName_)) {
            return true;
        }
    }
    qWarning("TriMark: single-instance channel unavailable: %s",
             qPrintable(server_->errorString()));
    return false;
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
            // Too slow: the message is dropped together with the client.
            clients_.insert(socket, std::nullopt);
            socket->abort();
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
    socket->deleteLater();
    if (!message.has_value()) {
        return;
    }
    if (const std::optional<QStringList> paths = decodeOpenMessage(*message)) {
        Q_EMIT openRequested(*paths);
    }
}

} // namespace trimark::app
