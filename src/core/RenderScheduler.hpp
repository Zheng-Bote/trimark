/**
 * SPDX-License-Identifier: Apache-2.0
 * @file RenderScheduler.hpp
 * @brief Debounced, off-thread render scheduling with newest-result delivery.
 */
#pragma once

#include "core/RenderPipeline.hpp"

#include <QFutureWatcher>
#include <QObject>
#include <QThreadPool>
#include <QTimer>

#include <atomic>
#include <memory>

namespace trimark::core {

/**
 * @brief Debounces render requests and runs them on a private worker pool.
 *
 * The scheduler restarts a single-shot timer on every edit. When it fires, it
 * captures the current immutable pipeline snapshot and input and renders on a
 * one-thread pool. A generation counter drops results that are no longer the
 * newest request.
 */
class RenderScheduler : public QObject {
    Q_OBJECT

public:
    explicit RenderScheduler(QObject* parent = nullptr);
    ~RenderScheduler() override;

    /** @brief Replaces the pipeline snapshot used for future renders. */
    void setPipeline(std::shared_ptr<const RenderPipeline> pipeline);

    /** @brief Sets the debounce interval in milliseconds (default 300). */
    void setDebounceInterval(int milliseconds);
    [[nodiscard]] int debounceInterval() const noexcept;

    /**
     * @brief Requests a render, restarting the debounce timer.
     * @param immediate Renders without debounce (used when opening a file).
     */
    void requestRender(const QString& markdown,
                       const QString& documentPath,
                       const QString& rootPath,
                       bool immediate = false);

Q_SIGNALS:
    void rendered(const trimark::core::RenderResult& result);

private:
    void startRender();

    std::shared_ptr<const RenderPipeline> pipeline_;
    ext::RenderInput pending_;
    quint64 generation_{0};
    quint64 pendingGeneration_{0};
    quint64 runningGeneration_{0};
    std::shared_ptr<std::atomic<quint64>> latestGeneration_{
        std::make_shared<std::atomic<quint64>>(0)};
    QTimer timer_;
    QThreadPool pool_;
    QFutureWatcher<RenderResult> watcher_;
};

} // namespace trimark::core
