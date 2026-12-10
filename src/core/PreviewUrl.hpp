/**
 * SPDX-License-Identifier: Apache-2.0
 * @file PreviewUrl.hpp
 * @brief Single place that builds and parses the trimark://doc URL format.
 */
#pragma once

#include <QString>

namespace trimark::core {

/**
 * @brief Builds and parses trimark://doc/img and trimark://doc/link URLs.
 *
 * The query value "path" carries the percent-encoded UTF-8 absolute path with
 * "/" separators. Links may carry a fragment.
 */
class PreviewUrl {
public:
    PreviewUrl() = delete;

    /** @brief Builds a trimark://doc/img URL for an absolute file path. */
    [[nodiscard]] static QString image(const QString& absolutePath);

    /** @brief Builds a trimark://doc/link URL for an absolute file path. */
    [[nodiscard]] static QString link(const QString& absolutePath, const QString& fragment = {});

    /** @brief Parsed representation of a trimark://doc URL. */
    struct Parsed {
        /** @brief Recognised trimark://doc resource kinds. */
        enum class Type {
            Invalid,
            Image,
            Link,
        };

        Type type{Type::Invalid};
        QString path;
        QString fragment;
    };

    /** @brief Parses a trimark://doc URL; unknown hosts or paths are Invalid. */
    [[nodiscard]] static Parsed parse(const QString& url);

    /** @brief Percent-encodes an absolute path for the "path" query value. */
    [[nodiscard]] static QString encodePath(const QString& absolutePath);

    /** @brief Decodes a "path" query value back to an absolute path. */
    [[nodiscard]] static QString decodePath(const QString& encoded);
};

} // namespace trimark::core
