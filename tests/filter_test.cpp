/*
 * BarcodeFilter tests with synthetic QVideoFrames.
 * Run on the device with a minimal/offscreen platform.
 */
#include "barcodefilter.h"
#include "barcodecodec.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QImage>
#include <QScopedPointer>
#include <QTextStream>
#include <QVideoFrame>
#include <QVideoSurfaceFormat>

#include <cstring>

static int failures = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            QTextStream(stderr) << "FAIL " << __LINE__ << " " #condition "\n"; \
            ++failures; \
        } \
    } while (0)

static QImage grayscale(const QString &format, const QString &value)
{
    QString error;
    const QImage image = BarcodeCodec::encode(value, format, &error);
    if (image.isNull()) {
        QTextStream(stderr) << "encode failed: " << error << "\n";
    }
    return image.convertToFormat(QImage::Format_Grayscale8);
}

static QVideoFrame packedFrame(const QImage &gray, QVideoFrame::PixelFormat format)
{
    const int w = gray.width();
    const int h = gray.height();
    const int stride = w * 2;
    QVideoFrame frame(w * h * 2, QSize(w, h), stride, format);
    if (!frame.map(QAbstractVideoBuffer::ReadWrite)) {
        return QVideoFrame();
    }
    for (int y = 0; y < h; ++y) {
        uchar *line = frame.bits() + y * stride;
        const uchar *src = gray.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            if (format == QVideoFrame::Format_YUYV) {
                line[x * 2] = src[x];
                line[x * 2 + 1] = 128;
            } else {
                line[x * 2] = 128;
                line[x * 2 + 1] = src[x];
            }
        }
    }
    frame.unmap();
    return frame;
}

static QVideoFrame planarFrame(const QImage &gray, QVideoFrame::PixelFormat format)
{
    const int w = gray.width();
    const int h = gray.height();
    QVideoFrame frame(w * h * 3 / 2, QSize(w, h), w, format);
    if (!frame.map(QAbstractVideoBuffer::ReadWrite)) {
        return QVideoFrame();
    }
    for (int y = 0; y < h; ++y) {
        memcpy(frame.bits(0) + y * frame.bytesPerLine(0), gray.constScanLine(y), w);
    }
    if (format == QVideoFrame::Format_NV12 || format == QVideoFrame::Format_NV21) {
        memset(frame.bits(1), 128, frame.bytesPerLine(1) * h / 2);
    } else if (frame.planeCount() >= 3) {
        memset(frame.bits(1), 128, frame.bytesPerLine(1) * h / 2);
        memset(frame.bits(2), 128, frame.bytesPerLine(2) * h / 2);
    }
    frame.unmap();
    return frame;
}

static bool runFilter(const QVideoFrame &frame, const QString &expected,
                      const QString &format, const char *label)
{
    BarcodeFilter filter;
    filter.setActive(true);
    QScopedPointer<QVideoFilterRunnable> runnable(filter.createFilterRunnable());
    QVideoSurfaceFormat surfaceFormat(frame.size(), frame.pixelFormat());
    for (int i = 0; i < 3 && filter.result().isEmpty(); ++i) {
        runnable->run(const_cast<QVideoFrame *>(&frame), surfaceFormat,
                      QVideoFilterRunnable::RunFlags());
        QCoreApplication::processEvents();
    }
    const bool ok = filter.result() == expected
            && (format.isEmpty() || filter.resultFormat() == format);
    QTextStream(stderr) << (ok ? "PASS " : "FAIL ") << label
                        << " result='" << filter.result()
                        << "' format=" << filter.resultFormat() << "\n";
    return ok;
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);

    const QImage qr = grayscale(QStringLiteral("QR_CODE"), QStringLiteral("CAMERA-TEST"));
    CHECK(!qr.isNull());

    // RGB32 through QVideoFrame's QImage constructor.
    {
        const QImage rgb = qr.convertToFormat(QImage::Format_Grayscale8);
        QVideoFrame frame(rgb.convertToFormat(QImage::Format_RGB32));
        CHECK(frame.isValid());
        CHECK(runFilter(frame, QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "RGB32"));
    }

    // BGRA32 raw buffer.
    {
        const QImage bgra = qr.convertToFormat(QImage::Format_ARGB32);
        QVideoFrame frame(bgra.size().width() * bgra.size().height() * 4,
                          bgra.size(), bgra.bytesPerLine(), QVideoFrame::Format_BGRA32);
        if (frame.map(QAbstractVideoBuffer::ReadWrite)) {
            for (int y = 0; y < bgra.height(); ++y) {
                memcpy(frame.bits() + y * frame.bytesPerLine(),
                       bgra.constScanLine(y), bgra.bytesPerLine());
            }
            frame.unmap();
            CHECK(runFilter(frame, QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "BGRA32"));
        } else {
            CHECK(false);
        }
    }

    CHECK(runFilter(planarFrame(qr, QVideoFrame::Format_YUV420P),
                    QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "YUV420P"));
    CHECK(runFilter(planarFrame(qr, QVideoFrame::Format_NV12),
                    QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "NV12"));
    CHECK(runFilter(planarFrame(qr, QVideoFrame::Format_NV21),
                    QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "NV21"));
    CHECK(runFilter(packedFrame(qr, QVideoFrame::Format_YUYV),
                    QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "YUYV"));
    CHECK(runFilter(packedFrame(qr, QVideoFrame::Format_UYVY),
                    QStringLiteral("CAMERA-TEST"), QStringLiteral("QR_CODE"), "UYVY"));

    // A 1D code through the packed path.
    {
        const QImage code128 = grayscale(QStringLiteral("CODE_128"), QStringLiteral("ABC-128"));
        CHECK(!code128.isNull());
        CHECK(runFilter(packedFrame(code128, QVideoFrame::Format_YUYV),
                        QStringLiteral("ABC-128"), QStringLiteral("CODE_128"), "YUYV CODE_128"));
    }

    // Inverted colours must be found by the filter.
    {
        QImage inverted = qr.convertToFormat(QImage::Format_RGB32);
        inverted.invertPixels();
        CHECK(runFilter(QVideoFrame(inverted), QStringLiteral("CAMERA-TEST"),
                        QStringLiteral("QR_CODE"), "inverted RGB32"));
    }

    QTextStream(stdout) << (failures == 0 ? "FILTER TESTS PASSED" : "FILTER TESTS FAILED") << "\n";
    return failures == 0 ? 0 : 1;
}
