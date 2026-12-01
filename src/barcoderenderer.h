/*
 * Renders barcodes to PNG files for QML Image items.
 *
 * Stock Sailfish OS 5.x does not ship the QtQuick development headers,
 * so the application cannot use QQuickPaintedItem. Generating a PNG and
 * letting QML display it keeps the C++ side on QtCore/QtGui/QtQml.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_BARCODERENDERER_H
#define HARBOUR_CATIMA_BARCODERENDERER_H

#include <QHash>
#include <QObject>
#include <QString>

class BarcodeRenderer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit BarcodeRenderer(QObject *parent = nullptr);

    QString lastError() const { return m_lastError; }

    // Returns an absolute PNG path, or an empty string on failure.
    Q_INVOKABLE QString render(const QString &value, const QString &format,
                               int width, int height);

signals:
    void lastErrorChanged();

private:
    QString m_cacheDir;
    QHash<QString, QString> m_cache;
    QString m_lastError;
};

#endif // HARBOUR_CATIMA_BARCODERENDERER_H
