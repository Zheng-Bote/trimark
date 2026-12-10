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

QString PreviewBridge::html() const
{
    return html_;
}

QStringList PreviewBridge::styles() const
{
    return styleUrls_;
}

QStringList PreviewBridge::scripts() const
{
    return scriptUrls_;
}

void PreviewBridge::setHtml(const QString& html)
{
    if (html_ == html) {
        return;
    }
    html_ = html;
    Q_EMIT contentChanged(html_);
}

void PreviewBridge::setStyles(const QStringList& styleUrls)
{
    if (styleUrls_ == styleUrls) {
        return;
    }
    styleUrls_ = styleUrls;
    Q_EMIT stylesChanged(styleUrls_);
}

void PreviewBridge::setScripts(const QStringList& scriptUrls)
{
    if (scriptUrls_ == scriptUrls) {
        return;
    }
    scriptUrls_ = scriptUrls;
    Q_EMIT scriptsChanged(scriptUrls_);
}

} // namespace trimark::widgets
