/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewBridge.cpp
 * @brief Implementation of the preview bridge.
 */
#include "widgets/PreviewBridge.hpp"

namespace trimark::widgets {

PreviewBridge::PreviewBridge(QObject* parent)
    : QObject(parent)
{
}

PreviewBridge::~PreviewBridge() = default;

} // namespace trimark::widgets
