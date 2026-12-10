/**
 * SPDX-License-Identifier: Apache-2.0
 * @file RenderPipeline.cpp
 * @brief Implementation of the immutable render pipeline.
 */
#include "core/RenderPipeline.hpp"

#include <utility>

namespace trimark::core {

RenderPipeline::RenderPipeline(
    std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>> preprocessors,
    std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>> postprocessors,
    std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> assetProviders)
    : preprocessors_(std::move(preprocessors))
    , postprocessors_(std::move(postprocessors))
    , assetProviders_(std::move(assetProviders))
{
}

RenderResult RenderPipeline::render(const ext::RenderInput& input) const
{
    QString markdown = input.markdown;
    for (const auto& preprocessor : preprocessors_) {
        if (preprocessor) {
            markdown = preprocessor->process(std::move(markdown), input);
        }
    }

    RenderResult result;
    RenderedMarkdown rendered =
        renderer_.render(markdown, input.documentPath, input.rootPath);
    result.html = std::move(rendered.html);
    result.outline = std::move(rendered.outline);
    for (const auto& postprocessor : postprocessors_) {
        if (postprocessor) {
            result.html = postprocessor->process(std::move(result.html), input);
        }
    }
    result.documentPath = input.documentPath;
    result.rootPath = input.rootPath;
    return result;
}

const std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>>&
RenderPipeline::preprocessors() const noexcept
{
    return preprocessors_;
}

const std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>>&
RenderPipeline::postprocessors() const noexcept
{
    return postprocessors_;
}

const std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>>&
RenderPipeline::assetProviders() const noexcept
{
    return assetProviders_;
}

} // namespace trimark::core
