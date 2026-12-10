/**
 * SPDX-License-Identifier: Apache-2.0
 * @file main.cpp
 * @brief TriMark entry point. Build scaffold only: verifies that Qt WebEngine
 *        and cmark-gfm are found and linked. The application wiring
 *        (src/app) replaces the body with the MVP feature.
 */
#include "rz_config.hpp"

#include <QApplication>
#include <QLabel>
#include <QString>

#include <cmark-gfm.h>

int main(int argc, char* argv[])
{
    const QApplication app{argc, argv};
    QApplication::setApplicationName(QString::fromUtf8(trimark::config::progLongName));
    QApplication::setApplicationVersion(QString::fromUtf8(trimark::config::projectVersion));
    QApplication::setOrganizationName(QString::fromUtf8(trimark::config::progOrganizationName));
    QApplication::setOrganizationDomain(QString::fromUtf8(trimark::config::progOrganizationDomain));

    QLabel label{QApplication::translate("main", "TriMark %1 (cmark-gfm %2)")
                     .arg(QApplication::applicationVersion(),
                          QString::fromUtf8(cmark_version_string()))};
    label.show();
    return QApplication::exec();
}
