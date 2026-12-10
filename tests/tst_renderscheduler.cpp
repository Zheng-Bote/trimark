/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_renderscheduler.cpp
 * @brief Tests for debounce, off-thread rendering and newest-result delivery.
 */
#include "core/RenderScheduler.hpp"

#include "core/extensions/ExtensionRegistry.hpp"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QThread>

#include <atomic>
#include <memory>
#include <vector>

using trimark::core::RenderPipeline;
using trimark::core::RenderResult;
using trimark::core::RenderScheduler;
using trimark::ext::IHtmlPostprocessor;
using trimark::ext::IMarkdownPreprocessor;
using trimark::ext::IPreviewAssetProvider;
using trimark::ext::RenderInput;

namespace {

class ThreadRecordingPreprocessor final : public IMarkdownPreprocessor {
public:
    explicit ThreadRecordingPreprocessor(std::atomic<void*>& observed) : observed_(observed) {}

    [[nodiscard]] QString id() const override { return QStringLiteral("thread-recorder"); }

    [[nodiscard]] QString process(QString markdown, const RenderInput&) const override
    {
        observed_.store(QThread::currentThreadId());
        return markdown;
    }

private:
    std::atomic<void*>& observed_;
};

class SlowPreprocessor final : public IMarkdownPreprocessor {
public:
    [[nodiscard]] QString id() const override { return QStringLiteral("slow"); }

    [[nodiscard]] QString process(QString markdown, const RenderInput&) const override
    {
        QThread::msleep(150);
        return markdown;
    }
};

[[nodiscard]] std::shared_ptr<const RenderPipeline>
makePipeline(std::shared_ptr<const IMarkdownPreprocessor> preprocessor = nullptr)
{
    std::vector<std::shared_ptr<const IMarkdownPreprocessor>> preprocessors;
    if (preprocessor) {
        preprocessors.push_back(std::move(preprocessor));
    }
    return std::make_shared<RenderPipeline>(
        std::move(preprocessors), std::vector<std::shared_ptr<const IHtmlPostprocessor>>{},
        std::vector<std::shared_ptr<const IPreviewAssetProvider>>{});
}

} // namespace

class TestRenderScheduler : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void defaultDebounceIsThreeHundredMilliseconds();
    void rendersOnlyAfterDebounce();
    void coalescesRapidRequests();
    void deliversOnlyNewestResult();
    void rendersFiveMegabytesOnWorkerThread();
};

// mvp-reader AC-5: the default debounce interval is 300 ms.
void TestRenderScheduler::defaultDebounceIsThreeHundredMilliseconds()
{
    RenderScheduler scheduler;
    QCOMPARE(scheduler.debounceInterval(), 300);
}

// mvp-reader AC-5: a render happens only after the debounce interval has passed.
void TestRenderScheduler::rendersOnlyAfterDebounce()
{
    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline());
    scheduler.setDebounceInterval(50);

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    scheduler.requestRender(QStringLiteral("hello"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"));
    QTest::qWait(10);
    QCOMPARE(spy.count(), 0);
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);
}

// mvp-reader AC-5: rapid edits restart the timer and produce a single render.
void TestRenderScheduler::coalescesRapidRequests()
{
    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline());
    scheduler.setDebounceInterval(50);

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    for (int index = 0; index < 10; ++index) {
        scheduler.requestRender(QStringLiteral("edit %1").arg(index),
                                QStringLiteral("/tmp/doc.md"), QStringLiteral("/tmp"));
        QTest::qWait(5);
    }
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);
    QTest::qWait(100);
    QCOMPARE(spy.count(), 1);
}

// mvp-reader AC-6: a render that is superseded while running is not delivered.
void TestRenderScheduler::deliversOnlyNewestResult()
{
    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline(std::make_shared<SlowPreprocessor>()));

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    scheduler.requestRender(QStringLiteral("first"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"), true);
    QTest::qWait(20);
    scheduler.requestRender(QStringLiteral("second"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"), true);

    QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
    QTest::qWait(100);
    QCOMPARE(spy.count(), 1);
    const RenderResult result = spy.at(0).at(0).value<RenderResult>();
    QVERIFY(result.html.contains(QStringLiteral("second")));
    QVERIFY(!result.html.contains(QStringLiteral("first")));
}

// mvp-reader AC-19: a 5 MB document renders on a non-GUI thread in under 5 s.
void TestRenderScheduler::rendersFiveMegabytesOnWorkerThread()
{
    std::atomic<void*> workerThread{nullptr};
    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline(std::make_shared<ThreadRecordingPreprocessor>(workerThread)));

    const QString line =
        QStringLiteral("# Heading\n\nA paragraph with *emphasis* and a [link](https://example.com).\n\n");
    const qsizetype copies = (5 * 1024 * 1024) / line.size() + 1;
    const QString largeDocument = line.repeated(copies);

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    QElapsedTimer timer;
    timer.start();
    scheduler.requestRender(largeDocument, QStringLiteral("/tmp/doc.md"), QStringLiteral("/tmp"),
                            true);
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
    QVERIFY2(timer.elapsed() < 5000, "5 MB render must finish within 5 s");

    const RenderResult result = spy.at(0).at(0).value<RenderResult>();
    QVERIFY(!result.html.isEmpty());
    QVERIFY(workerThread.load() != nullptr);
    QVERIFY(workerThread.load() != QThread::currentThreadId());
}

QTEST_MAIN(TestRenderScheduler)
#include "tst_renderscheduler.moc"
