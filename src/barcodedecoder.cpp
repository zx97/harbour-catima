/*
 * Decode barcodes from image files.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "barcodedecoder.h"

#include "barcodecodec.h"

#include <QDir>
#include <QImage>
#include <QStandardPaths>

BarcodeDecoder::BarcodeDecoder(QObject *parent)
    : QObject(parent)
{
}

QString BarcodeDecoder::capturePath() const
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    if (directory.isEmpty()) {
        directory = QDir::tempPath();
    }
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("harbour-catima-capture.png"));
}

QVariantList BarcodeDecoder::decodeImage(const QString &path) const
{
    QVariantList result;

    QImage image(path);
    if (image.isNull()) {
        return result;
    }

    const QList<BarcodeCodec::Decoded> decoded = BarcodeCodec::decodeImage(image, 0);
    for (int i = 0; i < decoded.size(); ++i) {
        QVariantMap item;
        item.insert(QStringLiteral("text"), decoded.at(i).text);
        item.insert(QStringLiteral("format"), decoded.at(i).format);
        result.append(item);
    }
    return result;
}
