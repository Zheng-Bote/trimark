/**
 * SPDX-License-Identifier: Apache-2.0
 * @file ExtensionRegistry.hpp
 * @brief Registration of extension stages and immutable pipeline snapshots.
 */
#pragma once

#include "core/extensions/Command.hpp"
#include "core/extensions/IHtmlPostprocessor.hpp"
#include "core/extensions/IMarkdownPreprocessor.hpp"
#include "core/extensions/IPreviewAssetProvider.hpp"

#include <memory>
#include <mutex>
#include <vector>

namespace trimark::core {

class RenderPipeline;

/**
 * @brief Stores extension stages and creates immutable render snapshots.
 *
 * Registration happens once at start-up. Snapshots hold shared pointers to
 * the stages they use, so they remain valid on worker threads after the
 * registry is destroyed.
 */
class ExtensionRegistry {
public:
    ExtensionRegistry() = default;
    ~ExtensionRegistry() = default;

    ExtensionRegistry(const ExtensionRegistry&) = delete;
    ExtensionRegistry& operator=(const ExtensionRegistry&) = delete;

    void registerPreprocessor(std::shared_ptr<const ext::IMarkdownPreprocessor> preprocessor);
    void registerPostprocessor(std::shared_ptr<const ext::IHtmlPostprocessor> postprocessor);
    void registerAssetProvider(std::shared_ptr<const ext::IPreviewAssetProvider> provider);
    void registerCommand(ext::Command command);

    [[nodiscard]] std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>> preprocessors() const;
    [[nodiscard]] std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>> postprocessors() const;
    [[nodiscard]] std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> assetProviders() const;
    [[nodiscard]] std::vector<ext::Command> commands() const;

    /** @brief Creates an immutable snapshot of the currently registered stages. */
    [[nodiscard]] std::shared_ptr<const RenderPipeline> createPipeline() const;

private:
    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<const ext::IMarkdownPreprocessor>> preprocessors_;
    std::vector<std::shared_ptr<const ext::IHtmlPostprocessor>> postprocessors_;
    std::vector<std::shared_ptr<const ext::IPreviewAssetProvider>> assetProviders_;
    std::vector<ext::Command> commands_;
};

} // namespace trimark::core
