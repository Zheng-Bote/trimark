/**
 * SPDX-License-Identifier: Apache-2.0
 * @file Command.hpp
 * @brief Extension command exposed as a UI action.
 */
#pragma once

#include <QKeySequence>
#include <QString>

#include <functional>

namespace trimark::ext {

/** @brief A command contributed by an extension and shown in the UI. */
struct Command {
    QString id;
    QString text;
    QString iconName;
    QKeySequence shortcut;
    std::function<void()> trigger;
};

} // namespace trimark::ext
