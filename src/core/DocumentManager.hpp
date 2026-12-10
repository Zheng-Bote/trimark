/**
 * SPDX-License-Identifier: Apache-2.0
 * @file DocumentManager.hpp
 * @brief Asynchronous document loading with hash-based snapshots.
 */
#pragma once

#include "core/Document.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QThreadPool>

#include <optional>

namespace trimark::core {

/**
 * @brief Owns the current document and loads files off the GUI thread.
 *
 * Loads run on a private one-thread pool. Results for a path that is no
 * longer current are dropped. Saving and file watching are added in a later
 * issue.
 */
class DocumentManager : public QObject {
    Q_OBJECT

public:
    explicit DocumentManager(QObject* parent = nullptr);
    ~DocumentManager() override;

    /** @brief Starts an asynchronous load of @p path. */
    void open(const QString& path);

    /** @brief Current document snapshot (empty until the first successful load). */
    [[nodiscard]] const Document& current() const noexcept;
    [[nodiscard]] QString currentPath() const;
    [[nodiscard]] bool isDirty() const noexcept;

    /** @brief Replaces the in-memory text and marks the document dirty. */
    void setText(const QString& text);

Q_SIGNALS:
    void documentLoaded(const trimark::core::Document& document);
    void loadFailed(const QString& message);
    void dirtyChanged(bool dirty);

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

    void handleLoadFinished();
    [[nodiscard]] QString failureMessage(const LoadOutcome& outcome) const;

    QThreadPool pool_;
    QFutureWatcher<LoadOutcome> watcher_;
    QString requestedPath_;
    quint64 generation_{0};
    Document current_;
    bool dirty_{false};
};

} // namespace trimark::core
