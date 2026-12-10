/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExtensionRegistry.cpp
 * @brief Implementation of extension registration and pipeline snapshots.
 */
#include "core/extensions/ExtensionRegistry.hpp"

#include "core/RenderPipeline.hpp"

#include <mutex>
#include <utility>

namespace trimark::core {

void ExtensionRegistry::registerPreprocessor(
    std::shared_ptr<const ext::IMarkdownPreprocessor> preprocessor)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    preprocessors_.push_back(std::move(preprocessor));
}

void ExtensionRegistry::registerPostprocessor(
    std::shared_ptr<const ext::IHtmlPostprocessor> postprocessor)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    postprocessors_.push_back(std::move(postprocessor));
}

void ExtensionRegistry::registerAssetProvider(
    std::shared_ptr<const ext::IPreviewAssetProvider> provider)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    assetProviders_.push_back(std::move(provider));
}

void ExtensionRegistry::registerCommand(ext::Command command)
{
    const std::lock_guard<std::mutex> lock(mutex_);
    commands_.push_back(std::move(command));
}

std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>>
ExtensionRegistry::preprocessors() const
{
    const std::lock_guard<std::mutex> lock(mutex_);
    return preprocessors_;
}

std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>>
ExtensionRegistry::postprocessors() const
{
    const std::lock_guard<std::mutex> lock(mutex_);
    return postprocessors_;
}

std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>>
ExtensionRegistry::assetProviders() const
{
    const std::lock_guard<std::mutex> lock(mutex_);
    return assetProviders_;
}

std::vector<ext::Command> ExtensionRegistry::commands() const
{
    const std::lock_guard<std::mutex> lock(mutex_);
    return commands_;
}

std::shared_ptr<const RenderPipeline> ExtensionRegistry::createPipeline() const
{
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::make_shared<RenderPipeline>(preprocessors_, postprocessors_, assetProviders_);
}

} // namespace trimark::core
