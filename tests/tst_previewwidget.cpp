/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_previewwidget.cpp
 * @brief Tests for the preview profile, shell loading and bridge updates.
 */
#include "widgets/PreviewBridge.hpp"
#include "widgets/PreviewPage.hpp"
#include "widgets/PreviewWidget.hpp"

#include "TestFiles.hpp"
#include "core/RenderPipeline.hpp"
#include "extensions/GithubThemeAssets.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEventLoop>
#include <QFile>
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
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineUrlScheme>
#include <QWebEngineView>

#include <cmath>
#include <memory>
#include <optional>
#include <vector>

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
    void anchorNavigationOnLoadedShellIsAccepted();
    void recreatesBridgeAfterDeletion();
    void destroysPageBeforeProfileWithoutWarning();
    void dropsOnTheFocusProxyAreForwarded();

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

// mvp-reader-2-preview AC-6: in-page anchors on the loaded shell are accepted silently.
void TestPreviewWidget::anchorNavigationOnLoadedShellIsAccepted()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(renderResult(QStringLiteral("<p>text</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);

    auto* page = static_cast<PreviewPage*>(widget_->page());
    QVERIFY(page != nullptr);
    QSignalSpy external(page, &PreviewPage::externalLinkRequested);
    QSignalSpy local(page, &PreviewPage::openFileRequested);

    const QUrl anchor(PreviewPage::shellUrl().toString() + QStringLiteral("#section"));
    QVERIFY(page->acceptNavigationRequest(anchor, QWebEnginePage::NavigationTypeLinkClicked,
                                          true));
    QVERIFY(page->acceptNavigationRequest(anchor, QWebEnginePage::NavigationTypeTyped, true));
    QCOMPARE(external.count(), 0);
    QCOMPARE(local.count(), 0);
}

// mvp-reader-2-preview AC-4: a destroyed bridge is re-created through the event loop.
void TestPreviewWidget::recreatesBridgeAfterDeletion()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">first</p>")));
    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, kShellTimeout);
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("first"));

    QPointer<PreviewBridge> original = widget_->bridge();
    QVERIFY(!original.isNull());
    original->deleteLater();

    // No setContent() in between: the destroyed handler re-creates the bridge on
    // the next event-loop turn, independent of the next update.
    QTRY_VERIFY(original.isNull() && widget_->bridge() != nullptr);

    // Two consecutive updates after the automatic re-creation reach the DOM.
    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">second</p>")));
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("second"));

    widget_->setContent(renderResult(QStringLiteral("<p id=\"marker\">third</p>")));
    QTRY_COMPARE(evalJs(widget_->page(), markerScript()).toString(),
                 QStringLiteral("third"));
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
