/**
 * SPDX-License-Identifier: Apache-2.0
 * @file RenderScheduler.cpp
 * @brief Implementation of debounced, off-thread rendering.
 */
#include "core/RenderScheduler.hpp"

#include <QMetaType>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <atomic>
#include <utility>

namespace {

constexpr int kDefaultDebounceMs = 300;

} // namespace

namespace trimark::core {

RenderScheduler::RenderScheduler(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<RenderResult>("trimark::core::RenderResult");
    pool_.setMaxThreadCount(1);
    timer_.setSingleShot(true);
    timer_.setInterval(kDefaultDebounceMs);

    connect(&timer_, &QTimer::timeout, this, &RenderScheduler::startRender);
    connect(&watcher_, &QFutureWatcher<RenderResult>::finished, this, [this] {
        if (runningGeneration_ != generation_) {
            return; // a newer request exists; only the newest result is delivered
        }
        Q_EMIT rendered(watcher_.result());
    });
}

RenderScheduler::~RenderScheduler()
{
    timer_.stop();
    watcher_.disconnect(this);
    pool_.waitForDone();
}

void RenderScheduler::setPipeline(std::shared_ptr<const RenderPipeline> pipeline)
{
    pipeline_ = std::move(pipeline);
}

void RenderScheduler::setDebounceInterval(int milliseconds)
{
    timer_.setInterval(std::max(milliseconds, 1));
}

int RenderScheduler::debounceInterval() const noexcept
{
    return timer_.interval();
}

void RenderScheduler::requestRender(const QString& markdown,
                                    const QString& documentPath,
                                    const QString& rootPath,
                                    bool immediate)
{
    pending_.markdown = markdown;
    pending_.documentPath = documentPath;
    pending_.rootPath = rootPath;
    pendingGeneration_ = ++generation_;
    latestGeneration_->store(pendingGeneration_, std::memory_order_release);

    if (immediate) {
        timer_.stop();
        startRender();
    } else {
        timer_.start();
    }
}

void RenderScheduler::startRender()
{
    if (!pipeline_) {
        return;
    }

    runningGeneration_ = pendingGeneration_;
    const quint64 taskGeneration = pendingGeneration_;
    std::shared_ptr<const RenderPipeline> pipeline = pipeline_;
    const ext::RenderInput input = pending_;
    const std::shared_ptr<std::atomic<quint64>> latestGeneration = latestGeneration_;
    watcher_.setFuture(
        QtConcurrent::run(&pool_, [pipeline, input, taskGeneration, latestGeneration] {
            if (taskGeneration != latestGeneration->load(std::memory_order_acquire)) {
                return RenderResult{}; // superseded while queued; result is dropped
            }
            return pipeline->render(input);
        }));
}

} // namespace trimark::core
