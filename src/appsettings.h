/*
 * Small QSettings-backed configuration object.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_APPSETTINGS_H
#define HARBOUR_CATIMA_APPSETTINGS_H

#include <QObject>
#include <QScopedPointer>

class QSettings;

class AppSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool keepScreenOn READ keepScreenOn WRITE setKeepScreenOn
               NOTIFY keepScreenOnChanged)

public:
    explicit AppSettings(QObject *parent = nullptr);
    ~AppSettings();

    bool keepScreenOn() const;
    void setKeepScreenOn(bool enabled);

signals:
    void keepScreenOnChanged();

private:
    QScopedPointer<QSettings> m_settings;
};

#endif // HARBOUR_CATIMA_APPSETTINGS_H
