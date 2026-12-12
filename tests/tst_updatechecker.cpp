/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_updatechecker.cpp
 * @brief Tests of the background release check and its status-bar entry
 *        (feature update-check). A local HTTP server stands in for GitHub; no
 *        test reaches the network.
 */
#include "app/Application.hpp"
#include "app/UpdateChecker.hpp"
#include "core/BuildInfo.hpp"
#include "core/SettingsManager.hpp"
#include "core/UpdateInfo.hpp"
#include "ui/MainWindow.hpp"
#include "ui/PreferencesDialog.hpp"

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QList>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
#include <QStatusBar>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QUrl>
#include <QVersionNumber>
#include <QWebEngineUrlScheme>

#include <memory>
#include <optional>

namespace {

/** @brief Answers every request with one fixed HTTP response, or never. */
class FakeHttpServer final : public QObject {
public:
    FakeHttpServer()
    {
        connect(&server_, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* socket = server_.nextPendingConnection()) {
                ++connections_;
                connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                    buffer_ += socket->readAll();
                    if (!buffer_.contains("\r\n\r\n")) {
                        return;
                    }
                    requests_.append(buffer_);
                    buffer_.clear();
                    if (stall_) {
                        return; // never answer
                    }
                    socket->write(response_);
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    bool listen() { return server_.listen(QHostAddress::LocalHost); }
    [[nodiscard]] QUrl url() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/repos/Zheng-Bote/trimark/releases/latest")
                        .arg(server_.serverPort()));
    }
    void respond(int status, const QByteArray& body)
    {
        response_ = QByteArrayLiteral("HTTP/1.1 ") + QByteArray::number(status)
                    + QByteArrayLiteral(" X\r\nContent-Type: application/json\r\nContent-Length: ")
                    + QByteArray::number(body.size())
                    + QByteArrayLiteral("\r\nConnection: close\r\n\r\n") + body;
    }
    void stall() { stall_ = true; }
    [[nodiscard]] int connections() const { return connections_; }
    [[nodiscard]] const QList<QByteArray>& requests() const { return requests_; }

private:
    QTcpServer server_;
    QByteArray response_;
    QByteArray buffer_;
    QList<QByteArray> requests_;
    int connections_{0};
    bool stall_{false};
};

[[nodiscard]] QByteArray release(const char* tag)
{
    return QByteArrayLiteral(R"({"tag_name":")") + tag + QByteArrayLiteral(R"("})");
}

/** @brief The status-bar text in the language the application installed. */
[[nodiscard]] QString availableText(const char* version)
{
    return QCoreApplication::translate("trimark::ui::MainWindow", "Version %1 available")
        .arg(QString::fromLatin1(version));
}

[[nodiscard]] QDateTime fixedNow()
{
    return QDateTime::fromString(QStringLiteral("2026-12-12T12:00:00Z"), Qt::ISODate);
}

} // namespace

class TestUpdateChecker : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void sendsOneGetWithGitHubHeaders();
    void secondStartWhileRunningIsIgnored();
    void destroyingDuringARequestEmitsNothing();
    void timeoutYieldsNothing();
    void failuresYieldNothing();
    void oversizeAnswerYieldsNothing();
    void refusedConnectionYieldsNothing();

    void storedNewerVersionIsShownWithoutARequest();
    void dueCheckShowsTheNewerVersionAndStoresIt();
    void equalOrOlderVersionShowsNothing();
    void failedCheckChangesNothingVisible();
    void clickOpensTheFixedReleasePage();
    void preferenceOffSendsNothingAndHidesTheEntry();
    void quitDuringACheckDoesNotWait();

private:
    [[nodiscard]] trimark::app::Application& makeApplication();
    [[nodiscard]] std::optional<QVersionNumber> runChecker(const QByteArray& response, int status);

    std::unique_ptr<QTemporaryDir> dir_;
    std::unique_ptr<QSettings> settings_;
    std::unique_ptr<trimark::app::Application> application_;
    std::unique_ptr<FakeHttpServer> server_;
};

void TestUpdateChecker::init()
{
    dir_ = std::make_unique<QTemporaryDir>();
    QVERIFY(dir_->isValid());
    settings_ = std::make_unique<QSettings>(dir_->path() + QStringLiteral("/trimark.ini"),
                                            QSettings::IniFormat);
    server_ = std::make_unique<FakeHttpServer>();
    QVERIFY(server_->listen());
}

void TestUpdateChecker::cleanup()
{
    application_.reset();
    server_.reset();
    settings_.reset();
    dir_.reset();
}

trimark::app::Application& TestUpdateChecker::makeApplication()
{
    application_ = std::make_unique<trimark::app::Application>(settings_.get());
    application_->updateChecker().setUrl(server_->url());
    application_->updateChecker().setTimeoutMs(3000);
    // No test may open a real browser.
    application_->mainWindow()->setUrlOpener([](const QUrl&) {});
    application_->show();
    return *application_;
}

std::optional<QVersionNumber> TestUpdateChecker::runChecker(const QByteArray& response,
                                                            int status)
{
    server_->respond(status, response);
    trimark::app::UpdateChecker checker(server_->url());
    QSignalSpy spy(&checker, &trimark::app::UpdateChecker::finished);
    checker.start();
    if (!spy.wait(5000)) {
        return QVersionNumber(); // marks "no signal" for the caller
    }
    return spy.takeFirst().at(0).value<std::optional<QVersionNumber>>();
}

// update-check AC-3: one GET with GitHub's media type and a TriMark user agent.
void TestUpdateChecker::sendsOneGetWithGitHubHeaders()
{
    const std::optional<QVersionNumber> version = runChecker(release("v99.1.0"), 200);
    QCOMPARE(version, std::optional<QVersionNumber>(QVersionNumber(99, 1, 0)));
    QCOMPARE(server_->connections(), 1);
    QCOMPARE(server_->requests().size(), 1);
    const QByteArray request = server_->requests().first().toLower();
    QVERIFY(request.startsWith("get /repos/zheng-bote/trimark/releases/latest http/1.1\r\n"));
    QVERIFY(request.contains("\r\naccept: application/vnd.github+json\r\n"));
    QVERIFY(request.contains(
        ("\r\nuser-agent: trimark/" + trimark::core::applicationVersion().toLatin1() + "\r\n")
            .toLower()));
    QVERIFY(!request.contains("\r\ncookie:"));
    QVERIFY(!request.contains("\r\nauthorization:"));
}

// update-check AC-3: a second start() while a request runs sends nothing.
void TestUpdateChecker::secondStartWhileRunningIsIgnored()
{
    server_->stall();
    trimark::app::UpdateChecker checker(server_->url());
    checker.start();
    QVERIFY(checker.isRunning());
    checker.start();
    QTRY_COMPARE(server_->requests().size(), 1);
    QTest::qWait(200);
    QCOMPARE(server_->connections(), 1);
}

// update-check AC-3: a request in flight is aborted on destruction, silently.
void TestUpdateChecker::destroyingDuringARequestEmitsNothing()
{
    server_->stall();
    auto checker = std::make_unique<trimark::app::UpdateChecker>(server_->url());
    int finishedCount = 0;
    connect(checker.get(), &trimark::app::UpdateChecker::finished, this,
            [&finishedCount] { ++finishedCount; });
    checker->start();
    QTRY_COMPARE(server_->requests().size(), 1);
    checker.reset();
    QTest::qWait(200);
    QCOMPARE(finishedCount, 0);
}

// update-check AC-5: a server that never answers ends in "no version".
void TestUpdateChecker::timeoutYieldsNothing()
{
    server_->stall();
    trimark::app::UpdateChecker checker(server_->url());
    checker.setTimeoutMs(300);
    QSignalSpy spy(&checker, &trimark::app::UpdateChecker::finished);
    checker.start();
    QVERIFY(spy.wait(5000));
    QVERIFY(!spy.takeFirst().at(0).value<std::optional<QVersionNumber>>().has_value());
    QVERIFY(!checker.isRunning());
}

// update-check AC-5: HTTP errors (rate limit included) and invalid answers
// end in "no version".
void TestUpdateChecker::failuresYieldNothing()
{
    QCOMPARE(runChecker(QByteArrayLiteral(R"({"message":"API rate limit exceeded"})"), 403),
             std::optional<QVersionNumber>());
    QCOMPARE(runChecker(QByteArrayLiteral(R"({"message":"Not Found"})"), 404),
             std::optional<QVersionNumber>());
    QCOMPARE(runChecker(release("v99.0.0"), 500), std::optional<QVersionNumber>());
    QCOMPARE(runChecker(QByteArrayLiteral("<html>maintenance</html>"), 200),
             std::optional<QVersionNumber>());
    QCOMPARE(runChecker(release("v99.0.0-beta"), 200), std::optional<QVersionNumber>());
}

// update-check AC-5: an answer above the size limit is dropped.
void TestUpdateChecker::oversizeAnswerYieldsNothing()
{
    const QByteArray body = QByteArrayLiteral(R"({"tag_name":"v99.0.0","body":")")
                            + QByteArray(trimark::core::kMaxReleaseResponseBytes, 'a')
                            + QByteArrayLiteral(R"("})");
    QCOMPARE(runChecker(body, 200), std::optional<QVersionNumber>());
}

// update-check AC-5: no server at all ends in "no version".
void TestUpdateChecker::refusedConnectionYieldsNothing()
{
    const QUrl url = server_->url();
    server_.reset(); // closes the port
    trimark::app::UpdateChecker checker(url);
    QSignalSpy spy(&checker, &trimark::app::UpdateChecker::finished);
    checker.start();
    QVERIFY(spy.wait(5000));
    QVERIFY(!spy.takeFirst().at(0).value<std::optional<QVersionNumber>>().has_value());
}

// update-check AC-4: a newer version stored by an earlier check is shown at
// once; within 24 hours no request is sent.
void TestUpdateChecker::storedNewerVersionIsShownWithoutARequest()
{
    trimark::core::SettingsManager seed(*settings_);
    seed.setLatestKnownVersion(QVersionNumber(99, 0, 0));
    seed.setLastUpdateCheck(fixedNow().addSecs(-3600));
    seed.sync();

    trimark::app::Application& application = makeApplication();
    QToolButton* button = application.mainWindow()->updateButton();
    QVERIFY(button->isHidden());
    application.startUpdateCheck(fixedNow());
    QVERIFY(button->isVisible());
    QCOMPARE(button->text(), availableText("99.0.0"));
    QTest::qWait(200);
    QCOMPARE(server_->connections(), 0);
}

// update-check AC-2, AC-4: a due check asks once, stores the attempt and the
// version, and shows a newer one next to the version label.
void TestUpdateChecker::dueCheckShowsTheNewerVersionAndStoresIt()
{
    server_->respond(200, release("v99.1.0"));
    trimark::app::Application& application = makeApplication();
    application.startUpdateCheck(fixedNow());
    QToolButton* button = application.mainWindow()->updateButton();
    QTRY_VERIFY(button->isVisible());
    QCOMPARE(button->text(), availableText("99.1.0"));
    QCOMPARE(server_->connections(), 1);
    QCOMPARE(application.settingsManager().lastUpdateCheck(), fixedNow());
    QCOMPARE(application.settingsManager().latestKnownVersion(), QVersionNumber(99, 1, 0));

    // A second start within the day sends nothing.
    application.startUpdateCheck(fixedNow().addSecs(600));
    QTest::qWait(200);
    QCOMPARE(server_->connections(), 1);
}

// update-check AC-4: the running version or an older one shows nothing.
void TestUpdateChecker::equalOrOlderVersionShowsNothing()
{
    const std::optional<QVersionNumber> running =
        trimark::core::parseReleaseVersion(trimark::core::applicationVersion());
    if (!running.has_value()) {
        QSKIP("the build version is not a plain x.y.z release version");
    }
    // The running version itself and an older one (0.0.0).
    for (const QVersionNumber& offered : {*running, QVersionNumber(0, 0, 0)}) {
        cleanup();
        init();
        const QByteArray tag = "v" + offered.toString().toLatin1();
        server_->respond(200, QByteArrayLiteral("{\"tag_name\":\"") + tag
                                  + QByteArrayLiteral("\"}"));
        trimark::app::Application& application = makeApplication();
        QSignalSpy spy(&application.updateChecker(), &trimark::app::UpdateChecker::finished);
        application.startUpdateCheck(fixedNow());
        QVERIFY(spy.wait(5000));
        QVERIFY(spy.takeFirst().at(0).value<std::optional<QVersionNumber>>().has_value());
        QVERIFY2(application.mainWindow()->updateButton()->isHidden(), tag.constData());
    }
}

// update-check AC-5: a failed check shows nothing, keeps the stored version and
// leaves the status bar alone; it still counts as the day's attempt.
void TestUpdateChecker::failedCheckChangesNothingVisible()
{
    server_->respond(403, QByteArrayLiteral(R"({"message":"API rate limit exceeded"})"));
    trimark::app::Application& application = makeApplication();
    trimark::ui::MainWindow* window = application.mainWindow();
    const QString messageBefore = window->statusBar()->currentMessage();
    application.startUpdateCheck(fixedNow());
    QTRY_COMPARE(server_->connections(), 1);
    QTest::qWait(300);
    QVERIFY(window->updateButton()->isHidden());
    QCOMPARE(window->statusBar()->currentMessage(), messageBefore);
    QVERIFY(application.settingsManager().latestKnownVersion().isNull());
    QCOMPARE(application.settingsManager().lastUpdateCheck(), fixedNow());
}

// update-check AC-4: the entry is keyboard-reachable and opens the fixed page,
// whatever the answer contained.
void TestUpdateChecker::clickOpensTheFixedReleasePage()
{
    trimark::app::Application& application = makeApplication();
    trimark::ui::MainWindow* window = application.mainWindow();
    QList<QUrl> opened;
    window->setUrlOpener([&opened](const QUrl& url) { opened.append(url); });
    window->setAvailableUpdate(QStringLiteral("99.0.0"));
    QToolButton* button = window->updateButton();
    QCOMPARE(button->focusPolicy(), Qt::StrongFocus);
    QVERIFY(!button->toolTip().isEmpty());
    QTest::mouseClick(button, Qt::LeftButton);
    QCOMPARE(opened, QList<QUrl>{QUrl(QStringLiteral(
                         "https://github.com/Zheng-Bote/trimark/releases/latest"))});
    button->setFocus();
    QTest::keyClick(button, Qt::Key_Space);
    QCOMPARE(opened.size(), 2);
    window->setAvailableUpdate(QString());
    QVERIFY(button->isHidden());
}

// update-check AC-6: switched off, no request and no entry; switching it on
// in Preferences shows a stored newer version again, off hides it.
void TestUpdateChecker::preferenceOffSendsNothingAndHidesTheEntry()
{
    trimark::core::SettingsManager seed(*settings_);
    seed.setCheckForUpdates(false);
    seed.setLatestKnownVersion(QVersionNumber(99, 0, 0));
    // Switching on below uses the real clock: an attempt "now" keeps it not due.
    seed.setLastUpdateCheck(QDateTime::currentDateTimeUtc());
    seed.sync();

    trimark::app::Application& application = makeApplication();
    trimark::ui::MainWindow* window = application.mainWindow();
    application.startUpdateCheck(fixedNow().addDays(3));
    QTest::qWait(200);
    QCOMPARE(server_->connections(), 0);
    QVERIFY(window->updateButton()->isHidden());

    std::unique_ptr<trimark::ui::PreferencesDialog> dialog(window->createPreferencesDialog());
    auto* check = dialog->findChild<QCheckBox*>(QStringLiteral("checkForUpdatesCheck"));
    QVERIFY(check != nullptr);
    QVERIFY(!check->isChecked());
    // Switching on runs the check flow of this session: the stored version is
    // shown at once; no request, because the last attempt is less than a day old.
    check->setChecked(true);
    QVERIFY(application.settingsManager().checkForUpdates());
    QVERIFY(window->updateButton()->isVisible());
    QTest::qWait(200);
    QCOMPARE(server_->connections(), 0);
    check->setChecked(false);
    QVERIFY(!application.settingsManager().checkForUpdates());
    QVERIFY(window->updateButton()->isHidden());
}

// update-check AC-3: closing TriMark with a check in flight neither blocks nor
// emits into a destroyed window.
void TestUpdateChecker::quitDuringACheckDoesNotWait()
{
    server_->stall();
    trimark::app::Application& application = makeApplication();
    application.startUpdateCheck(fixedNow());
    QTRY_COMPARE(server_->requests().size(), 1);
    QVERIFY(application.updateChecker().isRunning());
    QElapsedTimer timer;
    timer.start();
    application_.reset();
    QVERIFY(timer.elapsed() < 1000);
    QTest::qWait(100);
}

int main(int argc, char* argv[])
{
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);
    QApplication app(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    TestUpdateChecker test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_updatechecker.moc"
