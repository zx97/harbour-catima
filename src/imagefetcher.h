/*
 * Downloads a card's logo from a web link.
 *
 * The picture is decoded, scaled down to a 256x256 square PNG and stored next
 * to the database as images/card_<id>_icon.png, exactly where Catima expects
 * a card's "icon" picture. The source link is kept in a small sidecar file so
 * the edit page can show and re-use it; nothing is added to the Catima
 * database schema, which must stay byte-compatible with Android.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_IMAGEFETCHER_H
#define HARBOUR_CATIMA_IMAGEFETCHER_H

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QUrl>

class CardDatabase;
class QImage;
class QNetworkReply;

class ImageFetcher : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    // Edge length of the stored square image, in pixels. Big enough for the
    // 2x assets of the list and of the card header, small enough to keep the
    // data directory light.
    static const int ImageSize = 256;
    // A logo has no reason to be heavier than this. Anything bigger is
    // refused before the whole body is buffered.
    static const int MaxDownloadBytes = 8 * 1024 * 1024;
    static const int TimeoutMs = 20000;

    explicit ImageFetcher(CardDatabase *database, QObject *parent = nullptr);

    Q_INVOKABLE bool busy() const;
    // Starts a download. The result is reported through iconReady or
    // iconFailed, which carry the card id so several pages can listen.
    Q_INVOKABLE void fetchIcon(int cardId, const QString &url);
    // Link currently associated with the card, empty when none.
    Q_INVOKABLE QString iconUrl(int cardId) const;

signals:
    void busyChanged();
    void iconReady(int cardId, const QString &path);
    void iconFailed(int cardId, const QString &message);

private slots:
    void readMore();
    void onFinished();

private:
    void cancel();
    void fail(int cardId, const QString &message);
    QImage decode(const QByteArray &data) const;

    CardDatabase *m_database;
    QNetworkAccessManager m_manager;
    QPointer<QNetworkReply> m_reply;
    QTimer m_timeout;
    QByteArray m_data;
    QUrl m_url;
    QString m_abortReason;
    int m_cardId;
};

#endif // HARBOUR_CATIMA_IMAGEFETCHER_H
