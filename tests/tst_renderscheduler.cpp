/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_renderscheduler.cpp
 * @brief Tests for debounce, off-thread rendering and newest-result delivery.
 */
#include "core/RenderScheduler.hpp"

#include "core/extensions/ExtensionRegistry.hpp"

#include <QElapsedTimer>
#include <QSemaphore>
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

/// Holds its first render until the test releases it and counts every entry.
class GatedPreprocessor final : public IMarkdownPreprocessor {
public:
    GatedPreprocessor(QSemaphore& started, QSemaphore& release)
        : started_(started)
        , release_(release)
    {
    }

    [[nodiscard]] QString id() const override { return QStringLiteral("gated"); }

    [[nodiscard]] QString process(QString markdown, const RenderInput&) const override
    {
        const int entry = entries_.fetch_add(1);
        started_.release();
        if (entry == 0) {
            release_.acquire(); // block the first render only
        }
        return markdown;
    }

    [[nodiscard]] int entries() const noexcept { return entries_.load(); }

private:
    QSemaphore& started_;
    QSemaphore& release_;
    mutable std::atomic<int> entries_{0};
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
    void supersedesRunningRenderOnDebouncedRequest();
    void skipsSupersededQueuedRenders();
    void rendersFiveMegabytesOnWorkerThread();
};

// mvp-reader-1-core AC-3: the default debounce interval is 300 ms.
void TestRenderScheduler::defaultDebounceIsThreeHundredMilliseconds()
{
    RenderScheduler scheduler;
    QCOMPARE(scheduler.debounceInterval(), 300);
}

// mvp-reader-1-core AC-3: a render happens only after the debounce interval has passed.
void TestRenderScheduler::rendersOnlyAfterDebounce()
{
    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline());
    scheduler.setDebounceInterval(200);

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    scheduler.requestRender(QStringLiteral("hello"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"));
    QCOMPARE(spy.count(), 0); // never rendered synchronously
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
}

// mvp-reader-1-core AC-3: rapid edits restart the timer and only the newest edit renders.
void TestRenderScheduler::coalescesRapidRequests()
{
    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline());
    scheduler.setDebounceInterval(200);

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    for (int index = 0; index < 10; ++index) {
        scheduler.requestRender(QStringLiteral("edit %1").arg(index),
                                QStringLiteral("/tmp/doc.md"), QStringLiteral("/tmp"));
        QTest::qWait(10); // total 100 ms, always inside the 200 ms window
    }
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);

    const RenderResult result = spy.at(0).at(0).value<RenderResult>();
    QVERIFY(result.html.contains(QStringLiteral("edit 9")));
    QVERIFY(!result.html.contains(QStringLiteral("edit 0")));

    QTest::qWait(400); // longer than the debounce; nothing else may be delivered
    QCOMPARE(spy.count(), 1);
}

// mvp-reader-1-core AC-4: a debounced request that supersedes a running render drops the old result.
void TestRenderScheduler::supersedesRunningRenderOnDebouncedRequest()
{
    QSemaphore started;
    QSemaphore release;
    auto preprocessor = std::make_shared<GatedPreprocessor>(started, release);

    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline(preprocessor));
    scheduler.setDebounceInterval(300);

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    scheduler.requestRender(QStringLiteral("first"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"), true);
    QVERIFY2(started.tryAcquire(1, 5000), "first render must reach the worker");

    // While the first render is blocked, a debounced request arrives and supersedes it.
    scheduler.requestRender(QStringLiteral("second"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"));
    release.release(); // finish "first" before the 300 ms debounce timer fires

    // The finished handler must drop "first" instead of delivering it.
    QTest::qWait(100); // less than the debounce, enough to deliver the finished event
    QCOMPARE(spy.count(), 0);
    QCOMPARE(preprocessor->entries(), 1);

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);

    const RenderResult result = spy.at(0).at(0).value<RenderResult>();
    QVERIFY(result.html.contains(QStringLiteral("second")));
    QVERIFY(!result.html.contains(QStringLiteral("first")));
    QCOMPARE(preprocessor->entries(), 2);
}

// mvp-reader-1-core AC-4: renders already queued behind a newer request are skipped, not executed.
void TestRenderScheduler::skipsSupersededQueuedRenders()
{
    QSemaphore started;
    QSemaphore release;
    auto preprocessor = std::make_shared<GatedPreprocessor>(started, release);

    RenderScheduler scheduler;
    scheduler.setPipeline(makePipeline(preprocessor));

    QSignalSpy spy(&scheduler, &RenderScheduler::rendered);
    scheduler.requestRender(QStringLiteral("first"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"), true);
    QVERIFY2(started.tryAcquire(1, 5000), "first render must reach the worker");

    // Both requests are queued on the one-thread pool while the first render blocks.
    scheduler.requestRender(QStringLiteral("second"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"), true);
    scheduler.requestRender(QStringLiteral("third"), QStringLiteral("/tmp/doc.md"),
                            QStringLiteral("/tmp"), true);
    release.release();

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
    // "first" ran, "second" was superseded before rendering, "third" ran.
    QCOMPARE(preprocessor->entries(), 2);

    const RenderResult result = spy.at(0).at(0).value<RenderResult>();
    QVERIFY(result.html.contains(QStringLiteral("third")));
    QVERIFY(!result.html.contains(QStringLiteral("second")));
}

// mvp-reader-1-core AC-8: a 5 MB document renders on a non-GUI thread in under 5 s.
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
