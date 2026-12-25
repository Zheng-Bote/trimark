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

int PreviewBridge::fontSize() const
{
    return fontSize_;
}

bool PreviewBridge::showFrontmatter() const
{
    return showFrontmatter_;
}

bool PreviewBridge::fullWidth() const
{
    return fullWidth_;
}

QVariantMap PreviewBridge::scrollTarget() const
{
    return scrollTarget_;
}

QVariantMap PreviewBridge::colours() const
{
    return colours_;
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

void PreviewBridge::setFontSize(int pixels)
{
    if (fontSize_ == pixels) {
        return;
    }
    fontSize_ = pixels;
    Q_EMIT fontSizeChanged(fontSize_);
}

void PreviewBridge::setShowFrontmatter(bool show)
{
    if (showFrontmatter_ == show) {
        return;
    }
    showFrontmatter_ = show;
    Q_EMIT showFrontmatterChanged(showFrontmatter_);
}

void PreviewBridge::setFullWidth(bool enabled)
{
    if (fullWidth_ == enabled) {
        return;
    }
    fullWidth_ = enabled;
    Q_EMIT fullWidthChanged(fullWidth_);
}

void PreviewBridge::setColours(const QVariantMap& colours)
{
    if (colours_ == colours) {
        return;
    }
    colours_ = colours;
    Q_EMIT coloursChanged(colours_);
}

void PreviewBridge::setScrollTarget(int seq, const QString& anchorId)
{
    QVariantMap target;
    target.insert(QStringLiteral("seq"), seq);
    target.insert(QStringLiteral("anchor"), anchorId);
    if (target == scrollTarget_) {
        return;
    }
    scrollTarget_ = target;
    Q_EMIT scrollTargetChanged(scrollTarget_);
}

} // namespace trimark::widgets
