/*
 * Decode barcodes from image files (photos, screenshots, PDFs exported as
 * images). Used by the "from photo" flow.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_BARCODEDECODER_H
#define HARBOUR_CATIMA_BARCODEDECODER_H

#include <QObject>
#include <QVariantList>

class BarcodeDecoder : public QObject
{
    Q_OBJECT

public:
    explicit BarcodeDecoder(QObject *parent = nullptr);

    Q_INVOKABLE QVariantList decodeImage(const QString &path) const;

    // Path used by the scanner's "take a picture" button. A fixed name is
    // intentional: the previous capture is simply overwritten.
    Q_INVOKABLE QString capturePath() const;
};

#endif // HARBOUR_CATIMA_BARCODEDECODER_H
