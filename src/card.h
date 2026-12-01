/*
 * Card data model for harbour-catima.
 *
 * The field names and semantics follow Catima (Android) so that a
 * Catima database can be opened directly and the CSV v2 export is
 * byte-compatible in meaning.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_CARD_H
#define HARBOUR_CATIMA_CARD_H

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace Catima {

// All barcode formats supported by Catima, in the same order.
QStringList barcodeFormats();
QString barcodePrettyName(const QString &format);
bool isBarcodeFormat(const QString &format);
bool isSquareBarcode(const QString &format);
bool barcodeHasInternalPadding(const QString &format);

// Android's java.lang.String.hashCode(), used by Catima to pick the
// fallback card colour from the store name.
int javaStringHash(const QString &value);

// Default colour for a store without an explicit header colour.
QColor defaultHeaderColor(const QString &store);

// Catima stores Android ARGB colour ints (signed 32 bit). These helpers
// convert between that representation and QColor.
int colorIntFromColor(const QColor &color);
QColor colorFromInt(int argb);
bool isValidBalanceType(const QString &code);

struct Card
{
    int id = -1;
    QString store;
    QString note;
    qint64 validFrom = 0;          // milliseconds since epoch, 0 = unset
    qint64 expiry = 0;             // milliseconds since epoch, 0 = unset
    QString balance = QStringLiteral("0");
    QString balanceType;           // ISO 4217, empty = points
    bool hasHeaderColor = false;
    int headerColor = 0;
    QString cardId;
    QString barcodeId;             // empty = use cardId
    QString barcodeType;           // empty = no barcode
    QString barcodeEncoding = QStringLiteral("ISO-8859-1");
    int starStatus = 0;
    qint64 lastUsed = 0;
    int zoomLevel = 100;
    int zoomLevelWidth = 100;
    int archiveStatus = 0;

    QString barcodeValue() const { return barcodeId.isEmpty() ? cardId : barcodeId; }

    // "#rrggbb" of the effective header colour (explicit or derived).
    QString headerColorHex() const;

    // QML representation. Adds display helpers that are not persisted.
    QVariantMap toVariant() const;
    static Card fromVariant(const QVariantMap &map);

    // Fields that Catima's duplicate detection compares.
    bool sameContentAs(const Card &other) const;
};

} // namespace Catima

#endif // HARBOUR_CATIMA_CARD_H
