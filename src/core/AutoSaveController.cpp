/**
 * SPDX-License-Identifier: Apache-2.0
 * @file AutoSaveController.cpp
 * @brief Implementation of the debounced auto save controller.
 */
#include "core/AutoSaveController.hpp"

#include <algorithm>

namespace trimark::core {

AutoSaveController::AutoSaveController(DocumentManager& documentManager, QObject* parent)
    : QObject(parent)
    , documentManager_(documentManager)
{
    timer_.setSingleShot(true);
    timer_.setInterval(kDefaultIntervalMs);
    connect(&timer_, &QTimer::timeout, this, &AutoSaveController::handleTimeout);
}

AutoSaveController::~AutoSaveController()
{
    timer_.stop();
}

void AutoSaveController::schedule()
{
    if (paused_) {
        return;
    }
    timer_.start();
}

void AutoSaveController::pause()
{
    paused_ = true;
    timer_.stop();
}

void AutoSaveController::resume()
{
    paused_ = false;
}

void AutoSaveController::cancelPending()
{
    timer_.stop();
}

bool AutoSaveController::isPaused() const noexcept
{
    return paused_;
}

void AutoSaveController::setInterval(int milliseconds)
{
    timer_.setInterval(std::max(milliseconds, 1));
}

int AutoSaveController::interval() const noexcept
{
    return timer_.interval();
}

void AutoSaveController::handleTimeout()
{
    if (paused_) {
        return;
    }
    if (documentManager_.isSaveInFlight()) {
        // Rule 8: do not stall; retry once the running save has finished.
        if (documentManager_.isDirty()) {
            timer_.start();
        }
        return;
    }
    if (documentManager_.currentPath().isEmpty() || documentManager_.current().readOnly) {
        return;
    }
    if (documentManager_.isFileRemoved() || !documentManager_.isDirty()) {
        return;
    }
    documentManager_.save(SaveMode::Auto);
}

} // namespace trimark::core
