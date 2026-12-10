/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_extensionregistry.cpp
 * @brief Tests for extension registration and immutable pipeline snapshots.
 */
#include "core/RenderPipeline.hpp"
#include "core/extensions/ExtensionRegistry.hpp"

#include <QString>
#include <QTest>

#include <memory>
#include <utility>
#include <vector>

using trimark::core::ExtensionRegistry;
using trimark::core::RenderPipeline;
using trimark::core::RenderResult;
using trimark::ext::Command;
using trimark::ext::IHtmlPostprocessor;
using trimark::ext::IMarkdownPreprocessor;
using trimark::ext::IPreviewAssetProvider;
using trimark::ext::PreviewAsset;
using trimark::ext::RenderInput;

namespace {

class PrefixPreprocessor final : public IMarkdownPreprocessor {
public:
    explicit PrefixPreprocessor(QString prefix) : prefix_(std::move(prefix)) {}

    [[nodiscard]] QString id() const override { return QStringLiteral("prefix"); }

    [[nodiscard]] QString process(QString markdown, const RenderInput&) const override
    {
        return prefix_ + markdown;
    }

private:
    QString prefix_;
};

class AppendPreprocessor final : public IMarkdownPreprocessor {
public:
    explicit AppendPreprocessor(QString suffix) : suffix_(std::move(suffix)) {}

    [[nodiscard]] QString id() const override { return suffix_; }

    [[nodiscard]] QString process(QString markdown, const RenderInput&) const override
    {
        return markdown + suffix_;
    }

private:
    QString suffix_;
};

class AppendPostprocessor final : public IHtmlPostprocessor {
public:
    explicit AppendPostprocessor(QString suffix) : suffix_(std::move(suffix)) {}

    [[nodiscard]] QString id() const override { return QStringLiteral("append-post"); }

    [[nodiscard]] QString process(QString html, const RenderInput&) const override
    {
        return html + suffix_;
    }

private:
    QString suffix_;
};

class FixedAssetProvider final : public IPreviewAssetProvider {
public:
    [[nodiscard]] QString id() const override { return QStringLiteral("fixed-assets"); }

    [[nodiscard]] std::vector<PreviewAsset> assets() const override
    {
        return {PreviewAsset{PreviewAsset::Kind::Css,
                             QStringLiteral("trimark://app/theme.css"), std::nullopt}};
    }
};

[[nodiscard]] RenderInput sampleInput()
{
    return RenderInput{QStringLiteral("hello"), QStringLiteral("/tmp/doc.md"),
                       QStringLiteral("/tmp")};
}

} // namespace

class TestExtensionRegistry : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void appliesPreprocessorAndPostprocessor();
    void appliesStagesInRegistrationOrder();
    void snapshotOutlivesRegistry();
    void storesCommands();
    void storesAssetProviders();
};

// mvp-reader-1-core AC-9: registered pre- and postprocessors are applied by the pipeline.
void TestExtensionRegistry::appliesPreprocessorAndPostprocessor()
{
    ExtensionRegistry registry;
    registry.registerPreprocessor(std::make_shared<PrefixPreprocessor>(QStringLiteral("PRE-")));
    registry.registerPostprocessor(
        std::make_shared<AppendPostprocessor>(QStringLiteral("<!--post-->")));

    const std::shared_ptr<const RenderPipeline> pipeline = registry.createPipeline();
    const RenderResult result = pipeline->render(sampleInput());
    QVERIFY(result.html.contains(QStringLiteral("PRE-hello")));
    QVERIFY(result.html.endsWith(QStringLiteral("<!--post-->")));
}

// mvp-reader-1-core AC-9: stages run in registration order.
void TestExtensionRegistry::appliesStagesInRegistrationOrder()
{
    ExtensionRegistry registry;
    registry.registerPreprocessor(std::make_shared<AppendPreprocessor>(QStringLiteral("A")));
    registry.registerPreprocessor(std::make_shared<AppendPreprocessor>(QStringLiteral("B")));

    const std::shared_ptr<const RenderPipeline> pipeline = registry.createPipeline();
    const RenderResult result = pipeline->render(sampleInput());
    QVERIFY(result.html.contains(QStringLiteral("helloAB")));
}

// mvp-reader-1-core AC-9: a pipeline snapshot stays valid after the registry is destroyed.
void TestExtensionRegistry::snapshotOutlivesRegistry()
{
    std::shared_ptr<const RenderPipeline> pipeline;
    {
        ExtensionRegistry registry;
        registry.registerPreprocessor(
            std::make_shared<PrefixPreprocessor>(QStringLiteral("X-")));
        pipeline = registry.createPipeline();
    }

    QVERIFY(pipeline);
    const RenderResult result = pipeline->render(sampleInput());
    QVERIFY(result.html.contains(QStringLiteral("X-hello")));
}

// mvp-reader-1-core AC-9: commands are stored with their trigger callback.
void TestExtensionRegistry::storesCommands()
{
    ExtensionRegistry registry;
    int invoked = 0;
    Command command;
    command.id = QStringLiteral("test.command");
    command.text = QStringLiteral("Test command");
    command.iconName = QStringLiteral("test");
    command.shortcut = QKeySequence(QStringLiteral("Ctrl+Shift+T"));
    command.trigger = [&invoked] { ++invoked; };
    registry.registerCommand(command);

    const std::vector<Command> commands = registry.commands();
    QCOMPARE(static_cast<int>(commands.size()), 1);
    QCOMPARE(commands.front().id, QStringLiteral("test.command"));
    QCOMPARE(commands.front().text, QStringLiteral("Test command"));
    commands.front().trigger();
    QCOMPARE(invoked, 1);
}

// mvp-reader-1-core AC-9: asset providers are stored and visible in the pipeline snapshot.
void TestExtensionRegistry::storesAssetProviders()
{
    ExtensionRegistry registry;
    registry.registerAssetProvider(std::make_shared<FixedAssetProvider>());

    QCOMPARE(static_cast<int>(registry.assetProviders().size()), 1);
    const std::shared_ptr<const RenderPipeline> pipeline = registry.createPipeline();
    QCOMPARE(static_cast<int>(pipeline->assetProviders().size()), 1);

    const std::vector<PreviewAsset> assets = pipeline->assetProviders().front()->assets();
    QCOMPARE(static_cast<int>(assets.size()), 1);
    QCOMPARE(assets.front().kind, PreviewAsset::Kind::Css);
    QCOMPARE(assets.front().url, QStringLiteral("trimark://app/theme.css"));
}

QTEST_MAIN(TestExtensionRegistry)
#include "tst_extensionregistry.moc"
