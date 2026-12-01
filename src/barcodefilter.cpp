/*
 * Camera frame barcode filter.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "barcodefilter.h"

#include "barcodecodec.h"

#include <QAbstractVideoBuffer>
#include <QElapsedTimer>
#include <QImage>
#include <QMetaObject>
#include <QVideoFrame>
#include <QVideoSurfaceFormat>

#include <cstring>

namespace {

bool frameToLuma(const QVideoFrame &frame, QImage *output)
{
    const QVideoFrame::PixelFormat pixelFormat = frame.pixelFormat();
    const int width = frame.width();
    const int height = frame.height();
    if (width <= 0 || height <= 0) {
        return false;
    }

    QImage::Format imageFormat = QVideoFrame::imageFormatFromPixelFormat(pixelFormat);
    if (imageFormat == QImage::Format_Invalid) {
        // Qt 5.6 does not map all BGRA/BGR video formats. Barcode frames are
        // black and white, so the channel order does not matter for luma.
        switch (pixelFormat) {
        case QVideoFrame::Format_BGRA32:
        case QVideoFrame::Format_BGRA32_Premultiplied:
            imageFormat = QImage::Format_ARGB32;
            break;
        case QVideoFrame::Format_BGR32:
            imageFormat = QImage::Format_RGB32;
            break;
        case QVideoFrame::Format_BGR24:
            imageFormat = QImage::Format_RGB888;
            break;
        default:
            break;
        }
    }
    if (imageFormat != QImage::Format_Invalid) {
        const QImage view(frame.bits(), width, height, frame.bytesPerLine(), imageFormat);
        if (view.isNull()) {
            return false;
        }
        *output = view.convertToFormat(QImage::Format_Grayscale8);
        return !output->isNull();
    }

    switch (pixelFormat) {
    case QVideoFrame::Format_YUV420P:
    case QVideoFrame::Format_YV12:
    case QVideoFrame::Format_NV12:
    case QVideoFrame::Format_NV21:
    case QVideoFrame::Format_IMC1:
    case QVideoFrame::Format_IMC2:
    case QVideoFrame::Format_IMC3:
    case QVideoFrame::Format_IMC4:
    case QVideoFrame::Format_YUV444: {
        if (frame.planeCount() < 1) {
            return false;
        }
        const int stride = frame.bytesPerLine(0);
        const uchar *luma = frame.bits(0);
        if (!luma || stride < width) {
            return false;
        }
        QImage image(width, height, QImage::Format_Grayscale8);
        for (int y = 0; y < height; ++y) {
            memcpy(image.scanLine(y), luma + y * stride, static_cast<size_t>(width));
        }
        *output = image;
        return true;
    }

    case QVideoFrame::Format_YUYV:
    case QVideoFrame::Format_UYVY: {
        const int stride = frame.bytesPerLine();
        const uchar *data = frame.bits();
        const int offset = pixelFormat == QVideoFrame::Format_YUYV ? 0 : 1;
        if (!data || stride < width * 2) {
            return false;
        }
        QImage image(width, height, QImage::Format_Grayscale8);
        for (int y = 0; y < height; ++y) {
            const uchar *source = data + y * stride;
            uchar *target = image.scanLine(y);
            for (int x = 0; x < width; ++x) {
                target[x] = source[x * 2 + offset];
            }
        }
        *output = image;
        return true;
    }

    case QVideoFrame::Format_Y8: {
        const int stride = frame.bytesPerLine();
        const uchar *data = frame.bits();
        if (!data || stride < width) {
            return false;
        }
        QImage image(width, height, QImage::Format_Grayscale8);
        for (int y = 0; y < height; ++y) {
            memcpy(image.scanLine(y), data + y * stride, static_cast<size_t>(width));
        }
        *output = image;
        return true;
    }

    default:
        break;
    }

    return false;
}

class BarcodeFilterRunnable : public QVideoFilterRunnable
{
public:
    explicit BarcodeFilterRunnable(BarcodeFilter *filter)
        : m_filter(filter)
        , m_firstFrame(true)
    {
        m_throttle.start();
    }

    QVideoFrame run(QVideoFrame *input, const QVideoSurfaceFormat &surfaceFormat,
                    RunFlags flags) override
    {
        Q_UNUSED(surfaceFormat)
        Q_UNUSED(flags)

        if (!input || !input->isValid() || !m_filter || !m_filter->isActive()) {
            return input ? *input : QVideoFrame();
        }
        if (!m_firstFrame && m_throttle.elapsed() < 300) {
            return *input;
        }
        m_firstFrame = false;
        m_throttle.restart();

        if (!input->map(QAbstractVideoBuffer::ReadOnly)) {
            return *input;
        }

        QImage luma;
        const bool converted = frameToLuma(*input, &luma);
        input->unmap();
        if (!converted || luma.isNull()) {
            return *input;
        }

        const int maxDimension = 1280;
        if (qMax(luma.width(), luma.height()) > maxDimension) {
            luma = luma.scaled(maxDimension, maxDimension, Qt::KeepAspectRatio,
                               Qt::FastTransformation);
        }

        const QList<BarcodeCodec::Decoded> results =
                BarcodeCodec::decodeLuma(luma.constBits(), luma.width(), luma.height(),
                                         luma.bytesPerLine(), 1);
        if (!results.isEmpty() && results.first().text != m_lastResult) {
            m_lastResult = results.first().text;
            QMetaObject::invokeMethod(m_filter, "setResultFromThread",
                                      Qt::QueuedConnection,
                                      Q_ARG(QString, results.first().text),
                                      Q_ARG(QString, results.first().format));
        }

        return *input;
    }

private:
    BarcodeFilter *m_filter;
    QElapsedTimer m_throttle;
    bool m_firstFrame;
    QString m_lastResult;
};

} // namespace

BarcodeFilter::BarcodeFilter(QObject *parent)
    : QAbstractVideoFilter(parent)
{
}

QVideoFilterRunnable *BarcodeFilter::createFilterRunnable()
{
    // Always install the runnable: the filter is created while the page is
    // still inactive, and run() checks isActive() on every frame. Returning
    // nullptr here would disable scanning for the whole page lifetime.
    return new BarcodeFilterRunnable(this);
}

QString BarcodeFilter::resultFormatName() const
{
    if (m_resultFormat == QLatin1String("AZTEC")) return QStringLiteral("Aztec");
    if (m_resultFormat == QLatin1String("CODABAR")) return QStringLiteral("Codabar");
    if (m_resultFormat == QLatin1String("CODE_39")) return QStringLiteral("Code 39");
    if (m_resultFormat == QLatin1String("CODE_93")) return QStringLiteral("Code 93");
    if (m_resultFormat == QLatin1String("CODE_128")) return QStringLiteral("Code 128");
    if (m_resultFormat == QLatin1String("DATA_MATRIX")) return QStringLiteral("Data Matrix");
    if (m_resultFormat == QLatin1String("EAN_8")) return QStringLiteral("EAN 8");
    if (m_resultFormat == QLatin1String("EAN_13")) return QStringLiteral("EAN 13");
    if (m_resultFormat == QLatin1String("ITF")) return QStringLiteral("ITF");
    if (m_resultFormat == QLatin1String("PDF_417")) return QStringLiteral("PDF 417");
    if (m_resultFormat == QLatin1String("QR_CODE")) return QStringLiteral("QR Code");
    if (m_resultFormat == QLatin1String("UPC_A")) return QStringLiteral("UPC A");
    if (m_resultFormat == QLatin1String("UPC_E")) return QStringLiteral("UPC E");
    return m_resultFormat;
}

void BarcodeFilter::clearResult()
{
    if (m_result.isEmpty() && m_resultFormat.isEmpty()) {
        return;
    }
    m_result.clear();
    m_resultFormat.clear();
    emit resultChanged();
}

void BarcodeFilter::setResultFromThread(const QString &text, const QString &format)
{
    if (m_result == text && m_resultFormat == format) {
        return;
    }
    m_result = text;
    m_resultFormat = format;
    emit resultChanged();
    emit barcodeDetected(text, format);
}
