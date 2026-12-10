/**
 * SPDX-License-Identifier: Apache-2.0
 * @file DocumentManager.cpp
 * @brief Implementation of asynchronous loading, saving and file watching.
 */
#include "core/DocumentManager.hpp"

#include "core/TextCodec.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QMetaType>
#include <QSaveFile>
#include <QtConcurrent/QtConcurrentRun>

#include <utility>

namespace {

[[nodiscard]] QByteArray sha256(const QByteArray& bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}

[[nodiscard]] bool readAllBytes(const QString& path, QByteArray& bytes, QString& detail)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        detail = file.errorString();
        return false;
    }
    bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        detail = file.errorString();
        return false;
    }
    return true;
}

} // namespace

namespace trimark::core {

DocumentManager::DocumentManager(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<Document>("trimark::core::Document");
    pool_.setMaxThreadCount(1);

    connect(&watcher_, &QFutureWatcher<LoadOutcome>::finished, this,
            &DocumentManager::handleLoadFinished);
    connect(&saveWatcher_, &QFutureWatcher<SaveOutcome>::finished, this,
            &DocumentManager::handleSaveFinished);
    connect(&watchWatcher_, &QFutureWatcher<WatchOutcome>::finished, this,
            &DocumentManager::handleWatchFinished);
    connect(&fileWatcher_, &QFileSystemWatcher::fileChanged, this,
            &DocumentManager::handleFileChanged);
}

DocumentManager::~DocumentManager()
{
    watcher_.disconnect(this);
    saveWatcher_.disconnect(this);
    watchWatcher_.disconnect(this);
    fileWatcher_.disconnect(this);
    // Release the platform watch before the pools and event loops go away.
    const QStringList watched = fileWatcher_.files();
    if (!watched.isEmpty()) {
        fileWatcher_.removePaths(watched);
    }
    pool_.waitForDone();
}

void DocumentManager::open(const QString& path)
{
    requestedPath_ = path;
    const quint64 generation = ++generation_;

    // A load replaces the document; a save still queued or running for the
    // previous state must not touch the new diskHash when it finishes.
    ++saveGeneration_;
    deferredSave_.reset();
    saveInFlight_ = false;

    watcher_.setFuture(QtConcurrent::run(&pool_, [path, generation]() -> LoadOutcome {
        LoadOutcome outcome;
        outcome.generation = generation;
        outcome.path = path;

        const QFileInfo info(path);
        if (!info.exists() || !info.isFile()) {
            outcome.failure = LoadOutcome::Failure::NotRegularFile;
            return outcome;
        }

        QByteArray bytes;
        QString detail;
        if (!readAllBytes(path, bytes, detail)) {
            outcome.failure = LoadOutcome::Failure::OpenFailed;
            outcome.detail = detail;
            return outcome;
        }
        const std::expected<DecodedText, DecodeError> decoded = TextCodec::decode(bytes);
        if (!decoded.has_value()) {
            outcome.failure = LoadOutcome::Failure::DecodeFailed;
            outcome.detail = decoded.error().message;
            return outcome;
        }

        Document document;
        document.path = path;
        document.text = decoded->text;
        document.format = decoded->format;
        document.readOnly = decoded->readOnly;
        document.diskHash = sha256(bytes);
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

bool DocumentManager::isFileRemoved() const noexcept
{
    return fileRemoved_;
}

bool DocumentManager::isSaveInFlight() const noexcept
{
    return saveInFlight_ || deferredSave_.has_value();
}

void DocumentManager::setText(const QString& text)
{
    if (current_.text == text) {
        return;
    }
    current_.text = text;
    ++revision_;
    if (!dirty_) {
        dirty_ = true;
        Q_EMIT dirtyChanged(true);
    }
}

void DocumentManager::save(SaveMode mode)
{
    if (current_.path.isEmpty()) {
        Q_EMIT saveFailed(tr("No document to save."));
        return;
    }
    if (current_.readOnly) {
        Q_EMIT saveFailed(tr("The document contains invalid UTF-8 and is never written."));
        return;
    }
    enqueueSave(SaveRequest{mode, current_.path, false});
}

void DocumentManager::saveAs(const QString& path)
{
    if (path.isEmpty()) {
        Q_EMIT saveFailed(tr("No file name for Save As."));
        return;
    }
    if (current_.readOnly) {
        Q_EMIT saveFailed(tr("The document contains invalid UTF-8 and is never written."));
        return;
    }
    const QString target = QFileInfo(path).absoluteFilePath();
    const bool sameFile =
        (target == current_.path
         || (!current_.path.isEmpty()
             && QFileInfo(target).canonicalFilePath() == QFileInfo(current_.path).canonicalFilePath()));
    enqueueSave(SaveRequest{SaveMode::Explicit, target, !sameFile});
}

void DocumentManager::enqueueSave(const SaveRequest& request)
{
    if (saveInFlight_) {
        deferredSave_ = request; // newest request wins after the running save
        return;
    }
    startSave(request);
}

void DocumentManager::startSave(const SaveRequest& request)
{
    saveInFlight_ = true;
    const quint64 generation = ++saveGeneration_;
    const SaveSnapshot snapshot{current_.path,
                                current_.text,
                                current_.format,
                                revision_,
                                current_.readOnly,
                                current_.diskHash,
                                observedExternalHash_};
    const SaveMode mode = request.mode;
    const QString target = request.targetPath;
    const bool checkDiskHash = !request.isSaveAs;

    saveWatcher_.setFuture(QtConcurrent::run(
        &pool_, [snapshot, mode, target, checkDiskHash, generation]() -> SaveOutcome {
            SaveOutcome outcome;
            outcome.generation = generation;
            outcome.path = target;
            outcome.revision = snapshot.revision;

            if (snapshot.readOnly) {
                outcome.failure = SaveOutcome::Failure::ReadOnly;
                return outcome;
            }

            const QFileInfo info(target);
            if (info.exists()) {
                QByteArray onDisk;
                QString detail;
                if (!readAllBytes(target, onDisk, detail)) {
                    outcome.failure = SaveOutcome::Failure::ReadFailed;
                    outcome.detail = detail;
                    return outcome;
                }
                const QByteArray onDiskHash = sha256(onDisk);
                if (checkDiskHash) {
                    const bool keepMineAuthorised =
                        mode == SaveMode::KeepMine && !snapshot.observedExternalHash.isEmpty()
                        && onDiskHash == snapshot.observedExternalHash;
                    if (onDiskHash != snapshot.diskHash && !keepMineAuthorised) {
                        outcome.conflict = true;
                        outcome.observedHash = onDiskHash;
                        return outcome;
                    }
                }
            } else if (checkDiskHash && mode == SaveMode::Auto) {
                outcome.removed = true;
                return outcome;
            }

            const QByteArray encoded = TextCodec::encode(snapshot.text, snapshot.format);
            QSaveFile file(target);
            if (!file.open(QIODevice::WriteOnly)) {
                outcome.failure = SaveOutcome::Failure::OpenFailed;
                outcome.detail = file.errorString();
                return outcome;
            }
            if (file.write(encoded) != encoded.size()) {
                outcome.failure = SaveOutcome::Failure::WriteFailed;
                outcome.detail = file.errorString();
                file.cancelWriting();
                return outcome;
            }
            if (!file.commit()) {
                outcome.failure = SaveOutcome::Failure::CommitFailed;
                outcome.detail = file.errorString();
                return outcome;
            }
            outcome.success = true;
            outcome.hash = sha256(encoded);
            return outcome;
        }));
}

void DocumentManager::handleSaveFinished()
{
    saveInFlight_ = false;
    const SaveOutcome outcome = saveWatcher_.result();
    const bool current = outcome.generation == saveGeneration_;

    if (current) {
        if (outcome.conflict) {
            // Remember the hash the user is now looking at, so "Keep my
            // version" is authorised for exactly this content.
            observedExternalHash_ = outcome.observedHash;
            Q_EMIT saveFailed(saveFailureMessage(outcome));
        } else if (outcome.removed) {
            fileRemoved_ = true;
            Q_EMIT saveFailed(saveFailureMessage(outcome));
            Q_EMIT fileRemoved();
        } else if (!outcome.success) {
            Q_EMIT saveFailed(saveFailureMessage(outcome));
        } else {
            applySaveSuccess(outcome);
        }
    }

    if (deferredSave_.has_value()) {
        const SaveRequest request = *deferredSave_;
        deferredSave_.reset();
        startSave(request);
    }
}

void DocumentManager::applySaveSuccess(const SaveOutcome& outcome)
{
    const QString previousPath = current_.path;
    current_.path = outcome.path;
    requestedPath_ = outcome.path;
    current_.diskHash = outcome.hash;
    fileRemoved_ = false;
    observedExternalHash_.clear();
    lastReportedExternalHash_.clear();
    rewatch(previousPath, outcome.path);

    if (revision_ == outcome.revision && dirty_) {
        dirty_ = false;
        Q_EMIT dirtyChanged(false);
    }
    Q_EMIT saved();
}

void DocumentManager::rewatch(const QString& previousPath, const QString& path)
{
    if (!previousPath.isEmpty() && previousPath != path
        && fileWatcher_.files().contains(previousPath)) {
        fileWatcher_.removePath(previousPath);
    }
    // QSaveFile replaces the inode through a rename, so remove and add the
    // path again to re-arm the watch.
    if (fileWatcher_.files().contains(path)) {
        fileWatcher_.removePath(path);
    }
    if (QFileInfo::exists(path)) {
        fileWatcher_.addPath(path);
    }
}

void DocumentManager::rememberWatchPath()
{
    const QStringList watched = fileWatcher_.files();
    if (!watched.isEmpty()) {
        fileWatcher_.removePaths(watched);
    }
    if (!current_.path.isEmpty() && QFileInfo::exists(current_.path)) {
        fileWatcher_.addPath(current_.path);
    }
}

void DocumentManager::handleFileChanged(const QString& path)
{
    if (path != current_.path) {
        return;
    }
    // macOS removes a path from the watcher when the inode disappears; add it
    // again if the file still exists so later changes are reported too.
    if (QFileInfo::exists(path) && !fileWatcher_.files().contains(path)) {
        fileWatcher_.addPath(path);
    }
    enqueueWatch(path);
}

void DocumentManager::enqueueWatch(const QString& path)
{
    watchQueue_.push_back(path);
    if (!watchInFlight_) {
        startNextWatch();
    }
}

void DocumentManager::startNextWatch()
{
    if (watchQueue_.empty() || watchInFlight_) {
        return;
    }
    const QString path = watchQueue_.front();
    watchQueue_.pop_front();
    watchInFlight_ = true;
    watchWatcher_.setFuture(QtConcurrent::run(&pool_, [path]() -> WatchOutcome {
        WatchOutcome outcome;
        outcome.path = path;
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile()) {
            return outcome;
        }
        QByteArray bytes;
        QString detail;
        if (!readAllBytes(path, bytes, detail)) {
            return outcome;
        }
        outcome.exists = true;
        outcome.hash = sha256(bytes);
        return outcome;
    }));
}

void DocumentManager::handleWatchFinished()
{
    watchInFlight_ = false;
    const WatchOutcome outcome = watchWatcher_.result();
    processWatchOutcome(outcome);
    startNextWatch();
}

void DocumentManager::processWatchOutcome(const WatchOutcome& outcome)
{
    if (outcome.path != current_.path) {
        return; // the document changed while the hash task was queued
    }

    if (!outcome.exists) {
        if (!fileRemoved_) {
            fileRemoved_ = true;
            observedExternalHash_.clear();
            lastReportedExternalHash_.clear();
            Q_EMIT fileRemoved();
        }
        return;
    }

    // Compared on the GUI thread against the current diskHash: a save that was
    // queued earlier has already updated it because the pool is serial.
    if (outcome.hash == current_.diskHash) {
        return; // the application's own write
    }
    if (outcome.hash == lastReportedExternalHash_) {
        return; // already reported this content
    }
    lastReportedExternalHash_ = outcome.hash;
    observedExternalHash_ = outcome.hash;
    Q_EMIT externalChange(dirty_);
}

void DocumentManager::handleLoadFinished()
{
    const LoadOutcome outcome = watcher_.result();
    if (outcome.generation != generation_ || outcome.path != requestedPath_) {
        return; // stale result for a path that is no longer current
    }
    if (!outcome.document.has_value()) {
        Q_EMIT loadFailed(failureMessage(outcome));
        return;
    }

    current_ = *outcome.document;
    ++revision_;
    fileRemoved_ = false;
    observedExternalHash_.clear();
    lastReportedExternalHash_.clear();
    rememberWatchPath();

    if (dirty_) {
        dirty_ = false;
        Q_EMIT dirtyChanged(false);
    }
    Q_EMIT documentLoaded(current_);
}

QString DocumentManager::failureMessage(const LoadOutcome& outcome) const
{
    // Translated on the GUI thread; the worker only reports a failure kind.
    switch (outcome.failure) {
    case LoadOutcome::Failure::NotRegularFile:
        break;
    case LoadOutcome::Failure::OpenFailed:
    case LoadOutcome::Failure::ReadFailed:
        return tr("Cannot read file %1: %2").arg(outcome.path, outcome.detail);
    case LoadOutcome::Failure::DecodeFailed:
        return tr("Cannot decode file %1: %2").arg(outcome.path, outcome.detail);
    case LoadOutcome::Failure::None:
        break;
    }
    return tr("Cannot open file: %1").arg(outcome.path);
}

QString DocumentManager::saveFailureMessage(const SaveOutcome& outcome) const
{
    const QString name = QFileInfo(outcome.path).fileName();
    if (outcome.conflict) {
        return tr("%1 was changed on disk and was not overwritten.").arg(name);
    }
    if (outcome.removed) {
        return tr("%1 was deleted; auto save does not recreate it.").arg(name);
    }
    switch (outcome.failure) {
    case SaveOutcome::Failure::ReadOnly:
        return tr("The document contains invalid UTF-8 and is never written.");
    case SaveOutcome::Failure::OpenFailed:
    case SaveOutcome::Failure::ReadFailed:
    case SaveOutcome::Failure::WriteFailed:
    case SaveOutcome::Failure::CommitFailed:
        return tr("Cannot save %1: %2").arg(name, outcome.detail);
    case SaveOutcome::Failure::None:
        break;
    }
    return tr("Cannot save %1.").arg(name);
}

} // namespace trimark::core
