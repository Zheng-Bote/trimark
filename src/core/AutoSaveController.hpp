/**
 * SPDX-License-Identifier: Apache-2.0
 * @file AutoSaveController.hpp
 * @brief Debounced auto save driven by edits and pauseable by conflicts.
 */
#pragma once

#include "core/DocumentManager.hpp"

#include <QObject>
#include <QTimer>

namespace trimark::core {

/**
 * @brief Saves the document after an inactivity delay.
 *
 * Every edit restarts a single-shot timer. When it fires, the controller saves
 * through DocumentManager in SaveMode::Auto unless it is paused, the document is
 * read-only or removed, or nothing is dirty. The owner pauses it while a
 * conflict dialog is open or the file was deleted and resumes it after a
 * successful save, Save As, reload or "Keep my version".
 */
class AutoSaveController : public QObject {
    Q_OBJECT

public:
    explicit AutoSaveController(DocumentManager& documentManager, QObject* parent = nullptr);
    ~AutoSaveController() override;

    /** @brief Restarts the inactivity timer; ignored while paused. */
    void schedule();
    void pause();
    void resume();
    /** @brief Stops a pending save without changing the paused state. */
    void cancelPending();
    [[nodiscard]] bool isPaused() const noexcept;

    /**
     * @brief Sets the inactivity delay.
     *
     * MainWindow passes the validated `editor/autosaveDelayMs` setting
     * (500–60000 ms); values below 1 ms are treated as 1 ms.
     */
    void setInterval(int milliseconds);
    [[nodiscard]] int interval() const noexcept;

    static constexpr int kDefaultIntervalMs = 2000;

private:
    void handleTimeout();

    DocumentManager& documentManager_;
    QTimer timer_;
    bool paused_{false};
};

} // namespace trimark::core
