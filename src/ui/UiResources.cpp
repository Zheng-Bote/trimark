/**
 * SPDX-License-Identifier: Apache-2.0
 * @file UiResources.cpp
 * @brief Registration of the UI resources.
 */
#include "ui/UiResources.hpp"

#include <QResource>

#include <mutex>

// Q_INIT_RESOURCE declares and calls the generated initialiser in the global
// namespace, so this wrapper must sit in the global namespace, not in
// trimark::ui (an unnamed namespace would mangle the reference as well).
static void trimarkUiInitResources()
{
    Q_INIT_RESOURCE(trimark_ui_resources);
}

void trimark::ui::ensureUiResources()
{
    // Qt does not deduplicate qRegisterResourceData(); registering the same
    // resource tree on every paint would grow the global resource list.
    static std::once_flag flag;
    std::call_once(flag, trimarkUiInitResources);
}
