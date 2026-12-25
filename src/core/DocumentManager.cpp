/**
 * SPDX-License-Identifier: Apache-2.0
 * @file DocumentManager.cpp
 * @brief Implementation of asynchronous loading, saving and file watching.
 */
#include "core/DocumentManager.hpp"

#include "core/FileIdentity.hpp"
#include "core/TextCodec.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QMetaType>
#include <QSaveFile>
#include <QThread>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <chrono>
#include <utility>

namespace {

/** @brief Time for another program to finish its save; too short to notice. */
constexpr std::chrono::milliseconds kExternalChangeDelay{100};

/** @brief Further attempts after the written file could not replace the old one. */
constexpr int kReplaceRetries = 3;
constexpr std::chrono::milliseconds kReplaceRetryDelay{100};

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
    settleTimer_.setSingleShot(true);
    settleTimer_.setInterval(kExternalChangeDelay);
    connect(&settleTimer_, &QTimer::timeout, this, &DocumentManager::checkSettledFile);
}

DocumentManager::~DocumentManager()
{
    watcher_.disconnect(this);
    saveWatcher_.disconnect(this);
    watchWatcher_.disconnect(this);
    fileWatcher_.disconnect(this);
    settleTimer_.stop();
    // Release the platform watch before the pools and event loops go away.
    const QStringList watched = fileWatcher_.files();
    if (!watched.isEmpty()) {
        fileWatcher_.removePaths(watched);
    }
    pool_.waitForDone();
}

void DocumentManager::open(const QString& path)
{
    // Rule 9: store the absolute, cleaned path; compare canonically elsewhere.
    const QString normalized = path.isEmpty() ? QString() : QFileInfo(path).absoluteFilePath();
    requestedPath_ = normalized;
    const quint64 generation = ++generation_;

    // A load replaces the document: every save still queued or running for the
    // previous state becomes stale, and queued saves are dropped. saveInFlight_
    // is deliberately not cleared here, it mirrors the real pool state.
    ++saveGeneration_;
    ++documentGeneration_;
    loadInFlight_ = true;
    deferredSave_.reset();
    readRetryPath_.clear();

    watcher_.setFuture(QtConcurrent::run(&pool_, [normalized, generation]() -> LoadOutcome {
        LoadOutcome outcome;
        outcome.generation = generation;
        outcome.path = normalized;

        const QFileInfo info(normalized);
        if (!info.exists() || !info.isFile()) {
            outcome.failure = LoadOutcome::Failure::NotRegularFile;
            return outcome;
        }

        QByteArray bytes;
        QString detail;
        if (!readAllBytes(normalized, bytes, detail)) {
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
        document.path = normalized;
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

bool DocumentManager::isLoadInFlight() const noexcept
{
    return loadInFlight_;
}

QByteArray DocumentManager::observedExternalHash() const
{
    return observedExternalHash_;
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
    if (current_.path.isEmpty()) {
        // No document, no target: Save As must never write an empty file.
        Q_EMIT saveFailed(tr("No document to save."));
        return;
    }
    if (path.isEmpty()) {
        Q_EMIT saveFailed(tr("No file name for Save As."));
        return;
    }
    if (current_.readOnly) {
        Q_EMIT saveFailed(tr("The document contains invalid UTF-8 and is never written."));
        return;
    }
    const QString target = QFileInfo(path).absoluteFilePath();
    // Rule 9: another path to the open file, also in another spelling, is a save
    // of the open file, so a change on disk is found before the write.
    const bool sameFile = samePath(target, current_.path);
    enqueueSave(SaveRequest{SaveMode::Explicit, target, !sameFile});
}

bool DocumentManager::close()
{
    // The window refuses to trash a file whose document is busy, so this is the
    // last guard: a running save writes its own snapshot and a pending load
    // would replace the document that the caller is closing.
    if (isSaveInFlight() || isLoadInFlight()) {
        return false;
    }

    // Every outcome that is still running or queued belongs to the closed
    // document from here on and changes nothing.
    ++generation_;
    ++saveGeneration_;
    ++documentGeneration_;
    deferredSave_.reset();
    readRetryPath_.clear();
    settleTimer_.stop();
    watchQueue_.clear();
    const QStringList watched = fileWatcher_.files();
    if (!watched.isEmpty()) {
        fileWatcher_.removePaths(watched);
    }
    current_ = Document{};
    requestedPath_.clear();
    fileRemoved_ = false;
    observedExternalHash_.clear();
    lastReportedExternalHash_.clear();
    if (dirty_) {
        dirty_ = false;
        Q_EMIT dirtyChanged(false);
    }
    Q_EMIT documentClosed();
    return true;
}

void DocumentManager::enqueueSave(const SaveRequest& request)
{
    if (loadInFlight_) {
        // Rule 3: while a load is pending no save starts; it would belong to
        // the document that is being replaced.
        return;
    }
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
    const quint64 documentGeneration = documentGeneration_;
    const SaveSnapshot snapshot{current_.path,
                                current_.text,
                                current_.format,
                                revision_,
                                current_.readOnly,
                                current_.diskHash,
                                observedExternalHash_};

    saveWatcher_.setFuture(QtConcurrent::run(
        &pool_,
        [snapshot, request, generation, documentGeneration,
         replace = replaceFunction_]() -> SaveOutcome {
            SaveOutcome outcome = attemptSave(snapshot, request, replace);
            // Windows refuses to replace a file while another program, such as a
            // virus scanner, has it open. That usually ends quickly. Every
            // attempt checks the hash on disk again before it writes.
            for (int retry = 0;
                 retry < kReplaceRetries && outcome.failure == SaveOutcome::Failure::CommitFailed;
                 ++retry) {
                QThread::sleep(kReplaceRetryDelay);
                outcome = attemptSave(snapshot, request, replace);
            }
            outcome.generation = generation;
            outcome.documentGeneration = documentGeneration;
            return outcome;
        }));
}

DocumentManager::SaveOutcome DocumentManager::attemptSave(const SaveSnapshot& snapshot,
                                                          const SaveRequest& request,
                                                          const ReplaceFunction& replace)
{
    SaveOutcome outcome;
    outcome.path = request.targetPath;
    outcome.revision = snapshot.revision;
    outcome.isSaveAs = request.isSaveAs;
    const bool checkDiskHash = !request.isSaveAs;

    if (snapshot.readOnly) {
        outcome.failure = SaveOutcome::Failure::ReadOnly;
        return outcome;
    }

    // Rule 6: Save As to a different file neither reads nor hashes the target;
    // only a save of the current document checks the disk hash.
    if (checkDiskHash) {
        const QFileInfo info(request.targetPath);
        if (info.exists()) {
            QByteArray onDisk;
            QString detail;
            if (!readAllBytes(request.targetPath, onDisk, detail)) {
                outcome.failure = SaveOutcome::Failure::ReadFailed;
                outcome.detail = detail;
                return outcome;
            }
            const QByteArray onDiskHash = sha256(onDisk);
            const bool keepMineAuthorised =
                request.mode == SaveMode::KeepMine && !snapshot.observedExternalHash.isEmpty()
                && onDiskHash == snapshot.observedExternalHash;
            if (onDiskHash != snapshot.diskHash && !keepMineAuthorised) {
                outcome.conflict = true;
                outcome.observedHash = onDiskHash;
                return outcome;
            }
        } else if (request.mode == SaveMode::Auto) {
            outcome.removed = true;
            return outcome;
        }
    }

    const QByteArray encoded = TextCodec::encode(snapshot.text, snapshot.format);
    QSaveFile file(request.targetPath);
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
    if (!replace(file)) {
        outcome.failure = SaveOutcome::Failure::CommitFailed;
        outcome.detail = file.errorString();
        return outcome;
    }
    outcome.success = true;
    outcome.hash = sha256(encoded);
    return outcome;
}

void DocumentManager::setReplaceFunction(ReplaceFunction function)
{
    replaceFunction_ = std::move(function);
}

void DocumentManager::handleSaveFinished()
{
    saveInFlight_ = false;
    const SaveOutcome outcome = saveWatcher_.result();
    // Rule 3: an outcome changes state only while it still belongs to the
    // loaded document. A save that was running when the user switched still
    // wrote its own file, but it changes nothing about the new document.
    const bool belongsToCurrentDocument =
        outcome.generation == saveGeneration_ && outcome.documentGeneration == documentGeneration_;

    if (belongsToCurrentDocument) {
        if (outcome.conflict) {
            // Remember the hash the user is now looking at, so "Keep my
            // version" is authorised for exactly this content and a later
            // watcher event for it is not reported twice.
            observedExternalHash_ = outcome.observedHash;
            lastReportedExternalHash_ = outcome.observedHash;
            Q_EMIT saveConflict();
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

    // Rule 11: one failure shows one dialog. A queued save of the same failing
    // content would only repeat it; only a Save As may still run afterwards.
    if (belongsToCurrentDocument && !outcome.success && deferredSave_.has_value()
        && !deferredSave_->isSaveAs) {
        deferredSave_.reset();
    }

    // A handler of saved()/saveConflict() may already have started the next
    // save (for example "Keep my version" or another save before a switch);
    // the deferred request then waits for that save instead of racing it.
    if (!saveInFlight_ && deferredSave_.has_value()) {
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
    readRetryPath_.clear();
    rewatch(previousPath, outcome.path);

    if (outcome.isSaveAs) {
        // Rule 3: Save As gives the document a new identity; queued saves of
        // the old document must not run against the new one.
        ++documentGeneration_;
        deferredSave_.reset();
    }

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
    watchAgain(path);
    // Later events do not restart the timer: a file that is written all the
    // time is still reported.
    if (!settleTimer_.isActive()) {
        settleTimer_.start();
    }
}

void DocumentManager::checkSettledFile()
{
    if (current_.path.isEmpty()) {
        return;
    }
    // open() does not stop the timer: if the load fails, this document stays
    // current and its change must still be reported. After a successful load the
    // check compares the new file with its own hash and reports nothing.
    // The file may have been replaced during the delay, so watch it again.
    watchAgain(current_.path);
    enqueueWatch(current_.path);
}

void DocumentManager::watchAgain(const QString& path)
{
    // macOS removes a path from the watcher when the inode disappears; add it
    // again if the file still exists so later changes are reported too.
    if (QFileInfo::exists(path) && !fileWatcher_.files().contains(path)) {
        fileWatcher_.addPath(path);
    }
}

void DocumentManager::setExternalChangeDelay(std::chrono::milliseconds delay)
{
    settleTimer_.setInterval(delay);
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
            outcome.status = WatchOutcome::Status::Missing;
            return outcome;
        }
        QByteArray bytes;
        QString detail;
        if (!readAllBytes(path, bytes, detail)) {
            // Rule 7: an existing but unreadable file is not a deletion.
            outcome.status = WatchOutcome::Status::ReadFailed;
            return outcome;
        }
        outcome.status = WatchOutcome::Status::Ok;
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

    switch (outcome.status) {
    case WatchOutcome::Status::Missing:
        readRetryPath_.clear();
        if (!fileRemoved_) {
            fileRemoved_ = true;
            observedExternalHash_.clear();
            lastReportedExternalHash_.clear();
            Q_EMIT fileRemoved();
        }
        return;
    case WatchOutcome::Status::ReadFailed:
        // Rule 7: re-check once after 250 ms, otherwise ignore. The pre-save
        // hash check still protects the file.
        scheduleReadRetry(outcome.path);
        return;
    case WatchOutcome::Status::Ok:
        readRetryPath_.clear();
        break;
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

void DocumentManager::scheduleReadRetry(const QString& path)
{
    if (readRetryPath_ == path) {
        return; // one re-check per unreadable streak
    }
    readRetryPath_ = path;
    QTimer::singleShot(250, this, [this, path] {
        if (path == current_.path) {
            enqueueWatch(path);
        }
    });
}

void DocumentManager::handleLoadFinished()
{
    const LoadOutcome outcome = watcher_.result();
    if (outcome.generation != generation_ || outcome.path != requestedPath_) {
        return; // stale result; a newer load is still pending
    }
    loadInFlight_ = false;
    if (!outcome.document.has_value()) {
        Q_EMIT loadFailed(failureMessage(outcome));
        return;
    }

    // Rule 3: every successful load creates a new document identity; save
    // outcomes of the previous document are stale from here on.
    ++documentGeneration_;
    current_ = *outcome.document;
    ++revision_;
    fileRemoved_ = false;
    observedExternalHash_.clear();
    lastReportedExternalHash_.clear();
    readRetryPath_.clear();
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
