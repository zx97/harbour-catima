/*
 * Thin wrapper around zxing-cpp.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "barcodecodec.h"

#include <QDebug>
#include <QPainter>
#include <QTransform>

#include <stdexcept>

#if __has_include(<ZXing/ReadBarcode.h>)
#include <ZXing/Barcode.h>
#include <ZXing/BarcodeFormat.h>
#include <ZXing/ImageView.h>
#include <ZXing/ReadBarcode.h>
#include <ZXing/ReaderOptions.h>
#define HC_HAVE_ZXING 1
#else
#define HC_HAVE_ZXING 0
#endif

#if __has_include(<ZXing/CreateBarcode.h>)
#include <ZXing/CreateBarcode.h>
#endif
#if __has_include(<ZXing/WriteBarcode.h>)
#include <ZXing/WriteBarcode.h>
#endif

namespace {

#if HC_HAVE_ZXING

ZXing::BarcodeFormat formatFromCatimaName(const QString &name)
{
    const QByteArray ascii = name.toLatin1();
    if (ascii == "AZTEC") return ZXing::BarcodeFormat::Aztec;
    if (ascii == "CODABAR") return ZXing::BarcodeFormat::Codabar;
    if (ascii == "CODE_39") return ZXing::BarcodeFormat::Code39;
    if (ascii == "CODE_93") return ZXing::BarcodeFormat::Code93;
    if (ascii == "CODE_128") return ZXing::BarcodeFormat::Code128;
    if (ascii == "DATA_MATRIX") return ZXing::BarcodeFormat::DataMatrix;
    if (ascii == "EAN_8") return ZXing::BarcodeFormat::EAN8;
    if (ascii == "EAN_13") return ZXing::BarcodeFormat::EAN13;
    if (ascii == "ITF") return ZXing::BarcodeFormat::ITF;
    if (ascii == "PDF_417") return ZXing::BarcodeFormat::PDF417;
    if (ascii == "QR_CODE") return ZXing::BarcodeFormat::QRCode;
    if (ascii == "UPC_A") return ZXing::BarcodeFormat::UPCA;
    if (ascii == "UPC_E") return ZXing::BarcodeFormat::UPCE;
    return ZXing::BarcodeFormat::None;
}

QString catimaNameFromFormat(ZXing::BarcodeFormat format)
{
    switch (format) {
    case ZXing::BarcodeFormat::Aztec: return QStringLiteral("AZTEC");
    case ZXing::BarcodeFormat::Codabar: return QStringLiteral("CODABAR");
    case ZXing::BarcodeFormat::Code39: return QStringLiteral("CODE_39");
    case ZXing::BarcodeFormat::Code93: return QStringLiteral("CODE_93");
    case ZXing::BarcodeFormat::Code128: return QStringLiteral("CODE_128");
    case ZXing::BarcodeFormat::DataMatrix: return QStringLiteral("DATA_MATRIX");
    case ZXing::BarcodeFormat::EAN8: return QStringLiteral("EAN_8");
    case ZXing::BarcodeFormat::EAN13: return QStringLiteral("EAN_13");
    case ZXing::BarcodeFormat::ITF: return QStringLiteral("ITF");
    case ZXing::BarcodeFormat::PDF417: return QStringLiteral("PDF_417");
    case ZXing::BarcodeFormat::QRCode:
    case ZXing::BarcodeFormat::MicroQRCode:
    case ZXing::BarcodeFormat::RMQRCode: return QStringLiteral("QR_CODE");
    case ZXing::BarcodeFormat::UPCA: return QStringLiteral("UPC_A");
    case ZXing::BarcodeFormat::UPCE: return QStringLiteral("UPC_E");
    case ZXing::BarcodeFormat::DataBar: return QStringLiteral("RSS_14");
    case ZXing::BarcodeFormat::DataBarExpanded: return QStringLiteral("RSS_EXPANDED");
    default: return QString();
    }
}


bool isCodabarGuard(QChar c)
{
    const QChar upper = c.toUpper();
    return upper == QLatin1Char('A') || upper == QLatin1Char('B')
            || upper == QLatin1Char('C') || upper == QLatin1Char('D');
}

QString normalizedCodabar(const QString &value)
{
    QString result = value;
    if (result.isEmpty()) {
        return result;
    }
    if (!isCodabarGuard(result.at(0))) {
        result.prepend(QLatin1Char('A'));
    }
    if (!isCodabarGuard(result.at(result.size() - 1))) {
        result.append(QLatin1Char('A'));
    }
    return result;
}

int ean8CheckDigit(const QString &sevenDigits)
{
    int sum = 0;
    for (int i = 0; i < sevenDigits.size(); ++i) {
        const int digit = sevenDigits.at(i).digitValue();
        sum += (i % 2 == 0) ? digit * 3 : digit;
    }
    return (10 - (sum % 10)) % 10;
}

QString normalizedEan8(const QString &value)
{
    // zint expects the seven payload digits and computes the check digit.
    if (value.size() == 8 && ean8CheckDigit(value.left(7)) == value.at(7).digitValue()) {
        return value.left(7);
    }
    return value;
}

// zxing-cpp 2.x calls this withQuietZones(), 3.x calls it addQuietZones().
template <typename Options>
auto setQuietZones(Options &options, bool enabled, int)
    -> decltype(options.addQuietZones(enabled), void())
{
    options.addQuietZones(enabled);
}

template <typename Options>
void setQuietZones(Options &options, bool enabled, long)
{
    options.withQuietZones(enabled);
}

#endif // HC_HAVE_ZXING

} // namespace

namespace BarcodeCodec {

QList<Decoded> decodeLuma(const uchar *data, int width, int height, int stride,
                          int maxSymbols)
{
    QList<Decoded> result;
#if HC_HAVE_ZXING
    if (!data || width <= 0 || height <= 0 || stride < width) {
        return result;
    }

    try {
        ZXing::ReaderOptions options;
        options.setFormats(ZXing::BarcodeFormat::Any);
        options.setTryHarder(true);
        options.setTryRotate(true);
        options.setTryInvert(true);
        options.setTryDownscale(true);
        options.setMaxNumberOfSymbols(static_cast<uint8_t>(maxSymbols));

        const ZXing::ImageView view(data, width, height, ZXing::ImageFormat::Lum, stride);
        const ZXing::Barcodes barcodes = ZXing::ReadBarcodes(view, options);
        for (const ZXing::Barcode &barcode : barcodes) {
            if (!barcode.isValid()) {
                continue;
            }
            Decoded decoded;
            decoded.text = QString::fromStdString(barcode.text());
            decoded.format = catimaNameFromFormat(barcode.format());
            if (decoded.format == QLatin1String("CODABAR")
                    && decoded.text.size() > 2
                    && isCodabarGuard(decoded.text.at(0))
                    && isCodabarGuard(decoded.text.at(decoded.text.size() - 1))) {
                decoded.text = decoded.text.mid(1, decoded.text.size() - 2);
            }

            // zxing-cpp 3.x returns GTIN values in their EAN-13 form. Catima
            // (ZXing Java) reports UPC-A for a leading zero and an expanded
            // EAN-13 for UPC-E; normalize to those shapes so a scanned code
            // can be re-encoded later.
            if (decoded.format == QLatin1String("EAN_13")
                    && decoded.text.size() == 13
                    && decoded.text.startsWith(QLatin1Char('0'))) {
                decoded.format = QStringLiteral("UPC_A");
                decoded.text = decoded.text.mid(1);
            } else if (decoded.format == QLatin1String("UPC_E")
                       && decoded.text.size() == 13) {
                decoded.format = QStringLiteral("EAN_13");
            }
            if (!decoded.text.isEmpty()) {
                result.append(decoded);
            }
        }
    } catch (const std::exception &e) {
        qWarning() << "Barcode decoding failed:" << e.what();
    }
#else
    Q_UNUSED(data)
    Q_UNUSED(width)
    Q_UNUSED(height)
    Q_UNUSED(stride)
    Q_UNUSED(maxSymbols)
#endif
    return result;
}

QList<Decoded> decodeImage(const QImage &image, int maxSymbols)
{
    QList<Decoded> result;
    if (image.isNull()) {
        return result;
    }

    QImage source = image;
    // Alpha would turn transparent pixels into black and destroy the code.
    if (source.hasAlphaChannel()) {
        QImage flattened(source.size(), QImage::Format_RGB32);
        flattened.fill(Qt::white);
        QPainter painter(&flattened);
        painter.drawImage(0, 0, source);
        painter.end();
        source = flattened;
    }

    if (source.format() != QImage::Format_Grayscale8) {
        source = source.convertToFormat(QImage::Format_Grayscale8);
    }

    // Photos from a 48 MPix camera are needlessly expensive to scan.
    const int maxDimension = 2000;
    if (qMax(source.width(), source.height()) > maxDimension) {
        source = source.scaled(maxDimension, maxDimension, Qt::KeepAspectRatio,
                               Qt::SmoothTransformation)
                .convertToFormat(QImage::Format_Grayscale8);
    }

    result = decodeLuma(source.constBits(), source.width(),
                        source.height(), source.bytesPerLine(), maxSymbols);

    // Photos are often taken sideways. zxing-cpp's tryRotate handles the
    // camera stream well, but some matrix formats are only found after a
    // real rotation of the bitmap, so retry for file imports.
    if (result.isEmpty() && maxSymbols == 0) {
        for (int angle = 90; angle <= 270 && result.isEmpty(); angle += 90) {
            const QImage rotated = source.transformed(QTransform().rotate(angle));
            result = decodeLuma(rotated.constBits(), rotated.width(), rotated.height(),
                                rotated.bytesPerLine(), maxSymbols);
        }
    }

    return result;
}

QImage encode(const QString &value, const QString &format, QString *error)
{
    if (error) {
        error->clear();
    }

#if HC_HAVE_ZXING && (__has_include(<ZXing/CreateBarcode.h>) || __has_include(<ZXing/WriteBarcode.h>))
    if (value.isEmpty()) {
        if (error) {
            *error = QStringLiteral("No value to encode");
        }
        return QImage();
    }

    const ZXing::BarcodeFormat zxFormat = formatFromCatimaName(format);
    if (zxFormat == ZXing::BarcodeFormat::None) {
        if (error) {
            *error = QStringLiteral("Unknown barcode format: %1").arg(format);
        }
        return QImage();
    }

    QString encodedValue = value;
    if (zxFormat == ZXing::BarcodeFormat::Codabar) {
        encodedValue = normalizedCodabar(value);
    } else if (zxFormat == ZXing::BarcodeFormat::EAN8) {
        encodedValue = normalizedEan8(value);
    }

    try {
        const ZXing::CreatorOptions creatorOptions(zxFormat);
        const ZXing::Barcode barcode = ZXing::CreateBarcodeFromText(
                    encodedValue.toUtf8().toStdString(), creatorOptions);

        ZXing::WriterOptions writerOptions;
        setQuietZones(writerOptions, true, 0);
        writerOptions.scale(1);

        const ZXing::Image image = ZXing::WriteBarcodeToImage(barcode, writerOptions);
        if (image.width() <= 0 || image.height() <= 0 || !image.data()) {
            if (error) {
                *error = QStringLiteral("Encoder returned an empty image");
            }
            return QImage();
        }

        const QImage view(image.data(), image.width(), image.height(),
                          image.width(), QImage::Format_Grayscale8);
        return view.copy();
    } catch (const std::exception &e) {
        if (error) {
            *error = QString::fromStdString(e.what());
        }
        return QImage();
    }
#else
    Q_UNUSED(value)
    Q_UNUSED(format)
    if (error) {
        *error = QStringLiteral("zxing-cpp is not available");
    }
    return QImage();
#endif
}

} // namespace BarcodeCodec
