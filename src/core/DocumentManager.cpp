/**
 * SPDX-License-Identifier: Apache-2.0
 * @file DocumentManager.cpp
 * @brief Implementation of asynchronous document loading.
 */
#include "core/DocumentManager.hpp"

#include "core/TextCodec.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QMetaType>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace trimark::core {

DocumentManager::DocumentManager(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<Document>("trimark::core::Document");
    pool_.setMaxThreadCount(1);
    connect(&watcher_, &QFutureWatcher<LoadOutcome>::finished, this,
            &DocumentManager::handleLoadFinished);
}

DocumentManager::~DocumentManager()
{
    watcher_.disconnect(this);
    pool_.waitForDone();
}

void DocumentManager::open(const QString& path)
{
    requestedPath_ = path;
    const quint64 generation = ++generation_;

    watcher_.setFuture(QtConcurrent::run(&pool_, [path, generation]() -> LoadOutcome {
        LoadOutcome outcome;
        outcome.generation = generation;
        outcome.path = path;

        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            outcome.error = QCoreApplication::translate("DocumentManager", "Cannot open file: %1")
                                .arg(path);
            return outcome;
        }
        const QByteArray bytes = file.readAll();
        const std::expected<DecodedText, DecodeError> decoded = TextCodec::decode(bytes);
        if (!decoded.has_value()) {
            outcome.error = decoded.error().message;
            return outcome;
        }

        Document document;
        document.path = path;
        document.text = decoded->text;
        document.format = decoded->format;
        document.readOnly = decoded->readOnly;
        document.diskHash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
        outcome.document = std::move(document);
        return outcome;
    }));
}

const Document& DocumentManager::current() const noexcept
{
    return current_;
}

QString DocumentManager::currentPath() const
{
    return current_.path;
}

bool DocumentManager::isDirty() const noexcept
{
    return dirty_;
}

void DocumentManager::setText(const QString& text)
{
    if (current_.text == text) {
        return;
    }
    current_.text = text;
    if (!dirty_) {
        dirty_ = true;
        Q_EMIT dirtyChanged(true);
    }
}

void DocumentManager::handleLoadFinished()
{
    const LoadOutcome outcome = watcher_.result();
    if (outcome.generation != generation_ || outcome.path != requestedPath_) {
        return; // stale result for a path that is no longer current
    }
    if (!outcome.document.has_value()) {
        Q_EMIT loadFailed(outcome.error);
        return;
    }

    current_ = *outcome.document;
    if (dirty_) {
        dirty_ = false;
        Q_EMIT dirtyChanged(false);
    }
    Q_EMIT documentLoaded(current_);
}

} // namespace trimark::core
