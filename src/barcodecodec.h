/*
 * Thin wrapper around zxing-cpp, kept free of zxing types in the header.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_BARCODECODEC_H
#define HARBOUR_CATIMA_BARCODECODEC_H

#include <QImage>
#include <QList>
#include <QString>

namespace BarcodeCodec {

struct Decoded
{
    QString text;
    QString format; // Catima name, e.g. CODE_128
};

// maxSymbols: 1 for the live scanner, 0 for all codes in a photo.
QList<Decoded> decodeImage(const QImage &image, int maxSymbols);
QList<Decoded> decodeLuma(const uchar *data, int width, int height, int stride,
                          int maxSymbols);

// Returns an empty image and fills error on failure.
QImage encode(const QString &value, const QString &format, QString *error);

} // namespace BarcodeCodec

#endif // HARBOUR_CATIMA_BARCODECODE_H
