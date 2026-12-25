/**
 * SPDX-License-Identifier: Apache-2.0
 * @file DocumentManager.hpp
 * @brief Asynchronous document loading, saving and file watching.
 */
#pragma once

#include "core/Document.hpp"

#include <QByteArray>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QObject>
#include <QSaveFile>
#include <QString>
#include <QThreadPool>
#include <QTimer>

#include <chrono>
#include <deque>
#include <functional>
#include <optional>

namespace trimark::core {

/** @brief How a save was requested; decides which conflicts are acceptable. */
enum class SaveMode {
    Auto,     ///< Background save; never recreates a removed file.
    Explicit, ///< File -> Save; may recreate a removed file.
    KeepMine, ///< "Keep my version"; authorised only for the observed disk hash.
};

/**
 * @brief Owns the current document, loads, saves and watches its file.
 *
 * Loads, saves and watcher hashes run on a private one-thread pool, so they are
 * serialised and never block the GUI thread. Saves work on an immutable
 * snapshot; a result is applied on the GUI thread only when it still belongs to
 * the newest request. Every save checks the hash on disk first, so a file
 * changed by another program is never overwritten silently. The watcher reports
 * external changes and deletions; a change whose hash equals the recorded
 * diskHash is the application's own write and is ignored.
 */
class DocumentManager : public QObject {
    Q_OBJECT

public:
    /**
     * @brief Replaces the target with the written file; false when it failed.
     *
     * Runs on the worker thread. The default calls QSaveFile::commit(); tests
     * inject a function to simulate a file that another program has open.
     */
    using ReplaceFunction = std::function<bool(QSaveFile& file)>;

    explicit DocumentManager(QObject* parent = nullptr);
    ~DocumentManager() override;

    /** @brief Starts an asynchronous load of @p path. */
    void open(const QString& path);

    /** @brief Saves the current document to its path according to @p mode. */
    void save(SaveMode mode);
    /** @brief Saves the current document to @p path (recreates it if needed). */
    void saveAs(const QString& path);

    /**
     * @brief Closes the current document without saving it.
     *
     * @return False and no change while a save or a load is in flight; the
     *         caller asks again later. Otherwise every late load, save or watch
     *         outcome becomes stale, the watched path is removed, path, text,
     *         hash and dirty state are cleared and documentClosed() is emitted
     *         once. Only the system trash may call this after moving a file.
     */
    [[nodiscard]] bool close();


    /** @brief Current document snapshot (empty until the first successful load). */
    [[nodiscard]] const Document& current() const noexcept;
    [[nodiscard]] QString currentPath() const;
    [[nodiscard]] bool isDirty() const noexcept;
    /** @brief True after the file vanished on disk until the next save or load. */
    [[nodiscard]] bool isFileRemoved() const noexcept;
    /** @brief True while a save runs or a deferred save waits for it. */
    [[nodiscard]] bool isSaveInFlight() const noexcept;
    /** @brief True while a load runs and no document may be saved. */
    [[nodiscard]] bool isLoadInFlight() const noexcept;
    /**
     * @brief Hash of the newest external content reported but not applied yet.
     *
     * Empty when no external change is pending. A conflict dialog records the
     * value it was opened for, so a deferred watcher result about exactly this
     * content is not offered again.
     */
    [[nodiscard]] QByteArray observedExternalHash() const;

    /**
     * @brief Sets the time between a watcher event and reading the file.
     *
     * Some programs empty a file before they write it. The delay lets such a
     * save finish, so it is reported as one external change, not as two.
     */
    void setExternalChangeDelay(std::chrono::milliseconds delay);

    /** @brief Sets how later saves replace the target file. */
    void setReplaceFunction(ReplaceFunction function);

    /** @brief Replaces the in-memory text and marks the document dirty. */
    void setText(const QString& text);

Q_SIGNALS:
    void documentLoaded(const trimark::core::Document& document);
    void loadFailed(const QString& message);
    void dirtyChanged(bool dirty);
    void saved();
    /** @brief A pre-save hash check found a changed file; the dialog decides. */
    void saveConflict();
    void saveFailed(const QString& message);
    void externalChange(bool hasLocalChanges);
    void fileRemoved();
    /** @brief close() cleared the document; nothing of it is current anymore. */
    void documentClosed();

private:
    struct LoadOutcome {
        /** @brief Why a load produced no document. */
        enum class Failure {
            None,
            NotRegularFile,
            OpenFailed,
            ReadFailed,
            DecodeFailed,
        };

        quint64 generation{0};
        QString path;
        std::optional<Document> document;
        Failure failure{Failure::None};
        QString detail;
    };

    struct SaveRequest {
        SaveMode mode{SaveMode::Explicit};
        QString targetPath;
        bool isSaveAs{false};
    };

    struct SaveSnapshot {
        QString path;
        QString text;
        TextFormat format;
        quint64 revision{0};
        bool readOnly{false};
        QByteArray diskHash;
        QByteArray observedExternalHash;
    };

    struct SaveOutcome {
        /** @brief Why a save wrote nothing. */
        enum class Failure {
            None,
            ReadOnly,
            OpenFailed,
            ReadFailed,
            WriteFailed,
            CommitFailed,
        };

        quint64 generation{0};
        quint64 documentGeneration{0};
        QString path;
        quint64 revision{0};
        bool isSaveAs{false};
        bool success{false};
        bool conflict{false};
        bool removed{false};
        QByteArray hash;
        QByteArray observedHash;
        Failure failure{Failure::None};
        QString detail;
    };

    struct WatchOutcome {
        /** @brief Why a watch task produced no hash. */
        enum class Status {
            Ok,
            Missing,
            ReadFailed,
        };

        QString path;
        Status status{Status::Missing};
        QByteArray hash;
    };

    void handleLoadFinished();
    void handleSaveFinished();
    void handleWatchFinished();
    [[nodiscard]] QString failureMessage(const LoadOutcome& outcome) const;
    [[nodiscard]] QString saveFailureMessage(const SaveOutcome& outcome) const;

    void enqueueSave(const SaveRequest& request);
    void startSave(const SaveRequest& request);
    /** @brief Checks the hash on disk and writes once; runs on the worker thread. */
    [[nodiscard]] static SaveOutcome attemptSave(const SaveSnapshot& snapshot,
                                                 const SaveRequest& request,
                                                 const ReplaceFunction& replace);
    void applySaveSuccess(const SaveOutcome& outcome);
    void rewatch(const QString& previousPath, const QString& path);
    void rememberWatchPath();
    void handleFileChanged(const QString& path);
    void checkSettledFile();
    void watchAgain(const QString& path);
    void enqueueWatch(const QString& path);
    void startNextWatch();
    void processWatchOutcome(const WatchOutcome& outcome);
    void scheduleReadRetry(const QString& path);

    ReplaceFunction replaceFunction_{[](QSaveFile& file) { return file.commit(); }};
    QThreadPool pool_;
    QFutureWatcher<LoadOutcome> watcher_;
    QFutureWatcher<SaveOutcome> saveWatcher_;
    QFutureWatcher<WatchOutcome> watchWatcher_;
    QFileSystemWatcher fileWatcher_;
    /** @brief Runs from the first watcher event until the file is read. */
    QTimer settleTimer_;

    QString requestedPath_;
    quint64 generation_{0};
    quint64 saveGeneration_{0};
    /** @brief Identity of the loaded document; saves of older ones are stale. */
    quint64 documentGeneration_{0};
    quint64 revision_{0};
    Document current_;
    bool dirty_{false};
    bool fileRemoved_{false};
    bool saveInFlight_{false};
    bool loadInFlight_{false};
    std::optional<SaveRequest> deferredSave_;
    QByteArray observedExternalHash_;
    QByteArray lastReportedExternalHash_;
    std::deque<QString> watchQueue_;
    bool watchInFlight_{false};
    QString readRetryPath_;
};

} // namespace trimark::core
