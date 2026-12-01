/*
 * Small QSettings-backed configuration object.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "appsettings.h"

#include <QDebug>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>

namespace {

// Settings used to live in ~/.config/harbour-catima, outside the Sailjail
// sandbox. Copy the old file once so the screen-blanking choice survives.
void migrateLegacySettings(QSettings &settings)
{
    if (settings.contains(QStringLiteral("keepScreenOn"))) {
        return;
    }
    const QSettings old(QDir::homePath()
                        + QStringLiteral("/.config/harbour-catima/harbour-catima.conf"),
                        QSettings::IniFormat);
    if (!old.contains(QStringLiteral("keepScreenOn"))) {
        return;
    }
    settings.setValue(QStringLiteral("keepScreenOn"),
                      old.value(QStringLiteral("keepScreenOn")));
    settings.sync();
    qInfo() << "migrated keepScreenOn from the unsandboxed settings file";
}

} // namespace

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
{
    // QSettings with the default arguments would use a path the Sailjail
    // sandbox does not grant, so the file is named explicitly.
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (directory.isEmpty()) {
        directory = QDir::homePath() + QStringLiteral("/.config/harbour-catima");
    }
    QDir().mkpath(directory);
    m_settings.reset(new QSettings(directory + QStringLiteral("/catima.conf"),
                                   QSettings::IniFormat));
    migrateLegacySettings(*m_settings);
}

AppSettings::~AppSettings()
{
}

bool AppSettings::keepScreenOn() const
{
    return m_settings->value(QStringLiteral("keepScreenOn"), true).toBool();
}

void AppSettings::setKeepScreenOn(bool enabled)
{
    if (keepScreenOn() == enabled) {
        return;
    }
    m_settings->setValue(QStringLiteral("keepScreenOn"), enabled);
    m_settings->sync();
    emit keepScreenOnChanged();
}
