/*
 * Barcode codec tests. Run on a build host with zxing-cpp installed
 * (Sailfish provides it; for a Linux host build the library separately).
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "barcodecodec.h"
#include "barcodedecoder.h"

#include <QGuiApplication>
#include <QImage>
#include <QTextStream>

static int failures = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            QTextStream(stderr) << "FAIL " << __FILE__ << ":" << __LINE__ \
                                << " " #condition << "\n"; \
            ++failures; \
        } \
    } while (0)

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);

    struct Sample {
        const char *format;
        const char *value;
        const char *expected;
    };
    const Sample samples[] = {
        { "AZTEC", "HELLO AZTEC", "HELLO AZTEC" },
        { "CODABAR", "123456", "123456" },
        { "CODE_39", "HELLO39", "HELLO39" },
        { "CODE_93", "HELLO93", "HELLO93" },
        { "CODE_128", "HELLO-128", "HELLO-128" },
        { "DATA_MATRIX", "HELLO DM", "HELLO DM" },
        { "EAN_8", "96385074", "96385074" },
        { "EAN_13", "5901234123457", "5901234123457" },
        { "ITF", "123456", "123456" },
        { "PDF_417", "HELLO PDF417", "HELLO PDF417" },
        { "QR_CODE", "https://catima.app/share#store%3DTest", "https://catima.app/share#store%3DTest" },
        { "UPC_A", "036000291452", "036000291452" },
        { "UPC_E", "01234565", "01234565" },
    };

    for (const Sample &sample : samples) {
        QString error;
        const QImage image = BarcodeCodec::encode(QString::fromLatin1(sample.value),
                                                 QString::fromLatin1(sample.format),
                                                 &error);
        if (image.isNull()) {
            QTextStream(stderr) << "ENCODE FAIL " << sample.format << ": " << error << "\n";
            ++failures;
            continue;
        }
        CHECK(image.width() > 10);
        CHECK(image.height() > 5);

        const QString path = QStringLiteral("hc-barcode-%1.png")
                .arg(QString::fromLatin1(sample.format));
        CHECK(image.save(path, "PNG"));

        const QList<BarcodeCodec::Decoded> decoded = BarcodeCodec::decodeImage(image, 0);
        if (decoded.isEmpty()) {
            QTextStream(stderr) << "DECODE EMPTY " << sample.format << "\n";
            ++failures;
            continue;
        }
        // zxing-cpp versions disagree on UPC-E: 2.x keeps the 8-digit form,
        // 3.x expands it to EAN-13. Both identify the same product code.
        const bool upceEquivalent = qstrcmp(sample.format, "UPC_E") == 0
                && decoded.first().format == QStringLiteral("EAN_13")
                && decoded.first().text.size() == 13;

        if (!upceEquivalent
                && (decoded.first().text != QString::fromLatin1(sample.expected)
                    || decoded.first().format != QString::fromLatin1(sample.format))) {
            QTextStream(stderr) << "MISMATCH " << sample.format << " got '"
                                << decoded.first().text << "' as " << decoded.first().format << "\n";
        }
        CHECK(upceEquivalent
              || decoded.first().text == QString::fromLatin1(sample.expected));
        CHECK(upceEquivalent
              || decoded.first().format == QString::fromLatin1(sample.format));

        // Rotation: the scanner must still find codes upside down.
        const QImage rotated = image.transformed(QTransform().rotate(90));
        const QList<BarcodeCodec::Decoded> rotatedDecoded = BarcodeCodec::decodeImage(rotated, 0);
        if (rotatedDecoded.isEmpty()) {
            QTextStream(stderr) << "ROTATE EMPTY " << sample.format << "\n";
        }
        CHECK(!rotatedDecoded.isEmpty());
        if (!rotatedDecoded.isEmpty()) {
            const bool rotatedUpce = qstrcmp(sample.format, "UPC_E") == 0
                    && rotatedDecoded.first().format == QStringLiteral("EAN_13")
                    && rotatedDecoded.first().text.size() == 13;
            CHECK(rotatedUpce
                  || rotatedDecoded.first().text == QString::fromLatin1(sample.expected));
        }
    }

    // Inverted colours (some screens and photos).
    {
        QString error;
        const QImage image = BarcodeCodec::encode(QStringLiteral("INVERTED"),
                                                 QStringLiteral("QR_CODE"), &error);
        CHECK(!image.isNull());
        QImage inverted = image.convertToFormat(QImage::Format_RGB32);
        inverted.invertPixels();
        const QList<BarcodeCodec::Decoded> decoded = BarcodeCodec::decodeImage(inverted, 0);
        CHECK(!decoded.isEmpty());
    }

    // Unknown format must fail cleanly.
    {
        QString error;
        const QImage image = BarcodeCodec::encode(QStringLiteral("x"),
                                                 QStringLiteral("NOT_A_FORMAT"), &error);
        CHECK(image.isNull());
        CHECK(!error.isEmpty());
    }

    // The file-based API used by the "from photo" page.
    {
        BarcodeDecoder decoder;
        const QVariantList list = decoder.decodeImage(
                    QStringLiteral("hc-barcode-QR_CODE.png"));
        CHECK(!list.isEmpty());
        if (!list.isEmpty()) {
            CHECK(list.first().toMap().value(QStringLiteral("format")).toString()
                  == QStringLiteral("QR_CODE"));
        }
        CHECK(decoder.decodeImage(QStringLiteral("/nonexistent.png")).isEmpty());
    }

    QTextStream(stdout) << (failures == 0 ? "BARCODE TESTS PASSED" : "BARCODE FAILURES") << "\n";
    return failures == 0 ? 0 : 1;
}
