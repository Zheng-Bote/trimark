/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_previewwidget.cpp
 * @brief Tests for the preview profile, shell loading and bridge updates.
 */
#include "widgets/PreviewBridge.hpp"
#include "widgets/PreviewPage.hpp"
#include "widgets/PreviewWidget.hpp"

#include "TestFiles.hpp"
#include "core/ColourScheme.hpp"
#include "core/RenderPipeline.hpp"
#include "core/extensions/ExtensionRegistry.hpp"
#include "extensions/FrontmatterExtension.hpp"
#include "extensions/GithubThemeAssets.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEventLoop>
#include <QFile>
#include <QMetaMethod>
#include <QMetaType>
#include <QMimeData>
#include <QPointF>
#include <QPointer>
#include <QRegularExpression>
#include <QSharedPointer>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineUrlScheme>
#include <QWebEngineView>

#include <cmath>
#include <memory>
#include <optional>
#include <vector>

using trimark::core::contrastRatio;
using trimark::core::CustomColours;
using trimark::core::derivePreviewPalette;
using trimark::core::parseHexColour;
using trimark::core::PreviewPalette;
using trimark::core::RenderResult;
using trimark::core::Theme;
using trimark::ext::PreviewAsset;
using trimark::widgets::PreviewBridge;
using trimark::widgets::PreviewPage;
using trimark::widgets::PreviewWidget;

namespace {

constexpr int kShellTimeout = 30000;

class LightAssets final : public trimark::ext::IPreviewAssetProvider {
public:
    [[nodiscard]] QString id() const override
    {
        return QStringLiteral("test.light");
    }

    [[nodiscard]] std::vector<PreviewAsset> assets() const override
    {
        return {
            PreviewAsset{PreviewAsset::Kind::Css,
                         QStringLiteral("trimark://app/css/test-light.css"), Theme::Light},
            PreviewAsset{PreviewAsset::Kind::Css,
                         QStringLiteral("trimark://app/css/test-shared.css"), std::nullopt},
        };
    }
};

class DarkAssets final : public trimark::ext::IPreviewAssetProvider {
public:
    [[nodiscard]] QString id() const override
    {
        return QStringLiteral("test.dark");
    }

    [[nodiscard]] std::vector<PreviewAsset> assets() const override
    {
        return {
            PreviewAsset{PreviewAsset::Kind::Css,
                         QStringLiteral("trimark://app/css/test-dark.css"), Theme::Dark},
            PreviewAsset{PreviewAsset::Kind::Script,
                         QStringLiteral("trimark://app/preview/test.js"), std::nullopt},
        };
    }
};

[[nodiscard]] QString longHtml(const QString& marker, int paragraphs)
{
    QString html;
    for (int index = 0; index < paragraphs; ++index) {
        html += QStringLiteral("<p>line %1</p>").arg(index);
    }
    html += QStringLiteral("<p id=\"marker\">%1</p>").arg(marker);
    return html;
}

/** @brief Runs @p script and returns its value, or an empty variant on timeout. */
[[nodiscard]] QVariant evalJs(QWebEnginePage* page, const QString& script,
                              int timeoutMs = 15000)
{
    struct State {
        QVariant value;
        bool done{false};
    };

    if (page == nullptr) {
        return {};
    }
    const auto loop = std::make_shared<QEventLoop>();
    const auto state = std::make_shared<State>();
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, loop.get(), &QEventLoop::quit);
    page->runJavaScript(script, [loop, state](const QVariant& value) {
        state->value = value;
        state->done = true;
        loop->quit();
    });
    timer.start(timeoutMs);
    loop->exec();
    return state->value;
}

/**
 * @brief Waits until the page has run the frame callbacks queued so far.
 *
 * The page restores the scroll position once more in the next animation frame
 * after a body change. A test that scrolls before that frame is scrolled back.
 */
[[nodiscard]] bool waitForAnimationFrame(QWebEnginePage* page)
{
    (void)evalJs(page, QStringLiteral("window.trimarkTestFrame = false;"
                                      "window.requestAnimationFrame(function () {"
                                      "window.trimarkTestFrame = true; }); true"));
    return QTest::qWaitFor(
        [page] {
            return evalJs(page, QStringLiteral("window.trimarkTestFrame === true")).toBool();
        },
        10000);
}

[[nodiscard]] QString markerScript()
{
    return QStringLiteral("document.getElementById('marker') ? "
                          "document.getElementById('marker').textContent : ''");
}

[[nodiscard]] QString scrollRatioScript()
{
    return QStringLiteral("String((window.scrollY || 0) / "
                          "Math.max(document.documentElement.scrollHeight, 1))");
}

/** @brief Computed value of @p property on the first @p selector match. */
[[nodiscard]] QString styleScript(const QString& selector, const QString& property)
{
    return QStringLiteral("(function(){var e=document.querySelector(\"%1\");"
                          "return e ? getComputedStyle(e).getPropertyValue(\"%2\") : \"\";})()")
        .arg(selector, property);
}

/** @brief State of the front matter block as `collapsed|summary|key|value|h1`. */
[[nodiscard]] QString frontmatterScript()
{
    return QStringLiteral("(function(){"
                          "var d=document.querySelector(\"details.trimark-frontmatter\");"
                          "if(!d){return \"\";}"
                          "var s=d.querySelector(\"summary\");"
                          "var th=d.querySelector(\"tr th\");"
                          "var td=d.querySelector(\"tr td\");"
                          "return (d.open?\"open\":\"closed\")+\"|\""
                          "+(s?s.textContent:\"\")+\"|\"+(th?th.textContent:\"\")+\"|\""
                          "+(td?td.textContent:\"\")+\"|\""
                          "+(document.querySelector(\"#content h1\")?\"h1\":\"\");})()");
}

/** @brief Renders @p markdown through the front matter pipeline stages. */
[[nodiscard]] RenderResult renderFrontmatter(const QString& markdown,
                                             const QString& documentPath,
                                             const QString& rootPath)
{
    trimark::core::ExtensionRegistry registry;
    registry.registerPreprocessor(trimark::extensions::FrontmatterExtension::preprocessor());
    registry.registerPostprocessor(trimark::extensions::FrontmatterExtension::postprocessor());
    const std::shared_ptr<const trimark::core::RenderPipeline> pipeline = registry.createPipeline();

    trimark::ext::RenderInput input;
    input.markdown = markdown;
    input.documentPath = documentPath;
    input.rootPath = rootPath;
    return pipeline->render(input);
}

[[nodiscard]] QString frontmatterMarkdown()
{
    return QStringLiteral("---\n"
                          "title: Hello\n"
                          "tags:\n"
                          "  - markdown\n"
                          "---\n"
                          "\n"
                          "# Body\n");
}

/** @brief Long HTML whose second anchored heading sits far below the first. */
[[nodiscard]] QString anchorHtml()
{
    QString html = QStringLiteral("<h1><a id=\"user-content-top\" class=\"trimark-anchor\" "
                                  "aria-hidden=\"true\"></a>Top</h1>");
    for (int index = 0; index < 200; ++index) {
        html += QStringLiteral("<p>filler %1</p>").arg(index);
    }
    html += QStringLiteral("<h2><a id=\"user-content-late\" class=\"trimark-anchor\" "
                           "aria-hidden=\"true\"></a>Late</h2>");
    for (int index = 0; index < 40; ++index) {
        html += QStringLiteral("<p>tail %1</p>").arg(index);
    }
    return html;
}

/** @brief Top of the heading that contains the anchor @p id, in CSS pixels. */
[[nodiscard]] QString headingTopScript(const QString& id)
{
    return QStringLiteral("(function(){var a=document.getElementById(\"%1\");"
                          "var h=a?a.closest(\"h1,h2,h3,h4,h5,h6\"):null;"
                          "return h?String(h.getBoundingClientRect().top):\"\";})()")
        .arg(id);
}

[[nodiscard]] QString scrollYScript()
{
    return QStringLiteral("String(window.scrollY || 0)");
}

/** @brief CSS `rgb(r, g, b)` form of an opaque colour. */
[[nodiscard]] QString rgbText(const QColor& colour)
{
    return QStringLiteral("rgb(%1, %2, %3)")
        .arg(colour.red())
        .arg(colour.green())
        .arg(colour.blue());
}

} // namespace

class TestPreviewWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void profileIsOffTheRecordAndHardened();
    void shellDeclaresCsp();
    void loadsShellOnceAndUpdatesContent();
    void keepsScrollPositionAcrossUpdates();
    void stylesFollowRegistrationOrderAndTheme();
    void scriptsChangeOnlyWhenTheListChanges();
    void themeChangeSwitchesStylesWithoutReload();
    void inPageAnchorNavigationNeverNavigates();
    void scrollsToTheHeadingAnchor();
    void followsInPageLinksToTheAnchor();
    void scrollsImmediatelyAfterBridgeRecreation();
    void bridgeRecreationDoesNotScroll();
    void repeatedScrollToTheSameAnchorScrollsAgain();
    void anchorScrollWinsOverAPendingScrollRestore();
    void recreatesBridgeAfterDeletion();
    void destroysPageBeforeProfileWithoutWarning();
    void dropsOnTheFocusProxyAreForwarded();
    void rendersFrontmatterAsACollapsedBlock();
    void frontmatterVisibilityTogglesWithoutRendering();
    void frontmatterToggleKeepsTheScrollPosition();
    void unchangedFrontmatterLeavesTheScrollPositionAlone();
    void centresTheColumnWithTheConfiguredFontSize();
    void fullWidthUsesTheWholePanelAndRestoresTheColumn();
    void fullWidthToggleKeepsTheScrollPosition();
    void recreatedBridgeKeepsTheFullWidthState();
    void fontSizeChangesKeepTheScrollPositionWithoutRendering();
    void pageBackgroundFollowsTheTheme();
    void customPreviewColoursApplyWithoutRendering();
    void partialPreviewColoursFollowTheTheme();
    void derivedPreviewColoursMatchThePublishedPalette();
    void customColoursOverrideTheThemeOwnColours();
    void resettingPreviewColoursRestoresTheTheme();
    void invalidColourMapLeavesThemeColours();
    void lightCustomColoursOnTheDarkThemeFollowTheCustomPalette();
    void cspStaysIdenticalAndTheNewBridgePropertiesAreReadOnly();

private:
    [[nodiscard]] RenderResult renderResult(const QString& html) const;

    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<PreviewWidget> widget_;
    QString markdown_;
};

void TestPreviewWidget::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());

    markdown_ = dir_->path() + QStringLiteral("/page.md");
    QVERIFY(trimark::test::writeFile(markdown_, QByteArray("# page\n")));

    widget_ = std::make_unique<PreviewWidget>();
    widget_->resize(900, 700);
}

void TestPreviewWidget::cleanup()
{
    widget_.reset();
    dir_.reset();
}

RenderResult TestPreviewWidget::renderResult(const QString& html) const
{
    RenderResult result;
    result.documentPath = markdown_;
    result.rootPath = dir_->path();
    result.html = html;
    return result;
}

// mvp-reader-2-preview AC-4: each preview uses an off-the-record profile with hardened settings.
void TestPreviewWidget::profileIsOffTheRecordAndHardened()
{
    QWebEngineProfile* profile = widget_->profile();
    QVERIFY(profile != nullptr);
    QVERIFY(profile->isOffTheRecord());

    QWebEngineSettings* settings = profile->settings();
    QVERIFY(!settings->testAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::JavascriptCanOpenWindows));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::JavascriptCanAccessClipboard));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::PluginsEnabled));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::DnsPrefetchEnabled));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::HyperlinkAuditingEnabled));
    QVERIFY(!settings->testAttribute(QWebEngineSettings::NavigateOnDropEnabled));
}

// mvp-reader-2-preview AC-4: the shell resource carries the specified CSP.
void TestPreviewWidget::shellDeclaresCsp()
{
    QFile shell(QStringLiteral(":/preview/shell.html"));
    QVERIFY(shell.open(QIODevice::ReadOnly));
    const QString content = QString::fromUtf8(shell.readAll());

    QVERIFY(content.contains(
        QStringLiteral("default-src 'none'; script-src trimark://app; style-src trimark://app; "
                       "img-src trimark://doc trimark://app; connect-src 'none'; "
                       "frame-src 'none'; object-src 'none'; base-uri 'none'; "
                       "form-action 'none'")));
    QVERIFY(content.contains(QStringLiteral("trimark://app/preview/preview.js")));
    QVERIFY(content.contains(QStringLiteral("trimark://app/qtwebchannel/qwebchannel.js")));
}

// mvp-reader-2-preview AC-3: the shell loads once and later content replaces the body.
void TestPreviewWidget::loadsShellOnceAndUpdatesContent()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);

    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">first</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);

    // Content set before the channel handshake is part of the initial state.
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("first"));
    QCOMPARE(widget_->bridge()->property("html").toString(),
             QStringLiteral("<p id=\"marker\">first</p>"));

    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">second</p>")));
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("second"));
    QCOMPARE(loadSpy.count(), 1);
}

// mvp-reader-2-preview AC-3: replacing the body keeps the relative scroll position.
void TestPreviewWidget::keepsScrollPositionAcrossUpdates()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);

    widget_->setContent(renderResult(longHtml(QStringLiteral("first"), 300)));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);
    widget_->show();

    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("first"));

    QVERIFY(waitForAnimationFrame(widget_->page()));
    QTRY_VERIFY(evalJs(widget_->page(),
                       QStringLiteral("window.scrollTo(0, 600); String(window.scrollY)"))
                    .toInt()
                > 0);
    const double before = evalJs(widget_->page(), scrollRatioScript()).toDouble();
    QVERIFY(before > 0.0);

    widget_->setContent(renderResult(longHtml(QStringLiteral("second"), 500)));
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("second"));

    double after = 0.0;
    const auto keepsRatio = [&]() {
        after = evalJs(widget_->page(), scrollRatioScript()).toDouble();
        return std::abs(after - before) <= 0.02;
    };
    QTRY_VERIFY_WITH_TIMEOUT(keepsRatio(), 10000);
    QCOMPARE(loadSpy.count(), 1);
}

// mvp-reader-2-preview AC-7: all CSS assets apply in registration order for the theme.
void TestPreviewWidget::stylesFollowRegistrationOrderAndTheme()
{
    widget_->setAssetProviders(
        {std::make_shared<LightAssets>(), std::make_shared<DarkAssets>()});
    widget_->applyTheme(Theme::Light);

    QCOMPARE(widget_->styleUrls(),
             QStringList({QStringLiteral("trimark://app/css/test-light.css"),
                          QStringLiteral("trimark://app/css/test-shared.css")}));

    widget_->applyTheme(Theme::Dark);
    QCOMPARE(widget_->styleUrls(),
             QStringList({QStringLiteral("trimark://app/css/test-shared.css"),
                          QStringLiteral("trimark://app/css/test-dark.css")}));
    QCOMPARE(widget_->scriptUrls(),
             QStringList({QStringLiteral("trimark://app/preview/test.js")}));
    QCOMPARE(widget_->bridge()->property("styles").toStringList(), widget_->styleUrls());
    QCOMPARE(widget_->bridge()->property("scripts").toStringList(), widget_->scriptUrls());
}

// mvp-reader-2-preview AC-7: scriptsChanged is only emitted when the script list changes.
void TestPreviewWidget::scriptsChangeOnlyWhenTheListChanges()
{
    widget_->setAssetProviders({std::make_shared<DarkAssets>()});
    widget_->applyTheme(Theme::Light);
    QCOMPARE(widget_->scriptUrls(),
             QStringList({QStringLiteral("trimark://app/preview/test.js")}));

    QSignalSpy scriptsSpy(widget_->bridge(), &PreviewBridge::scriptsChanged);
    widget_->applyTheme(Theme::Dark);
    QCOMPARE(widget_->scriptUrls(),
             QStringList({QStringLiteral("trimark://app/preview/test.js")}));
    QCOMPARE(scriptsSpy.count(), 0);

    widget_->setAssetProviders({std::make_shared<LightAssets>()});
    QCOMPARE(widget_->scriptUrls(), QStringList());
    QCOMPARE(scriptsSpy.count(), 1);
}

// mvp-reader-2-preview AC-7: a theme change swaps the linked CSS without a reload.
void TestPreviewWidget::themeChangeSwitchesStylesWithoutReload()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);

    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(renderResult(QStringLiteral("<p>text</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);

    const QString linkScript =
        QStringLiteral("(function(){var l=document.querySelector('link[data-trimark-style]');"
                       "return l ? l.href : '';})()");
    QTRY_VERIFY(evalJs(widget_->page(), linkScript)
                    .toString()
                    .contains(QStringLiteral("github-markdown-light.css")));

    widget_->applyTheme(Theme::Dark);
    QTRY_VERIFY(evalJs(widget_->page(), linkScript)
                    .toString()
                    .contains(QStringLiteral("github-markdown-dark.css")));
    QCOMPARE(loadSpy.count(), 1);
}

// document-outline AC-5: a fragment link into the loaded page is reported as an
// in-page link and never accepted as a navigation.
void TestPreviewWidget::inPageAnchorNavigationNeverNavigates()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(renderResult(QStringLiteral("<p>text</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);

    auto* page = static_cast<PreviewPage*>(widget_->page());
    QVERIFY(page != nullptr);
    QSignalSpy external(page, &PreviewPage::externalLinkRequested);
    QSignalSpy local(page, &PreviewPage::openFileRequested);
    QSignalSpy inPage(page, &PreviewPage::inPageLinkRequested);

    const QUrl anchor(PreviewPage::shellUrl().toString() + QStringLiteral("#section"));
    const QUrl before = page->url();
    QVERIFY(!page->acceptNavigationRequest(anchor, QWebEnginePage::NavigationTypeLinkClicked,
                                           true));
    QCOMPARE(inPage.count(), 1);
    QCOMPARE(inPage.at(0).at(0).toString(), QStringLiteral("section"));
    QCOMPARE(page->url(), before);
    QCOMPARE(external.count(), 0);
    QCOMPARE(local.count(), 0);
}

// document-outline AC-4: scrolling to a heading anchor moves it to the top of
// the viewport; an unknown anchor keeps the current position.
void TestPreviewWidget::scrollsToTheHeadingAnchor()
{
    widget_->setContent(renderResult(anchorHtml()));
    widget_->show();

    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(widget_->page(),
               QStringLiteral("!!document.getElementById('user-content-late')"))
            .toBool(),
        kShellTimeout);
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("window.scrollTo(0, 0); "
                                                       "String(window.scrollY)"))
                     .toInt(),
                 0);

    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    const auto atTop = [this] {
        const double top =
            evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble();
        return std::abs(top) <= 8.0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(atTop(), 10000);

    // The eval that reads the position runs after the channel message, so a
    // missing anchor has already been ignored when this compares.
    const int before = evalJs(widget_->page(), scrollYScript()).toInt();
    QVERIFY(before > 0);
    widget_->scrollToAnchor(QStringLiteral("user-content-missing"));
    QCOMPARE(evalJs(widget_->page(), scrollYScript()).toInt(), before);
}

// document-outline AC-5: clicking an in-page link scrolls to the heading, with
// the exact id and with the lower-case fallback; a missing anchor does nothing.
void TestPreviewWidget::followsInPageLinksToTheAnchor()
{
    widget_->setContent(renderResult(anchorHtml()));
    widget_->show();

    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(widget_->page(),
               QStringLiteral("!!document.getElementById('user-content-late')"))
            .toBool(),
        kShellTimeout);

    auto* page = static_cast<PreviewPage*>(widget_->page());
    QVERIFY(page != nullptr);

    const QUrl exact(PreviewPage::shellUrl().toString() + QStringLiteral("#late"));
    QVERIFY(!page->acceptNavigationRequest(exact, QWebEnginePage::NavigationTypeLinkClicked,
                                           true));
    const auto lateAtTop = [this] {
        const double top =
            evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble();
        return std::abs(top) <= 8.0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);

    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("window.scrollTo(0, 0); "
                                                       "String(window.scrollY)"))
                     .toInt(),
                 0);

    // `[x](#Late)` is looked up as the lower-cased id.
    const QUrl upper(PreviewPage::shellUrl().toString() + QStringLiteral("#LATE"));
    QVERIFY(!page->acceptNavigationRequest(upper, QWebEnginePage::NavigationTypeLinkClicked,
                                           true));
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);

    const int before = evalJs(widget_->page(), scrollYScript()).toInt();
    const QUrl missing(PreviewPage::shellUrl().toString() + QStringLiteral("#missing"));
    QVERIFY(!page->acceptNavigationRequest(missing, QWebEnginePage::NavigationTypeLinkClicked,
                                           true));
    QCOMPARE(evalJs(widget_->page(), scrollYScript()).toInt(), before);
}

// document-outline AC-6: the scroll target is a property notification, so it
// reaches the page right after the bridge was destroyed and re-created, without
// waiting for a re-subscription or for another state change.
void TestPreviewWidget::scrollsImmediatelyAfterBridgeRecreation()
{
    widget_->setContent(renderResult(anchorHtml()));
    widget_->show();
    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(widget_->page(),
               QStringLiteral("!!document.getElementById('user-content-late')"))
            .toBool(),
        kShellTimeout);
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("window.scrollTo(0, 0); "
                                                       "String(window.scrollY)"))
                     .toInt(),
                 0);

    QPointer<PreviewBridge> original = widget_->bridge();
    QVERIFY(!original.isNull());
    // No event loop in between: the widget builds the bridge itself and the
    // page must scroll anyway.
    delete original.data();
    QVERIFY(widget_->bridge() == nullptr);
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QVERIFY(widget_->bridge() != nullptr);

    const auto lateAtTop = [this] {
        const double top =
            evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble();
        return std::abs(top) <= 8.0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);
}

// document-outline AC-6: a re-created bridge publishes the scroll target it had
// before, and the page records that sequence without scrolling again.
void TestPreviewWidget::bridgeRecreationDoesNotScroll()
{
    widget_->setContent(renderResult(anchorHtml()));
    widget_->show();
    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(widget_->page(),
               QStringLiteral("!!document.getElementById('user-content-late')"))
            .toBool(),
        kShellTimeout);

    const auto lateAtTop = [this] {
        const double top =
            evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble();
        return std::abs(top) <= 8.0;
    };
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);

    // Scroll away by hand: the bridge still holds the "late" target when the
    // bridge is re-created, and the page must not jump back to it.
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("window.scrollTo(0, 0); "
                                                       "String(window.scrollY)"))
                     .toInt(),
                 0);

    QPointer<PreviewBridge> original = widget_->bridge();
    QVERIFY(!original.isNull());
    delete original.data();
    QVERIFY(widget_->bridge() == nullptr);
    widget_->setShowFrontmatter(false);
    QVERIFY(widget_->bridge() != nullptr);
    // The re-created bridge publishes the target the page already scrolled to.
    const QVariantMap target = widget_->bridge()->scrollTarget();
    QVERIFY(target.value(QStringLiteral("seq")).toInt() > 0);
    QCOMPARE(target.value(QStringLiteral("anchor")).toString(),
             QStringLiteral("user-content-late"));

    // A front matter toggle travels the same channel without changing the
    // layout; once it arrives, the page has consumed the whole re-created
    // bridge, and the scroll position must still be where the user left it.
    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(widget_->page(),
               QStringLiteral("document.getElementById('content')"
                              ".classList.contains('trimark-hide-frontmatter')"))
            .toBool(),
        10000);
    QCOMPARE(evalJs(widget_->page(), scrollYScript()).toInt(), 0);
    QVERIFY(evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble()
            > 100.0);
}

// document-outline AC-6: scrolling away and activating the same heading again
// scrolls again, because every request gets a new sequence.
void TestPreviewWidget::repeatedScrollToTheSameAnchorScrollsAgain()
{
    widget_->setContent(renderResult(anchorHtml()));
    widget_->show();
    QTRY_VERIFY_WITH_TIMEOUT(
        evalJs(widget_->page(),
               QStringLiteral("!!document.getElementById('user-content-late')"))
            .toBool(),
        kShellTimeout);

    const auto lateAtTop = [this] {
        const double top =
            evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble();
        return std::abs(top) <= 8.0;
    };
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);

    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("window.scrollTo(0, 0); "
                                                       "String(window.scrollY)"))
                     .toInt(),
                 0);
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);
}

// document-outline AC-6: new content restores the scroll position once more in
// the next frame. A heading activated before that frame stays at the top.
void TestPreviewWidget::anchorScrollWinsOverAPendingScrollRestore()
{
    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">first</p>")));
    widget_->show();
    QTRY_COMPARE_WITH_TIMEOUT(evalJs(widget_->page(), markerScript()).toString(),
                              QStringLiteral("first"), kShellTimeout);
    QVERIFY(waitForAnimationFrame(widget_->page()));

    // Hold back the frame callbacks, so the order does not depend on timing.
    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.trimarkTestFrames = [];"
                       "window.requestAnimationFrame = function (callback) {"
                       "return window.trimarkTestFrames.push(callback); }; true")));
    widget_->setContent(renderResult(anchorHtml()));
    QTRY_VERIFY(evalJs(widget_->page(),
                       QStringLiteral("!!document.getElementById('user-content-late')"
                                      " && window.trimarkTestFrames.length > 0"))
                    .toBool());

    const auto lateAtTop = [this] {
        const double top =
            evalJs(widget_->page(), headingTopScript(QStringLiteral("user-content-late")))
                .toDouble();
        return std::abs(top) <= 8.0;
    };
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QTRY_VERIFY_WITH_TIMEOUT(lateAtTop(), 10000);

    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.trimarkTestFrames.splice(0).forEach("
                       "function (callback) { callback(0); }); true")));
    QVERIFY(lateAtTop());
}

// preview-polish AC-2: a destroyed bridge is re-created through the event loop
// with the current font size and front matter preference, and both reach the DOM.
void TestPreviewWidget::recreatesBridgeAfterDeletion()
{
    widget_->resize(900, 700);
    widget_->show();
    widget_->setContent(renderFrontmatter(frontmatterMarkdown(), markdown_, dir_->path()));

    const QString displayScript =
        styleScript(QStringLiteral("details.trimark-frontmatter"), QStringLiteral("display"));
    const QString fontSizeScript =
        styleScript(QStringLiteral("#content"), QStringLiteral("font-size"));
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("block"));
    QTRY_COMPARE(evalJs(widget_->page(), fontSizeScript).toString(), QStringLiteral("15px"));

    widget_->setFontSize(20);
    widget_->setShowFrontmatter(false);
    QTRY_COMPARE(evalJs(widget_->page(), fontSizeScript).toString(), QStringLiteral("20px"));
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("none"));

    QPointer<PreviewBridge> original = widget_->bridge();
    QVERIFY(!original.isNull());
    original->deleteLater();

    // No setContent() in between: the destroyed handler re-creates the bridge on
    // the next event-loop turn, independent of the next update.
    QTRY_VERIFY(original.isNull() && widget_->bridge() != nullptr);

    // The new bridge carries the values that were set before the deletion, not
    // the defaults (15 / true).
    QCOMPARE(widget_->bridge()->property("fontSize").toInt(), 20);
    QCOMPARE(widget_->bridge()->property("showFrontmatter").toBool(), false);
    QCOMPARE(widget_->bridge()->property("html").toString(),
             renderFrontmatter(frontmatterMarkdown(), markdown_, dir_->path()).html);

    // A later document arrives through the re-created bridge and keeps both
    // remembered preferences in the DOM.
    widget_->setContent(renderFrontmatter(
        QStringLiteral("---\ntitle: Second\n---\n\n# Second\n"), markdown_, dir_->path()));
    QTRY_COMPARE(evalJs(widget_->page(), frontmatterScript()).toString(),
                 QStringLiteral("closed|Front matter|title|Second|h1"));
    QTRY_COMPARE(evalJs(widget_->page(), fontSizeScript).toString(), QStringLiteral("20px"));
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("none"));
}

// mvp-reader-2-preview AC-4: destroying the preview deletes the page before the profile.
void TestPreviewWidget::destroysPageBeforeProfileWithoutWarning()
{
    QTest::failOnWarning(
        QRegularExpression(QStringLiteral("Release of profile requested")));

    auto local = std::make_unique<PreviewWidget>();
    local->resize(400, 300);
    QSignalSpy loadSpy(local->page(), &QWebEnginePage::loadFinished);
    local->setContent(renderResult(QStringLiteral("<p id=\"marker\">local</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);
    QTRY_COMPARE(evalJs(local->page(), markerScript()).toString(),
                 QStringLiteral("local"));

    local.reset();
    QCoreApplication::processEvents();
}

// mvp-reader-4-persistence AC-3: a drop on the web view's internal focus proxy
// reaches the panel instead of being swallowed or navigated away.
void TestPreviewWidget::dropsOnTheFocusProxyAreForwarded()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(renderResult(QStringLiteral("<p>drop</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);
    widget_->show();

    auto* view = widget_->findChild<QWebEngineView*>();
    QVERIFY(view != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(view->focusProxy() != nullptr, kShellTimeout);
    QWidget* proxy = view->focusProxy();
    QVERIFY(proxy != nullptr);
    QVERIFY(!proxy->acceptDrops());

    QSignalSpy dropped(widget_.get(), &PreviewWidget::urlsDropped);
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(markdown_)});

    QDragEnterEvent enter(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton,
                          Qt::NoModifier);
    QApplication::sendEvent(proxy, &enter);
    QVERIFY(enter.isAccepted());

    QDropEvent drop(QPointF(10, 10), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(proxy, &drop);
    QVERIFY(drop.isAccepted());
    QCOMPARE(dropped.count(), 1);
    QCOMPARE(dropped.at(0).at(0).value<QList<QUrl>>(),
             QList<QUrl>({QUrl::fromLocalFile(markdown_)}));
}

// preview-polish AC-1: a document with front matter shows a collapsed block
// above the content, and the YAML lines never become a rule or a heading.
void TestPreviewWidget::rendersFrontmatterAsACollapsedBlock()
{
    const RenderResult result =
        renderFrontmatter(frontmatterMarkdown(), markdown_, dir_->path());
    QVERIFY(result.html.contains(QStringLiteral("<details class=\"trimark-frontmatter\">")));
    QVERIFY(result.html.contains(QStringLiteral("</details>")));
    QVERIFY(!result.html.contains(QStringLiteral("<hr")));
    QVERIFY(!result.html.contains(QStringLiteral("<h2")));
    QVERIFY(result.html.contains(QStringLiteral("user-content-body")));
    QVERIFY(result.html.contains(QStringLiteral(">Body</h1>")));

    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(result);
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);

    QTRY_COMPARE(evalJs(widget_->page(), frontmatterScript()).toString(),
                 QStringLiteral("closed|Front matter|title|Hello|h1"));
}

// preview-polish AC-2: switching the front matter preference to "Hidden" hides
// the block at once, without a new contentChanged and therefore no re-render.
void TestPreviewWidget::frontmatterVisibilityTogglesWithoutRendering()
{
    widget_->setContent(renderFrontmatter(frontmatterMarkdown(), markdown_, dir_->path()));
    widget_->resize(900, 700);
    widget_->show();

    const QString displayScript =
        styleScript(QStringLiteral("details.trimark-frontmatter"), QStringLiteral("display"));
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("block"));

    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);
    QSignalSpy showSpy(widget_->bridge(), &PreviewBridge::showFrontmatterChanged);

    widget_->setShowFrontmatter(false);
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("none"));
    QCOMPARE(contentSpy.count(), 0);
    QCOMPARE(showSpy.count(), 1);
    QCOMPARE(widget_->bridge()->property("showFrontmatter").toBool(), false);

    widget_->setShowFrontmatter(true);
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("block"));
    QCOMPARE(contentSpy.count(), 0);
}

// preview-polish AC-2: switching the front matter display of a scrolled
// document keeps the content at the top of the viewport in place and causes no
// new contentChanged. Chromium's scroll anchoring (overflow-anchor: auto, the
// default) does that work, so the test leaves it untouched.
void TestPreviewWidget::frontmatterToggleKeepsTheScrollPosition()
{
    QString markdown = frontmatterMarkdown();
    for (int index = 0; index < 20; ++index) {
        markdown += QStringLiteral("\nline %1\n").arg(index);
    }
    markdown += QStringLiteral("\n## Target\n");
    for (int index = 0; index < 40; ++index) {
        markdown += QStringLiteral("\ntail %1\n").arg(index);
    }
    widget_->setContent(renderFrontmatter(markdown, markdown_, dir_->path()));
    widget_->resize(900, 400);
    widget_->show();

    const QString displayScript =
        styleScript(QStringLiteral("details.trimark-frontmatter"), QStringLiteral("display"));
    QTRY_COMPARE(evalJs(widget_->page(), displayScript).toString(), QStringLiteral("block"));

    // The body arrives through the channel handshake and its replaced layout
    // settles over the next frames; wait for two frames before measuring.
    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.__settled=0;requestAnimationFrame(function(){"
                       "requestAnimationFrame(function(){window.__settled=1;});});0")));
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("String(window.__settled)")).toString(),
                 QStringLiteral("1"));

    // Scroll the known heading to 80 px below the viewport top. The front matter
    // block above it is the part of the document whose height changes.
    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("(function(){var h=document.getElementById(\"user-content-target\");"
                       "if(!h){return 0;}"
                       "window.scrollTo(0, Math.round(window.scrollY"
                       "+h.getBoundingClientRect().top-80));"
                       "return 1;})()")));
    const auto headingTop = [this]() {
        return evalJs(widget_->page(),
                      headingTopScript(QStringLiteral("user-content-target")))
            .toDouble();
    };
    const double before = headingTop();
    QVERIFY(before > 0.0);
    QVERIFY(before < 200.0);

    const auto isHidden = [this]() {
        return evalJs(widget_->page(),
                      QStringLiteral("document.getElementById(\"content\")"
                                     ".classList.contains(\"trimark-hide-frontmatter\")"))
            .toBool();
    };
    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);

    widget_->setShowFrontmatter(false);
    QTRY_VERIFY(isHidden());
    QCOMPARE(contentSpy.count(), 0);
    const auto staysInPlace = [headingTop, before]() {
        return std::abs(headingTop() - before) <= 2.0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(staysInPlace(), 10000);

    widget_->setShowFrontmatter(true);
    QTRY_VERIFY(!isHidden());
    QCOMPARE(contentSpy.count(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(staysInPlace(), 10000);
}

// preview-polish AC-2: a front matter update that does not change the
// visibility — the same value again or a document without front matter —
// leaves the scroll position unchanged.
void TestPreviewWidget::unchangedFrontmatterLeavesTheScrollPositionAlone()
{
    widget_->setContent(renderResult(longHtml(QStringLiteral("first"), 300)));
    widget_->resize(900, 700);
    widget_->show();
    QTRY_COMPARE_WITH_TIMEOUT(evalJs(widget_->page(), markerScript()).toString(),
                              QStringLiteral("first"), kShellTimeout);

    // The body arrives through the channel handshake and its replaced layout
    // settles over the next frames; wait for two frames before measuring.
    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.__settled=0;requestAnimationFrame(function(){"
                       "requestAnimationFrame(function(){window.__settled=1;});});0")));
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("String(window.__settled)")).toString(),
                 QStringLiteral("1"));

    QVERIFY(waitForAnimationFrame(widget_->page()));
    QTRY_VERIFY(evalJs(widget_->page(),
                       QStringLiteral("window.scrollTo(0, 600); String(window.scrollY)"))
                    .toInt()
                > 0);
    const double before = evalJs(widget_->page(), scrollRatioScript()).toDouble();
    QVERIFY(before > 0.0);

    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);
    QSignalSpy showSpy(widget_->bridge(), &PreviewBridge::showFrontmatterChanged);

    // The bridge drops a repeated value, so the page never sees it.
    widget_->setShowFrontmatter(true);
    QCOMPARE(showSpy.count(), 0);

    // This document has no front matter: hiding the block changes no height.
    widget_->setShowFrontmatter(false);
    QCOMPARE(showSpy.count(), 1);
    QCOMPARE(contentSpy.count(), 0);

    const auto keepsRatio = [this, before]() {
        const double after = evalJs(widget_->page(), scrollRatioScript()).toDouble();
        return std::abs(after - before) <= 0.02;
    };
    QTRY_VERIFY_WITH_TIMEOUT(keepsRatio(), 10000);
}

// preview-polish AC-4: with the GitHub theme sheets loaded the content still
// sits centred in a column of at most 860 px with 32 px side margins (16 px on a
// narrow panel), uses the 15 px base size and scales headings proportionally.
void TestPreviewWidget::centresTheColumnWithTheConfiguredFontSize()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);
    widget_->setContent(renderResult(QStringLiteral("<h1>Title</h1><p>text</p>")));
    widget_->resize(900, 700);
    widget_->show();

    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };
    const auto content = [&computed](const QString& property) {
        return computed(QStringLiteral("#content"), property);
    };
    const auto headingSize = [&computed] {
        return computed(QStringLiteral("#content h1"), QStringLiteral("font-size"));
    };
    const auto contentLeft = [this] {
        return evalJs(widget_->page(),
                      QStringLiteral("document.getElementById(\"content\")"
                                     ".getBoundingClientRect().left"))
            .toDouble();
    };

    // Wait for the theme sheet: its h1 rule is the only one with a border.
    QTRY_COMPARE_WITH_TIMEOUT(
        computed(QStringLiteral("#content h1"), QStringLiteral("border-bottom-style")),
        QStringLiteral("solid"), kShellTimeout);
    QTRY_COMPARE(content(QStringLiteral("max-width")), QStringLiteral("860px"));
    QTRY_COMPARE(content(QStringLiteral("padding-left")), QStringLiteral("32px"));
    QTRY_COMPARE(content(QStringLiteral("padding-right")), QStringLiteral("32px"));
    QTRY_COMPARE(content(QStringLiteral("font-size")), QStringLiteral("15px"));
    // 900 px panel, 860 px column: the free 40 px are split by the auto margins.
    QTRY_VERIFY(contentLeft() > 0.0);
    // 2em of the 15px base, as github-markdown-css sizes every heading.
    QTRY_COMPARE(headingSize(), QStringLiteral("30px"));

    widget_->resize(520, 700);
    QTRY_COMPARE(content(QStringLiteral("padding-left")), QStringLiteral("16px"));
    QTRY_COMPARE(content(QStringLiteral("padding-right")), QStringLiteral("16px"));

    // The same rules keep winning in the dark theme, which loads a second sheet.
    widget_->applyTheme(Theme::Dark);
    widget_->resize(900, 700);
    QTRY_COMPARE(content(QStringLiteral("font-size")), QStringLiteral("15px"));
    QTRY_COMPARE_WITH_TIMEOUT(headingSize(), QStringLiteral("30px"), kShellTimeout);
    QTRY_COMPARE(content(QStringLiteral("max-width")), QStringLiteral("860px"));
    QTRY_VERIFY(contentLeft() > 0.0);
}

// view-options AC-5: with a panel wider than 860 px the content stays in the
// 860 px column until setFullWidth(true) uses the whole client width, and
// switching it off restores the column.
void TestPreviewWidget::fullWidthUsesTheWholePanelAndRestoresTheColumn()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);
    widget_->setContent(renderResult(QStringLiteral("<h1>Title</h1><p>text</p>")));
    widget_->resize(1400, 700);
    widget_->show();

    const QString headingRuleScript =
        styleScript(QStringLiteral("#content h1"), QStringLiteral("border-bottom-style"));
    QTRY_COMPARE_WITH_TIMEOUT(evalJs(widget_->page(), headingRuleScript).toString(),
                              QStringLiteral("solid"), kShellTimeout);

    const QString contentWidthScript =
        QStringLiteral("document.getElementById('content').getBoundingClientRect().width");
    const QString clientWidthScript =
        QStringLiteral("document.documentElement.clientWidth");
    const auto contentWidth = [this, &contentWidthScript] {
        return evalJs(widget_->page(), contentWidthScript).toDouble();
    };
    const auto clientWidth = [this, &clientWidthScript] {
        return evalJs(widget_->page(), clientWidthScript).toInt();
    };

    QTRY_VERIFY_WITH_TIMEOUT(clientWidth() > 860, kShellTimeout);
    QTRY_VERIFY_WITH_TIMEOUT(contentWidth() <= 860.0 + 0.5, 10000);
    QVERIFY(contentWidth() > 0.0);

    widget_->setFullWidth(true);
    QTRY_VERIFY_WITH_TIMEOUT(std::abs(contentWidth() - clientWidth()) <= 1.0, 10000);

    widget_->setFullWidth(false);
    QTRY_VERIFY_WITH_TIMEOUT(contentWidth() <= 860.0 + 0.5, 10000);
}

// view-options AC-5: switching the full-width preview reaches the open page
// without a new contentChanged and keeps the relative scroll position.
void TestPreviewWidget::fullWidthToggleKeepsTheScrollPosition()
{
    widget_->setContent(renderResult(longHtml(QStringLiteral("first"), 300)));
    widget_->resize(1400, 700);
    widget_->show();
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(), QStringLiteral("first"));

    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.__settled=0;requestAnimationFrame(function(){"
                       "requestAnimationFrame(function(){window.__settled=1;});});0")));
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("String(window.__settled)")).toString(),
                 QStringLiteral("1"));

    QVERIFY(waitForAnimationFrame(widget_->page()));
    QTRY_VERIFY(evalJs(widget_->page(),
                       QStringLiteral("window.scrollTo(0, 600); String(window.scrollY)"))
                    .toInt() > 0);
    const double before = evalJs(widget_->page(), scrollRatioScript()).toDouble();
    QVERIFY(before > 0.0);

    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);
    QSignalSpy fullWidthSpy(widget_->bridge(), &PreviewBridge::fullWidthChanged);

    widget_->setFullWidth(true);
    const QString fullWidthClassScript =
        QStringLiteral("document.getElementById('content')"
                       ".classList.contains('trimark-full-width')");
    QTRY_VERIFY(evalJs(widget_->page(), fullWidthClassScript).toBool());
    QCOMPARE(contentSpy.count(), 0);
    QCOMPARE(fullWidthSpy.count(), 1);
    QCOMPARE(widget_->bridge()->property("fullWidth").toBool(), true);

    const auto keepsRatio = [this, before]() {
        const double after = evalJs(widget_->page(), scrollRatioScript()).toDouble();
        return std::abs(after - before) <= 0.02;
    };
    QTRY_VERIFY_WITH_TIMEOUT(keepsRatio(), 10000);
}

// view-options AC-5: a re-created bridge publishes the full-width choice and
// the page keeps the wide layout for the next document.
void TestPreviewWidget::recreatedBridgeKeepsTheFullWidthState()
{
    widget_->resize(1400, 700);
    widget_->show();
    widget_->setFullWidth(true);
    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">first</p>")));

    const QString fullWidthClassScript =
        QStringLiteral("document.getElementById('content')"
                       ".classList.contains('trimark-full-width')");
    QTRY_VERIFY_WITH_TIMEOUT(evalJs(widget_->page(), fullWidthClassScript).toBool(),
                             kShellTimeout);

    QPointer<PreviewBridge> original = widget_->bridge();
    QVERIFY(!original.isNull());
    original->deleteLater();
    QTRY_VERIFY(original.isNull() && widget_->bridge() != nullptr);

    QCOMPARE(widget_->bridge()->property("fullWidth").toBool(), true);

    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">second</p>")));
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(), QStringLiteral("second"));
    QVERIFY(evalJs(widget_->page(), fullWidthClassScript).toBool());
}

// preview-polish AC-5: a font size change reaches the open page without a new
// contentChanged and keeps the relative scroll position.
void TestPreviewWidget::fontSizeChangesKeepTheScrollPositionWithoutRendering()
{
    widget_->setContent(renderResult(longHtml(QStringLiteral("first"), 300)));
    widget_->resize(900, 700);
    widget_->show();

    const QString fontSizeScript = styleScript(QStringLiteral("#content"), QStringLiteral("font-size"));
    QTRY_COMPARE(evalJs(widget_->page(), fontSizeScript).toString(), QStringLiteral("15px"));

    // The body arrives through the channel handshake and its replaced layout
    // settles over the next frames; wait for two frames before measuring.
    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.__settled=0;requestAnimationFrame(function(){"
                       "requestAnimationFrame(function(){window.__settled=1;});});0")));
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("String(window.__settled)")).toString(),
                 QStringLiteral("1"));

    QVERIFY(waitForAnimationFrame(widget_->page()));
    QTRY_VERIFY(evalJs(widget_->page(),
                       QStringLiteral("window.scrollTo(0, 600); String(window.scrollY)"))
                    .toInt()
                > 0);
    const double before = evalJs(widget_->page(), scrollRatioScript()).toDouble();
    QVERIFY(before > 0.0);

    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);
    QSignalSpy sizeSpy(widget_->bridge(), &PreviewBridge::fontSizeChanged);

    widget_->setFontSize(22);
    QTRY_COMPARE(evalJs(widget_->page(), fontSizeScript).toString(), QStringLiteral("22px"));
    QCOMPARE(contentSpy.count(), 0);
    QCOMPARE(sizeSpy.count(), 1);
    QCOMPARE(widget_->bridge()->property("fontSize").toInt(), 22);

    const auto keepsRatio = [this, before]() {
        const double after = evalJs(widget_->page(), scrollRatioScript()).toDouble();
        return std::abs(after - before) <= 0.02;
    };
    QTRY_VERIFY_WITH_TIMEOUT(keepsRatio(), 10000);
}

// preview-polish AC-8: the page background, the area around the content column
// and the scrollbar colour scheme follow the theme in both directions; the body
// loses its default margin, the front matter block takes the theme's muted
// colours and the page background colour matches at once.
void TestPreviewWidget::pageBackgroundFollowsTheTheme()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);

    QCOMPARE(widget_->styleUrls(),
             QStringList({QStringLiteral("trimark://app/css/github-markdown-light.css"),
                          QStringLiteral("trimark://app/css/trimark-page-light.css")}));
    // Set by setBackgroundColor before any stylesheet has loaded.
    QCOMPARE(widget_->page()->backgroundColor(), QColor(0xff, 0xff, 0xff));

    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(renderFrontmatter(frontmatterMarkdown(), markdown_, dir_->path()));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);

    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };
    const auto backgroundColor = [&computed](const QString& selector) {
        return computed(selector, QStringLiteral("background-color"));
    };
    const auto frontmatter = [&computed](const QString& property) {
        return computed(QStringLiteral("details.trimark-frontmatter"), property);
    };
    const auto colorScheme = [&computed] {
        return computed(QStringLiteral(":root"), QStringLiteral("color-scheme")).trimmed();
    };

    QTRY_COMPARE(backgroundColor(QStringLiteral("html")), QStringLiteral("rgb(255, 255, 255)"));
    QTRY_COMPARE(backgroundColor(QStringLiteral("body")), QStringLiteral("rgb(255, 255, 255)"));
    QTRY_COMPARE(colorScheme(), QStringLiteral("light"));
    QCOMPARE(computed(QStringLiteral("body"), QStringLiteral("margin-top")), QStringLiteral("0px"));
    QCOMPARE(computed(QStringLiteral("body"), QStringLiteral("margin-left")), QStringLiteral("0px"));
    // GitHub's light muted colours, defined by trimark-page-light.css.
    QTRY_COMPARE(frontmatter(QStringLiteral("color")), QStringLiteral("rgb(89, 99, 110)"));
    QTRY_COMPARE(frontmatter(QStringLiteral("border-top-color")),
                 QStringLiteral("rgb(209, 217, 224)"));

    widget_->applyTheme(Theme::Dark);
    QCOMPARE(widget_->styleUrls(),
             QStringList({QStringLiteral("trimark://app/css/github-markdown-dark.css"),
                          QStringLiteral("trimark://app/css/trimark-page-dark.css")}));
    QCOMPARE(widget_->page()->backgroundColor(), QColor(0x0d, 0x11, 0x17));
    QTRY_COMPARE(backgroundColor(QStringLiteral("html")), QStringLiteral("rgb(13, 17, 23)"));
    QTRY_COMPARE(backgroundColor(QStringLiteral("body")), QStringLiteral("rgb(13, 17, 23)"));
    QTRY_COMPARE(colorScheme(), QStringLiteral("dark"));
    QCOMPARE(computed(QStringLiteral("body"), QStringLiteral("margin-top")), QStringLiteral("0px"));
    // GitHub's dark muted colours, defined by trimark-page-dark.css.
    QTRY_COMPARE(frontmatter(QStringLiteral("color")), QStringLiteral("rgb(145, 152, 161)"));
    QTRY_COMPARE(frontmatter(QStringLiteral("border-top-color")),
                 QStringLiteral("rgb(61, 68, 77)"));

    widget_->applyTheme(Theme::Light);
    QCOMPARE(widget_->page()->backgroundColor(), QColor(0xff, 0xff, 0xff));
    QTRY_COMPARE(backgroundColor(QStringLiteral("html")), QStringLiteral("rgb(255, 255, 255)"));
    QTRY_COMPARE(backgroundColor(QStringLiteral("body")), QStringLiteral("rgb(255, 255, 255)"));
    QTRY_COMPARE(colorScheme(), QStringLiteral("light"));
    QTRY_COMPARE(frontmatter(QStringLiteral("color")), QStringLiteral("rgb(89, 99, 110)"));
    QTRY_COMPARE(frontmatter(QStringLiteral("border-top-color")),
                 QStringLiteral("rgb(209, 217, 224)"));
}

// custom-colours AC-2 AC-5 AC-10: setting the preview colours reaches the open
// page without a new contentChanged, keeps the scroll position, paints the
// whole page including scrollbar scheme, and publishes only #rrggbb strings.
void TestPreviewWidget::customPreviewColoursApplyWithoutRendering()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);
    widget_->setContent(renderResult(longHtml(QStringLiteral("first"), 300)));
    widget_->resize(900, 700);
    widget_->show();

    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };
    const auto backgroundColor = [&computed](const QString& selector) {
        return computed(selector, QStringLiteral("background-color"));
    };
    QTRY_COMPARE_WITH_TIMEOUT(backgroundColor(QStringLiteral("html")),
                              rgbText(QColor(Qt::white)), kShellTimeout);

    // The body arrives through the channel handshake and its replaced layout
    // settles over the next frames; wait for two frames before measuring.
    static_cast<void>(evalJs(
        widget_->page(),
        QStringLiteral("window.__settled=0;requestAnimationFrame(function(){"
                       "requestAnimationFrame(function(){window.__settled=1;});});0")));
    QTRY_COMPARE(evalJs(widget_->page(), QStringLiteral("String(window.__settled)")).toString(),
                 QStringLiteral("1"));
    QVERIFY(waitForAnimationFrame(widget_->page()));
    QTRY_VERIFY(evalJs(widget_->page(),
                       QStringLiteral("window.scrollTo(0, 600); String(window.scrollY)"))
                    .toInt()
                > 0);
    const double before = evalJs(widget_->page(), scrollRatioScript()).toDouble();
    QVERIFY(before > 0.0);

    const QColor background(0x00, 0x00, 0x00);
    const QColor text(0x00, 0xff, 0x00);
    CustomColours colours;
    colours.background = background;
    colours.text = text;

    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);
    QSignalSpy coloursSpy(widget_->bridge(), &PreviewBridge::coloursChanged);
    widget_->setCustomColours(colours);

    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("color")), rgbText(text));
    QTRY_COMPARE(backgroundColor(QStringLiteral("#content")), rgbText(background));
    QTRY_COMPARE(backgroundColor(QStringLiteral("html")), rgbText(background));
    QTRY_COMPARE(backgroundColor(QStringLiteral("body")), rgbText(background));
    QTRY_COMPARE(computed(QStringLiteral(":root"), QStringLiteral("color-scheme")).trimmed(),
                 QStringLiteral("dark"));
    // Set by setBackgroundColor before the stylesheet applies: no white frame.
    QCOMPARE(widget_->page()->backgroundColor(), background);

    QCOMPARE(contentSpy.count(), 0);
    QCOMPARE(coloursSpy.count(), 1);

    const QVariantMap published = widget_->bridge()->property("colours").toMap();
    QCOMPARE(published.value(QStringLiteral("background")).toString(),
             QStringLiteral("#000000"));
    QCOMPARE(published.value(QStringLiteral("text")).toString(), QStringLiteral("#00ff00"));
    QCOMPARE(published.value(QStringLiteral("scheme")).toString(), QStringLiteral("dark"));
    static const QRegularExpression kHexPattern(QStringLiteral("^#[0-9a-f]{6}$"));
    for (auto entry = published.constBegin(); entry != published.constEnd(); ++entry) {
        if (entry.key() == QStringLiteral("scheme")) {
            continue;
        }
        QVERIFY2(kHexPattern.match(entry.value().toString()).hasMatch(), qPrintable(entry.key()));
    }

    const auto keepsRatio = [this, before]() {
        const double after = evalJs(widget_->page(), scrollRatioScript()).toDouble();
        return std::abs(after - before) <= 0.02;
    };
    QTRY_VERIFY_WITH_TIMEOUT(keepsRatio(), 10000);
}

// custom-colours AC-3: when only one colour is set, the other stays the current
// theme default, also across a light/dark switch, while the custom colour wins.
void TestPreviewWidget::partialPreviewColoursFollowTheTheme()
{
    const QColor background(0x00, 0x00, 0x00);
    CustomColours colours;
    colours.background = background;

    widget_->applyTheme(Theme::Light);
    widget_->setCustomColours(colours);
    widget_->setContent(renderResult(QStringLiteral("<p>text</p>")));
    widget_->resize(900, 700);
    widget_->show();

    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("color")),
                 rgbText(QColor(0x1f, 0x23, 0x28)));
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("background-color")),
                 rgbText(background));
    QCOMPARE(widget_->bridge()->property("colours").toMap().value(QStringLiteral("scheme")).toString(),
             QStringLiteral("dark"));

    widget_->applyTheme(Theme::Dark);
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("color")),
                 rgbText(QColor(0xf0, 0xf6, 0xfc)));
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("background-color")),
                 rgbText(background));
}

// custom-colours AC-4: the colours the page computes for links, code, borders,
// block quotes and headings equal the palette published by the bridge.
void TestPreviewWidget::derivedPreviewColoursMatchThePublishedPalette()
{
    const QColor background(0x10, 0x20, 0x30);
    const QColor text(0xe0, 0xe0, 0xe0);
    CustomColours colours;
    colours.background = background;
    colours.text = text;

    widget_->applyTheme(Theme::Dark);
    widget_->setCustomColours(colours);
    widget_->setContent(renderResult(QStringLiteral(
        "<p><a href=\"#link\">link</a> <code>inline</code></p>"
        "<pre><code>block</code></pre>"
        "<table><thead><tr><th>head</th></tr></thead>"
        "<tbody><tr><td>cell</td></tr></tbody></table>"
        "<blockquote><p>quote</p></blockquote><h2>Heading</h2>")));
    widget_->resize(900, 700);
    widget_->show();

    const PreviewPalette palette = derivePreviewPalette(background, text);
    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };

    QTRY_COMPARE(computed(QStringLiteral("#content a"), QStringLiteral("color")),
                 rgbText(palette.link));
    QTRY_COMPARE(computed(QStringLiteral("#content a"), QStringLiteral("text-decoration-line")),
                 QStringLiteral("underline"));
    QTRY_COMPARE(computed(QStringLiteral("#content code"), QStringLiteral("background-color")),
                 rgbText(palette.codeBackground));
    QTRY_COMPARE(computed(QStringLiteral("#content code"), QStringLiteral("color")),
                 rgbText(palette.codeText));
    QTRY_COMPARE(computed(QStringLiteral("#content table th"),
                          QStringLiteral("border-top-color")),
                 rgbText(palette.border));
    QTRY_COMPARE(computed(QStringLiteral("#content blockquote"), QStringLiteral("color")),
                 rgbText(palette.muted));
    QTRY_COMPARE(computed(QStringLiteral("#content h2"),
                          QStringLiteral("border-bottom-color")),
                 rgbText(palette.border));
}

// custom-colours AC-4 AC-3: the colours the theme sheets set themselves (table
// rows and their zebra stripes, h6, kbd, footnote text) follow the custom
// palette, even when the custom scheme is the opposite of the theme, and every
// row keeps its text readable.
void TestPreviewWidget::customColoursOverrideTheThemeOwnColours()
{
    const QColor background(0x00, 0x00, 0x00);
    const QColor text(0x00, 0xff, 0x00);
    CustomColours colours;
    colours.background = background;
    colours.text = text;

    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);
    widget_->setCustomColours(colours);
    widget_->setContent(renderResult(QStringLiteral(
        "<h6>Level six</h6>"
        "<table><tbody>"
        "<tr><td>one</td></tr>"
        "<tr><td>two</td></tr>"
        "<tr><td>three</td></tr>"
        "</tbody></table>"
        "<p><kbd>Ctrl</kbd> plus a note<sup><a href=\"#fn1\" id=\"fnref1\">1</a></sup></p>"
        "<section class=\"footnotes\" data-footnotes=\"true\"><ol>"
        "<li id=\"fn1\"><p>footnote text <a href=\"#fnref1\">back</a></p></li>"
        "</ol></section>")));
    widget_->resize(900, 700);
    widget_->show();

    // The page must show exactly the palette the bridge publishes.
    const QVariantMap published = widget_->bridge()->property("colours").toMap();
    const auto publishedColour = [&published](const QString& key) {
        return parseHexColour(published.value(key).toString()).value_or(QColor());
    };
    const QColor paletteBackground = publishedColour(QStringLiteral("background"));
    const QColor paletteText = publishedColour(QStringLiteral("text"));
    const QColor codeBackground = publishedColour(QStringLiteral("codeBackground"));
    const QColor codeText = publishedColour(QStringLiteral("codeText"));
    const QColor border = publishedColour(QStringLiteral("border"));
    const QColor muted = publishedColour(QStringLiteral("muted"));
    QVERIFY(paletteBackground.isValid());
    QVERIFY(paletteText.isValid());
    QVERIFY(codeBackground.isValid());
    QVERIFY(codeText.isValid());
    QVERIFY(border.isValid());
    QVERIFY(muted.isValid());

    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };
    const QString oddRow = QStringLiteral("#content table tbody tr:nth-child(1)");
    const QString evenRow = QStringLiteral("#content table tbody tr:nth-child(2)");
    const QString cell = QStringLiteral(" td");

    QTRY_COMPARE(computed(oddRow, QStringLiteral("background-color")), rgbText(paletteBackground));
    QTRY_COMPARE(computed(evenRow, QStringLiteral("background-color")), rgbText(codeBackground));
    QTRY_COMPARE(computed(oddRow + cell, QStringLiteral("color")), rgbText(paletteText));
    QTRY_COMPARE(computed(evenRow + cell, QStringLiteral("color")), rgbText(codeText));
    QTRY_COMPARE(computed(QStringLiteral("#content h6"), QStringLiteral("color")),
                 rgbText(muted));
    QTRY_COMPARE(computed(QStringLiteral("#content kbd"), QStringLiteral("color")),
                 rgbText(codeText));
    QTRY_COMPARE(computed(QStringLiteral("#content kbd"), QStringLiteral("background-color")),
                 rgbText(codeBackground));
    QTRY_COMPARE(computed(QStringLiteral("#content kbd"), QStringLiteral("border-top-color")),
                 rgbText(border));
    QTRY_VERIFY(computed(QStringLiteral("#content kbd"), QStringLiteral("box-shadow"))
                    .contains(rgbText(border)));
    QTRY_COMPARE(computed(QStringLiteral("#content .footnotes"), QStringLiteral("color")),
                 rgbText(muted));

    // Both row kinds keep their text readable against their own background.
    const auto parseRgb = [](const QString& value) {
        static const QRegularExpression pattern(
            QStringLiteral("^rgb\\((\\d+), (\\d+), (\\d+)\\)$"));
        const QRegularExpressionMatch match = pattern.match(value.trimmed());
        if (!match.hasMatch()) {
            return QColor();
        }
        return QColor(match.captured(1).toInt(), match.captured(2).toInt(),
                      match.captured(3).toInt());
    };
    for (const QString& row : {oddRow, evenRow}) {
        const QColor rowBackground = parseRgb(computed(row, QStringLiteral("background-color")));
        const QColor rowText = parseRgb(computed(row + cell, QStringLiteral("color")));
        QVERIFY2(rowBackground.isValid(), qPrintable(row));
        QVERIFY2(rowText.isValid(), qPrintable(row));
        QVERIFY2(contrastRatio(rowText, rowBackground) >= 4.5, qPrintable(row));
    }
}

// custom-colours AC-7: an empty choice removes the custom class and the page
// returns to the theme colours, without re-rendering.
void TestPreviewWidget::resettingPreviewColoursRestoresTheTheme()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);
    widget_->setContent(renderResult(QStringLiteral("<p>text</p>")));
    widget_->resize(900, 700);
    widget_->show();

    CustomColours colours;
    colours.background = QColor(0x00, 0x00, 0x00);
    colours.text = QColor(0x00, 0xff, 0x00);
    widget_->setCustomColours(colours);

    const auto classScript =
        QStringLiteral("document.documentElement.classList.contains('trimark-custom-colours')");
    QTRY_VERIFY(evalJs(widget_->page(), classScript).toBool());

    QSignalSpy contentSpy(widget_->bridge(), &PreviewBridge::contentChanged);
    QSignalSpy coloursSpy(widget_->bridge(), &PreviewBridge::coloursChanged);
    widget_->setCustomColours(CustomColours{});

    QTRY_VERIFY(!evalJs(widget_->page(), classScript).toBool());
    QTRY_COMPARE(evalJs(widget_->page(),
                        styleScript(QStringLiteral("html"), QStringLiteral("background-color")))
                     .toString(),
                 rgbText(QColor(Qt::white)));
    QTRY_COMPARE(evalJs(widget_->page(),
                        styleScript(QStringLiteral(":root"), QStringLiteral("color-scheme")))
                     .toString()
                     .trimmed(),
                 QStringLiteral("light"));
    QCOMPARE(widget_->page()->backgroundColor(), QColor(0xff, 0xff, 0xff));
    QVERIFY(widget_->bridge()->property("colours").toMap().isEmpty());
    QCOMPARE(contentSpy.count(), 0);
    QCOMPARE(coloursSpy.count(), 1);
}

// custom-colours AC-10: an invalid colour map is treated as empty by the page,
// so a stored value such as `red;} body{display:none` never changes the CSS.
void TestPreviewWidget::invalidColourMapLeavesThemeColours()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);
    widget_->setContent(renderResult(QStringLiteral("<p>text</p>")));
    widget_->resize(900, 700);
    widget_->show();

    CustomColours colours;
    colours.background = QColor(0x00, 0x00, 0x00);
    colours.text = QColor(0x00, 0xff, 0x00);
    widget_->setCustomColours(colours);

    const auto classScript =
        QStringLiteral("document.documentElement.classList.contains('trimark-custom-colours')");
    QTRY_VERIFY(evalJs(widget_->page(), classScript).toBool());

    // Keep the valid map, so the scheme check below runs against a map that is
    // known to activate the class on its own.
    const QVariantMap validMap = widget_->bridge()->property("colours").toMap();

    QVariantMap invalid = validMap;
    invalid.insert(QStringLiteral("background"), QStringLiteral("red;} body{display:none"));
    widget_->bridge()->setColours(invalid);

    QTRY_VERIFY(!evalJs(widget_->page(), classScript).toBool());
    QTRY_COMPARE(evalJs(widget_->page(),
                        styleScript(QStringLiteral("html"), QStringLiteral("background-color")))
                     .toString(),
                 rgbText(QColor(Qt::white)));

    // Activate the valid map again, then change only the scheme: the whole map
    // is rejected, so the class has to disappear although every colour is valid.
    widget_->setCustomColours(colours);
    QTRY_VERIFY(evalJs(widget_->page(), classScript).toBool());

    QVariantMap invalidScheme = validMap;
    invalidScheme.insert(QStringLiteral("scheme"), QStringLiteral("sepia"));
    widget_->bridge()->setColours(invalidScheme);

    QTRY_VERIFY(!evalJs(widget_->page(), classScript).toBool());
}

// custom-colours AC-3 AC-5: light custom colours on the dark GitHub theme also
// override the colour-scheme and the footnote separator the theme sheets set
// themselves, so scrollbars, form controls and footnotes inside the content
// follow the custom palette.
void TestPreviewWidget::lightCustomColoursOnTheDarkThemeFollowTheCustomPalette()
{
    const QColor background(0xff, 0xff, 0xff);
    const QColor text(0x00, 0x00, 0x00);
    CustomColours colours;
    colours.background = background;
    colours.text = text;

    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Dark);
    widget_->setCustomColours(colours);
    widget_->setContent(renderResult(QStringLiteral(
        "<p>text<sup><a href=\"#fn1\" id=\"fnref1\">1</a></sup></p>"
        "<section class=\"footnotes\" data-footnotes=\"true\"><ol>"
        "<li id=\"fn1\"><p>footnote text <a href=\"#fnref1\">back</a></p></li>"
        "</ol></section>")));
    widget_->resize(900, 700);
    widget_->show();

    const QVariantMap published = widget_->bridge()->property("colours").toMap();
    const QColor border =
        parseHexColour(published.value(QStringLiteral("border")).toString()).value_or(QColor());
    QVERIFY(border.isValid());
    QCOMPARE(published.value(QStringLiteral("scheme")).toString(), QStringLiteral("light"));

    const auto computed = [this](const QString& selector, const QString& property) {
        return evalJs(widget_->page(), styleScript(selector, property)).toString();
    };
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("background-color")),
                 rgbText(background));
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("color")), rgbText(text));
    // github-markdown-dark.css sets color-scheme on .markdown-body itself; the
    // custom block has to override it, not only the one on <html>.
    QTRY_COMPARE(computed(QStringLiteral("#content"), QStringLiteral("color-scheme")).trimmed(),
                 QStringLiteral("light"));
    // The dark sheet's footnote separator keeps its own grey unless overridden.
    QTRY_COMPARE(computed(QStringLiteral("#content .footnotes"),
                          QStringLiteral("border-top-color")),
                 rgbText(border));
}

// preview-polish AC-6, custom-colours AC-10: the Content-Security-Policy is
// byte-identical and the new bridge properties are read-only, with no setter
// exposed to the page.
void TestPreviewWidget::cspStaysIdenticalAndTheNewBridgePropertiesAreReadOnly()
{
    QFile shell(QStringLiteral(":/preview/shell.html"));
    QVERIFY(shell.open(QIODevice::ReadOnly));
    const QString content = QString::fromUtf8(shell.readAll());
    QVERIFY(content.contains(
        QStringLiteral("content=\"default-src 'none'; script-src trimark://app; "
                       "style-src trimark://app; img-src trimark://doc trimark://app; "
                       "connect-src 'none'; frame-src 'none'; object-src 'none'; "
                       "base-uri 'none'; form-action 'none'\"")));

    const QMetaObject* meta = widget_->bridge()->metaObject();
    for (const char* name : {"html", "styles", "scripts", "fontSize", "showFrontmatter",
                             "fullWidth", "scrollTarget", "colours"}) {
        const int index = meta->indexOfProperty(name);
        QVERIFY2(index >= 0, name);
        const QMetaProperty property = meta->property(index);
        QVERIFY(property.isReadable());
        QVERIFY2(!property.isWritable(), name);
    }
    // No property declared by the bridge is writable; it only reads state from
    // C++. (Inherited QObject properties such as objectName are not ours.)
    for (int index = meta->propertyOffset(); index < meta->propertyCount(); ++index) {
        QVERIFY2(!meta->property(index).isWritable(),
                 meta->property(index).name());
    }

    // The scroll target is a read-only property with a notify signal and
    // nothing else: the bridge declares no slot, no invokable method and no
    // plain signal, so the page can never call into C++.
    QVERIFY(meta->indexOfProperty("scrollTarget") >= 0);
    const QMetaProperty scrollTarget = meta->property(meta->indexOfProperty("scrollTarget"));
    QCOMPARE(scrollTarget.typeName(), QByteArrayLiteral("QVariantMap"));
    QCOMPARE(scrollTarget.notifySignal().name(), QByteArrayLiteral("scrollTargetChanged"));

    const QMetaProperty colours = meta->property(meta->indexOfProperty("colours"));
    QCOMPARE(colours.typeName(), QByteArrayLiteral("QVariantMap"));
    QCOMPARE(colours.notifySignal().name(), QByteArrayLiteral("coloursChanged"));

    QVERIFY(meta->indexOfProperty("fullWidth") >= 0);
    const QMetaProperty fullWidth = meta->property(meta->indexOfProperty("fullWidth"));
    QCOMPARE(fullWidth.typeName(), QByteArrayLiteral("bool"));
    QVERIFY(fullWidth.isReadable());
    QVERIFY(!fullWidth.isWritable());
    QCOMPARE(fullWidth.notifySignal().name(), QByteArrayLiteral("fullWidthChanged"));

    QStringList signals;
    for (int index = meta->methodOffset(); index < meta->methodCount(); ++index) {
        const QMetaMethod method = meta->method(index);
        QVERIFY2(method.methodType() == QMetaMethod::Signal, method.name().constData());
        signals.append(QString::fromLatin1(method.name()));
        if (method.name() == QByteArrayLiteral("scrollTargetChanged")) {
            QCOMPARE(method.parameterCount(), 1);
            QCOMPARE(method.parameterMetaType(0), QMetaType::fromType<QVariantMap>());
        }
    }
    signals.sort();
    QStringList expected{QStringLiteral("coloursChanged"), QStringLiteral("contentChanged"),
                         QStringLiteral("fontSizeChanged"), QStringLiteral("fullWidthChanged"),
                         QStringLiteral("scrollTargetChanged"), QStringLiteral("scriptsChanged"),
                         QStringLiteral("showFrontmatterChanged"), QStringLiteral("stylesChanged")};
    expected.sort();
    QCOMPARE(signals, expected);

    // A written target is a sequence plus the anchor id, and only a new
    // sequence changes the property.
    QSignalSpy targetSpy(widget_->bridge(), &PreviewBridge::scrollTargetChanged);
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QCOMPARE(targetSpy.count(), 1);
    const QVariantMap first = targetSpy.at(0).at(0).toMap();
    QVERIFY(first.value(QStringLiteral("seq")).toInt() > 0);
    QCOMPARE(first.value(QStringLiteral("anchor")).toString(),
             QStringLiteral("user-content-late"));
    widget_->scrollToAnchor(QStringLiteral("user-content-late"));
    QCOMPARE(targetSpy.count(), 2);
    QVERIFY(targetSpy.at(1).at(0).toMap().value(QStringLiteral("seq")).toInt()
            > first.value(QStringLiteral("seq")).toInt());
}

int main(int argc, char* argv[])
{
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);

    QApplication app(argc, argv);
    TestPreviewWidget test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_previewwidget.moc"
