/*
 * Camera frame barcode filter (QAbstractVideoFilter).
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_BARCODEFILTER_H
#define HARBOUR_CATIMA_BARCODEFILTER_H

#include <QAbstractVideoFilter>

class BarcodeFilter : public QAbstractVideoFilter
{
    Q_OBJECT
    Q_PROPERTY(QString result READ result NOTIFY resultChanged)
    Q_PROPERTY(QString resultFormat READ resultFormat NOTIFY resultChanged)
    Q_PROPERTY(QString resultFormatName READ resultFormatName NOTIFY resultChanged)

public:
    explicit BarcodeFilter(QObject *parent = nullptr);

    QVideoFilterRunnable *createFilterRunnable() override;

    QString result() const { return m_result; }
    QString resultFormat() const { return m_resultFormat; }
    QString resultFormatName() const;

    Q_INVOKABLE void clearResult();

    // Called from the video thread through a queued invocation.
    Q_INVOKABLE void setResultFromThread(const QString &text, const QString &format);

signals:
    void resultChanged();
    void barcodeDetected(const QString &text, const QString &format);

private:
    QString m_result;
    QString m_resultFormat;
};

#endif // HARBOUR_CATIMA_BARCODEFILTER_H
