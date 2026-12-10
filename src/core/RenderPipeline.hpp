/**
 * SPDX-License-Identifier: Apache-2.0
 * @file RenderPipeline.hpp
 * @brief Immutable, thread-safe snapshot of the render stages.
 */
#pragma once

#include "core/MarkdownRenderer.hpp"
#include "core/extensions/IHtmlPostprocessor.hpp"
#include "core/extensions/IMarkdownPreprocessor.hpp"
#include "core/extensions/IPreviewAssetProvider.hpp"

#include <QMetaType>
#include <QString>

#include <memory>
#include <vector>

namespace trimark::core {

/** @brief Output of a render pipeline run. */
struct RenderResult {
    QString html;
    /** @brief Headings of the rendered document, collected on the render thread. */
    Outline outline;
    QString documentPath;
    QString rootPath;

    bool operator==(const RenderResult&) const = default;
};

/**
 * @brief Immutable render pipeline: preprocessors -> renderer -> postprocessors.
 *
 * A pipeline owns shared pointers to its stages, so a snapshot stays valid on
 * a worker thread even after the ExtensionRegistry that created it is gone.
 */
class RenderPipeline {
public:
    RenderPipeline(std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>> preprocessors,
                   std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>> postprocessors,
                   std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> assetProviders);

    /** @brief Runs all stages for @p input and returns the rendered result. */
    [[nodiscard]] RenderResult render(const ext::RenderInput& input) const;

    [[nodiscard]] const std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>>&
    preprocessors() const noexcept;
    [[nodiscard]] const std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>>&
    postprocessors() const noexcept;
    [[nodiscard]] const std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>>&
    assetProviders() const noexcept;

private:
    const std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>> preprocessors_;
    const std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>> postprocessors_;
    const std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> assetProviders_;
    MarkdownRenderer renderer_;
};

} // namespace trimark::core

Q_DECLARE_METATYPE(trimark::core::RenderResult)
