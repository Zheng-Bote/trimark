/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewBridge.hpp
 * @brief Signal-only object exposed to preview.js through QWebChannel.
 */
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace trimark::widgets {

/**
 * @brief C++ to JavaScript bridge of the preview page.
 *
 * The object is registered as "trimark" on the QWebChannel. It carries signals
 * only; no invokable slots exist, so no data flows from the page to C++ except
 * navigation requests handled by PreviewPage.
 */
class PreviewBridge final : public QObject {
    Q_OBJECT

public:
    explicit PreviewBridge(QObject* parent = nullptr);
    ~PreviewBridge() override;

Q_SIGNALS:
    void contentChanged(const QString& html);
    void stylesChanged(const QStringList& cssUrls);
    void scriptsChanged(const QStringList& scriptUrls);
};

} // namespace trimark::widgets
