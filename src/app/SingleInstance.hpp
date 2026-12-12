/**
 * SPDX-License-Identifier: Apache-2.0
 * @file SingleInstance.hpp
 * @brief Hands files to an already running TriMark over a local socket (ADR 0005).
 */
#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

#include <optional>

class QLocalServer;
class QLocalSocket;

namespace trimark::app {

/**
 * @brief The single-instance channel of TriMark.
 *
 * A new process first calls forwardToRunning(): if an instance answers, the
 * paths are handed over and the process can exit. Otherwise it calls listen()
 * and becomes the instance; every valid message then emits openRequested().
 * The channel is local to the user (user-specific name, user-only access),
 * reads at most kMaxOpenMessageBytes per connection and drops a client that
 * does not finish within two seconds. Received paths are untrusted input.
 */
class SingleInstance final : public QObject {
    Q_OBJECT

public:
    explicit SingleInstance(QString serverName, QObject* parent = nullptr);
    ~SingleInstance() override;

    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    /**
     * @brief The per-user server name of this TriMark installation.
     *
     * `trimark-` plus 16 hex characters of a hash over the organization domain,
     * the application name and the user. On Linux and other Unix systems except
     * macOS it is an absolute path in the user's runtime directory, so the
     * socket never lies in the shared /tmp.
     */
    [[nodiscard]] static QString defaultServerName();

    /** @brief The server name this channel uses. */
    [[nodiscard]] QString serverName() const;

    /**
     * @brief Sends @p paths to a running instance.
     *
     * Blocks for at most @p timeoutMs per step; it runs before any window
     * exists. @return true when an instance received the message.
     */
    [[nodiscard]] bool forwardToRunning(const QStringList& paths, int timeoutMs = 1000) const;

    /**
     * @brief Starts listening as the running instance.
     *
     * A lock file next to the socket serialises concurrent starts. If an
     * instance already answers on the name, its socket is kept and this call
     * fails; a socket nobody answers on (left behind by a crashed instance) is
     * replaced.
     * @return false when the channel could not be opened; the application then
     *         runs without it.
     */
    bool listen();

    /** @brief True while this object is the listening instance. */
    [[nodiscard]] bool isListening() const;

Q_SIGNALS:
    /** @brief A valid message arrived; @p paths may be empty (only activate). */
    void openRequested(const QStringList& paths);

private:
    [[nodiscard]] QString lockFilePath() const;
    void acceptConnections();
    void readClient(QLocalSocket* socket);
    void finishClient(QLocalSocket* socket);

    QString serverName_;
    QLocalServer* server_{nullptr};
    /** @brief Bytes received per open client; std::nullopt once it is rejected. */
    QHash<QLocalSocket*, std::optional<QByteArray>> clients_;
};

} // namespace trimark::app
