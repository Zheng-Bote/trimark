/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_previewwidget.cpp
 * @brief Tests for the preview profile, shell loading and bridge updates.
 */
#include "widgets/PreviewBridge.hpp"
#include "widgets/PreviewWidget.hpp"

#include "TestFiles.hpp"
#include "core/RenderPipeline.hpp"
#include "extensions/GithubThemeAssets.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariant>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineUrlScheme>

#include <memory>
#include <optional>
#include <vector>

using trimark::core::RenderResult;
using trimark::core::Theme;
using trimark::ext::PreviewAsset;
using trimark::widgets::PreviewWidget;

namespace {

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
    void themeChangeSwitchesStylesWithoutReload();

private:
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

    RenderResult first;
    first.documentPath = markdown_;
    first.rootPath = dir_->path();
    first.html = QStringLiteral("<p id=\"marker\">first</p>");
    widget_->setContent(first);

    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, 30000);

    QString text;
    bool done = false;
    widget_->page()->runJavaScript(
        QStringLiteral("document.getElementById('marker') ? "
                       "document.getElementById('marker').textContent : ''"),
        [&](const QVariant& value) {
            text = value.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QCOMPARE(text, QStringLiteral("first"));

    RenderResult second = first;
    second.html = QStringLiteral("<p id=\"marker\">second</p>");
    widget_->setContent(second);

    done = false;
    text.clear();
    widget_->page()->runJavaScript(
        QStringLiteral("document.getElementById('marker') ? "
                       "document.getElementById('marker').textContent : ''"),
        [&](const QVariant& value) {
            text = value.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_COMPARE(text, QStringLiteral("second"));
    QCOMPARE(loadSpy.count(), 1);
}

// mvp-reader-2-preview AC-3: replacing the body keeps the relative scroll position.
void TestPreviewWidget::keepsScrollPositionAcrossUpdates()
{
    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);

    RenderResult first;
    first.documentPath = markdown_;
    first.rootPath = dir_->path();
    first.html = longHtml(QStringLiteral("first"), 300);
    widget_->setContent(first);

    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, 30000);
    widget_->show();

    QString value;
    bool done = false;
    widget_->page()->runJavaScript(
        QStringLiteral("document.getElementById('marker') ? "
                       "document.getElementById('marker').textContent : ''"),
        [&](const QVariant& result) {
            value = result.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_COMPARE(value, QStringLiteral("first"));

    done = false;
    value.clear();
    widget_->page()->runJavaScript(
        QStringLiteral("window.scrollTo(0, 600); String(window.scrollY)"),
        [&](const QVariant& result) {
            value = result.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_VERIFY_WITH_TIMEOUT(value.toInt() > 0, 10000);

    RenderResult second = first;
    second.html = longHtml(QStringLiteral("second"), 500);
    widget_->setContent(second);

    done = false;
    value.clear();
    widget_->page()->runJavaScript(
        QStringLiteral("document.getElementById('marker') ? "
                       "document.getElementById('marker').textContent : ''"),
        [&](const QVariant& result) {
            value = result.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_COMPARE(value, QStringLiteral("second"));

    done = false;
    value.clear();
    widget_->page()->runJavaScript(
        QStringLiteral("String(window.scrollY)"), [&](const QVariant& result) {
            value = result.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_VERIFY_WITH_TIMEOUT(value.toInt() > 0, 5000);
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
}

// mvp-reader-2-preview AC-7: a theme change swaps the linked CSS without a reload.
void TestPreviewWidget::themeChangeSwitchesStylesWithoutReload()
{
    widget_->setAssetProviders({std::make_shared<trimark::extensions::GithubThemeAssets>()});
    widget_->applyTheme(Theme::Light);

    QSignalSpy loadSpy(widget_->page(), &QWebEnginePage::loadFinished);
    widget_->setContent(RenderResult{QStringLiteral("<p>text</p>"), markdown_, dir_->path()});

    QTRY_COMPARE_WITH_TIMEOUT(loadSpy.count(), 1, 30000);

    QString href;
    bool done = false;
    widget_->page()->runJavaScript(
        QStringLiteral("(function(){var l=document.querySelector('link[data-trimark-style]');"
                       "return l ? l.href : '';})()"),
        [&](const QVariant& value) {
            href = value.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_VERIFY_WITH_TIMEOUT(href.contains(QStringLiteral("github-markdown-light.css")), 10000);

    widget_->applyTheme(Theme::Dark);

    done = false;
    href.clear();
    widget_->page()->runJavaScript(
        QStringLiteral("(function(){var l=document.querySelector('link[data-trimark-style]');"
                       "return l ? l.href : '';})()"),
        [&](const QVariant& value) {
            href = value.toString();
            done = true;
        });
    QTRY_VERIFY_WITH_TIMEOUT(done, 15000);
    QTRY_VERIFY_WITH_TIMEOUT(href.contains(QStringLiteral("github-markdown-dark.css")), 10000);
    QCOMPARE(loadSpy.count(), 1);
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
