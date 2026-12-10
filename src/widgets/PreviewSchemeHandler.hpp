/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewSchemeHandler.hpp
 * @brief Serves trimark://app resources and policy-checked trimark://doc images.
 */
#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWebEngineUrlSchemeHandler>

namespace trimark::widgets {

/**
 * @brief QWebEngineUrlSchemeHandler for the trimark scheme.
 *
 * The app host serves an exact allowlist of Qt resources only. The doc host
 * serves images only for an absolute local path, and only after ResourcePolicy
 * has been re-checked against the directory of the currently shown document;
 * the canonical path is used for both the MIME check and the reply. Every
 * other request is refused.
 */
class PreviewSchemeHandler final : public QWebEngineUrlSchemeHandler {
    Q_OBJECT

public:
    /** @brief Outcome of resolving a trimark request without a job. */
    struct Resolution {
        /** @brief What the handler should do with the request. */
        enum class Status {
            Serve, ///< Reply with mimeType from target.
            Deny,  ///< Refuse the request (RequestDenied).
        };

        Status status{Status::Deny};
        bool isResource{false}; ///< True for :/ resource paths, false for files.
        QString target;         ///< Qt resource path or absolute file path.
        QByteArray mimeType;
    };

    explicit PreviewSchemeHandler(QObject* parent = nullptr);
    ~PreviewSchemeHandler() override;

    /** @brief Directory of the currently shown document (may be empty). */
    void setDocumentDirectory(const QString& directory);
    [[nodiscard]] QString documentDirectory() const;

    /** @brief Sets the additional trimark://app paths of registered assets. */
    void setAssetPaths(const QStringList& paths);
    [[nodiscard]] QStringList assetPaths() const;

    /**
     * @brief Resolves @p url against @p documentDir and the app allowlist.
     * @param url Requested trimark URL.
     * @param documentDir Directory of the currently shown document.
     * @param assetPaths Additional trimark://app paths from preview assets.
     */
    [[nodiscard]] static Resolution resolve(const QUrl& url,
                                            const QString& documentDir,
                                            const QStringList& assetPaths);

    void requestStarted(QWebEngineUrlRequestJob* job) override;

private:
    QString documentDirectory_;
    QStringList assetPaths_;
};

} // namespace trimark::widgets
