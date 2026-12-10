/**
 * SPDX-License-Identifier: Apache-2.0
 * @file BuildInfo.cpp
 * @brief Implementation of the version queries used by the About dialog.
 */
#include "core/BuildInfo.hpp"

#include "rz_config.hpp"

#include <QtGlobal>

#include <cmark-gfm.h>

namespace trimark::core {

QString applicationVersion()
{
    return QString::fromUtf8(trimark::config::projectVersion.data(),
                             static_cast<int>(trimark::config::projectVersion.size()));
}

QString qtRuntimeVersion()
{
    return QString::fromLatin1(qVersion());
}

QString cmarkGfmVersion()
{
    const char* version = cmark_version_string();
    return version != nullptr ? QString::fromLatin1(version) : QString();
}

} // namespace trimark::core
