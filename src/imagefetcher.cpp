/*
 * See imagefetcher.h.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "imagefetcher.h"

#include "carddatabase.h"

#include <QBuffer>
#include <QDebug>
#include <QImage>
#include <QImageReader>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>

namespace {

// Adds https:// when the user pasted a bare host name, and rejects anything
// that is not a plain web link (file://, data:, ...).
QUrl normalisedUrl(const QString &raw)
{
    QString text = raw.trimmed();
    if (text.isEmpty()) {
        return QUrl();
    }
    if (!text.contains(QLatin1String("://"))) {
        text.prepend(QStringLiteral("https://"));
    }
    const QUrl url(text, QUrl::TolerantMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return QUrl();
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        return QUrl();
    }
    return url;
}

} // namespace

ImageFetcher::ImageFetcher(CardDatabase *database, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_cardId(-1)
{
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this]() {
        if (m_reply) {
            m_abortReason = tr("The logo took too long to download");
            m_reply->abort();
        }
    });
}

bool ImageFetcher::busy() const
{
    return !m_reply.isNull();
}

QString ImageFetcher::iconUrl(int cardId) const
{
    return m_database ? m_database->iconUrl(cardId) : QString();
}

void ImageFetcher::fetchIcon(int cardId, const QString &rawUrl)
{
    cancel();

    if (!m_database) {
        return;
    }
    if (cardId <= 0) {
        fail(cardId, tr("The card must be saved before an image can be added"));
        return;
    }

    const QUrl url = normalisedUrl(rawUrl);
    if (!url.isValid()) {
        fail(cardId, tr("Enter a complete link, such as https://example.com/logo.png"));
        return;
    }

    m_cardId = cardId;
    m_url = url;
    m_data.clear();
    m_abortReason.clear();

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("harbour-catima"));
    request.setRawHeader("Accept", "image/png,image/jpeg,image/webp,image/gif,image/*");

    QNetworkReply *reply = m_manager.get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::readyRead, this, &ImageFetcher::readMore);
    connect(reply, &QNetworkReply::finished, this, &ImageFetcher::onFinished);
    m_timeout.start(TimeoutMs);
    emit busyChanged();
}

void ImageFetcher::readMore()
{
    if (!m_reply) {
        return;
    }
    m_data.append(m_reply->readAll());
    if (m_data.size() > MaxDownloadBytes) {
        m_abortReason = tr("The logo is larger than %1 MB")
                .arg(MaxDownloadBytes / (1024 * 1024));
        m_reply->abort();
    }
}

void ImageFetcher::onFinished()
{
    QNetworkReply *reply = m_reply;
    if (!reply) {
        return;
    }
    m_reply.clear();
    m_timeout.stop();
    emit busyChanged();

    const int cardId = m_cardId;
    const QByteArray data = m_data + reply->readAll();
    const QNetworkReply::NetworkError error = reply->error();
    const QString errorText = reply->errorString();
    const QString abortReason = m_abortReason;
    m_data.clear();
    m_abortReason.clear();
    reply->deleteLater();

    if (!abortReason.isEmpty()) {
        fail(cardId, abortReason);
        return;
    }
    if (error != QNetworkReply::NoError) {
        fail(cardId, tr("Could not download the logo: %1").arg(errorText));
        return;
    }
    if (data.isEmpty()) {
        fail(cardId, tr("The link returned an empty file"));
        return;
    }

    const QImage image = decode(data);
    if (image.isNull()) {
        fail(cardId, tr("The link does not point to a readable image"));
        return;
    }

    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        fail(cardId, tr("Could not prepare the logo"));
        return;
    }
    buffer.close();

    if (!m_database->setImageData(cardId, QStringLiteral("icon"), png)) {
        fail(cardId, tr("Could not store the logo: %1").arg(m_database->lastError()));
        return;
    }
    m_database->setIconUrl(cardId, m_url.toString());
    emit iconReady(cardId, m_database->imagePath(cardId, QStringLiteral("icon")));
}

void ImageFetcher::cancel()
{
    if (!m_reply) {
        return;
    }
    disconnect(m_reply, nullptr, this, nullptr);
    m_reply->abort();
    m_reply->deleteLater();
    m_reply.clear();
    m_timeout.stop();
    m_data.clear();
    m_abortReason.clear();
    emit busyChanged();
}

void ImageFetcher::fail(int cardId, const QString &message)
{
    qWarning() << "ImageFetcher:" << message;
    emit iconFailed(cardId, message);
}

// Decodes the downloaded bytes and produces the square PNG canvas that ends
// up on disk. The original aspect ratio is kept and transparent padding fills
// the remaining space, so logos are never cropped.
QImage ImageFetcher::decode(const QByteArray &data) const
{
    QBuffer buffer;
    buffer.setData(data);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return QImage();
    }

    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    if (!reader.canRead()) {
        return QImage();
    }

    // Ask the decoder to downscale while decoding: a 6000x4000 JPEG would
    // otherwise be allocated at full size only to be shrunk right after.
    const QSize sourceSize = reader.size();
    if (sourceSize.isValid()
            && (sourceSize.width() > ImageSize || sourceSize.height() > ImageSize)) {
        reader.setScaledSize(sourceSize.scaled(QSize(ImageSize, ImageSize),
                                               Qt::KeepAspectRatio));
    }

    QImage image = reader.read();
    if (image.isNull()) {
        qWarning() << "ImageFetcher: decode failed" << reader.errorString();
        return QImage();
    }

    const QImage scaled = image.scaled(ImageSize, ImageSize, Qt::KeepAspectRatio,
                                       Qt::SmoothTransformation);
    QImage canvas(ImageSize, ImageSize, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);

    QPainter painter(&canvas);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage((ImageSize - scaled.width()) / 2,
                      (ImageSize - scaled.height()) / 2, scaled);
    painter.end();

    return canvas;
}
