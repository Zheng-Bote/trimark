/**
 * SPDX-License-Identifier: Apache-2.0
 * @file main.cpp
 * @brief TriMark entry point: registers the trimark scheme, hands files to a
 *        running instance or starts the app.
 */
#include "app/Application.hpp"
#include "app/OpenRequest.hpp"
#include "app/SingleInstance.hpp"
#include "rz_config.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWebEngineUrlScheme>

int main(int argc, char* argv[])
{
    // The trimark: scheme must be registered before QApplication exists.
    QWebEngineUrlScheme scheme(QByteArrayLiteral("trimark"));
    scheme.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    scheme.setFlags(QWebEngineUrlScheme::SecureScheme);
    QWebEngineUrlScheme::registerScheme(scheme);

    const QApplication app{argc, argv};
    QApplication::setApplicationName(QString::fromUtf8(trimark::config::progLongName));
    QApplication::setApplicationVersion(QString::fromUtf8(trimark::config::projectVersion));
    QApplication::setOrganizationName(QString::fromUtf8(trimark::config::progOrganizationName));
    QApplication::setOrganizationDomain(QString::fromUtf8(trimark::config::progOrganizationDomain));

    // Feature open-with (ADR 0005): a running TriMark takes the files and this
    // process ends before it shows anything.
    const QStringList paths =
        trimark::app::filePathsFromArguments(QCoreApplication::arguments(), QDir::currentPath());
    trimark::app::SingleInstance instance(trimark::app::SingleInstance::defaultServerName());
    if (instance.forwardToRunning(paths)) {
        return 0;
    }
    instance.listen();

    trimark::app::Application application;
    QObject::connect(&instance, &trimark::app::SingleInstance::openRequested, &application,
                     &trimark::app::Application::openFiles);
    application.show();
    if (!paths.isEmpty()) {
        application.openFiles(paths);
    }
    // Feature update-check (ADR 0007): asynchronous, at most once a day, and
    // only when the preference is on; never blocks start-up.
    QTimer::singleShot(0, &application, [&application] { application.startUpdateCheck(); });
    return QApplication::exec();
}
