/*
 * Filesystem locations of the application's own data.
 *
 * Sailjail grants write access to
 *   ~/.local/share/<OrganizationName>/<ApplicationName>
 *   ~/.config/<OrganizationName>/<ApplicationName>
 * where both names come from the [X-Sailjail] section of the desktop file.
 * They are spelled out here instead of relying on QStandardPaths::
 * AppDataLocation, which would depend on QCoreApplication::applicationName()
 * -- a value libsailfishapp also needs in order to locate the QML tree.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_PATHS_H
#define HARBOUR_CATIMA_PATHS_H

#include <QStandardPaths>
#include <QString>

namespace CatimaPaths {

// Must stay in step with harbour-catima.desktop.
inline QString sandboxSubdirectory()
{
    return QStringLiteral("org.catima.sailfish/catima");
}

inline QString dataDir()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                + QStringLiteral("/.local/share");
    }
    return base + QLatin1Char('/') + sandboxSubdirectory();
}

inline QString configDir()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                + QStringLiteral("/.config");
    }
    return base + QLatin1Char('/') + sandboxSubdirectory();
}

} // namespace CatimaPaths

#endif // HARBOUR_CATIMA_PATHS_H
