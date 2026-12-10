/**
 * SPDX-License-Identifier: Apache-2.0
 * @file main.cpp
 * @brief TriMark entry point: registers the trimark scheme, then starts the app.
 */
#include "app/Application.hpp"
#include "rz_config.hpp"

#include <QApplication>
#include <QString>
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

    trimark::app::Application application;
    application.show();
    return QApplication::exec();
}
