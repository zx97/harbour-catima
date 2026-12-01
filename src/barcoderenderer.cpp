/*
 * Barcode PNG renderer for QML.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "barcoderenderer.h"

#include "barcodecodec.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QStandardPaths>

BarcodeRenderer::BarcodeRenderer(QObject *parent)
    : QObject(parent)
{
    m_cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (m_cacheDir.isEmpty()) {
        m_cacheDir = QDir::homePath() + QStringLiteral("/.cache/harbour-catima");
    }
    if (!QDir(m_cacheDir).exists() && !QDir().mkpath(m_cacheDir)) {
        m_cacheDir = QDir::tempPath();
    }

    // A session never needs more than a handful of rendered sizes, but old
    // runs may have left files behind.
    const QStringList stale = QDir(m_cacheDir).entryList(
                QStringList() << QStringLiteral("barcode-*.png"), QDir::Files);
    for (int i = 0; i < stale.size(); ++i) {
        QFile::remove(QDir(m_cacheDir).filePath(stale.at(i)));
    }
}

QString BarcodeRenderer::render(const QString &value, const QString &format,
                                int width, int height)
{
    if (value.isEmpty() || format.isEmpty() || width < 2 || height < 2) {
        return QString();
    }

    const QString key = value + QLatin1Char('\x1f') + format
            + QLatin1Char('\x1f') + QString::number(width)
            + QLatin1Char('x') + QString::number(height);
    const QString cached = m_cache.value(key);
    if (!cached.isEmpty() && QFile::exists(cached)) {
        return cached;
    }

    QString error;
    const QImage base = BarcodeCodec::encode(value, format, &error);
    if (base.isNull()) {
        m_lastError = error;
        emit lastErrorChanged();
        return QString();
    }

    QImage output(width, height, QImage::Format_RGB32);
    output.fill(Qt::white);

    QImage rendered = base;
    const int integerScale = qMin(width / base.width(), height / base.height());
    if (integerScale >= 2) {
        rendered = base.scaled(base.width() * integerScale,
                               base.height() * integerScale,
                               Qt::IgnoreAspectRatio, Qt::FastTransformation);
    } else if (base.width() > width || base.height() > height) {
        rendered = base.scaled(width, height, Qt::KeepAspectRatio,
                               Qt::SmoothTransformation);
    }

    QPainter painter(&output);
    painter.drawImage((width - rendered.width()) / 2,
                      (height - rendered.height()) / 2, rendered);
    painter.end();

    const QString path = QDir(m_cacheDir).filePath(
                QStringLiteral("barcode-%1.png").arg(qHash(key), 0, 16));
    if (!output.save(path, "PNG")) {
        m_lastError = QStringLiteral("Cannot write %1").arg(path);
        emit lastErrorChanged();
        return QString();
    }

    m_cache.insert(key, path);
    return path;
}
