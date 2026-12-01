/*
 * Card model helpers.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "card.h"

#include <QDateTime>
#include <QStringList>
#include <QtMath>

namespace Catima {

QStringList barcodeFormats()
{
    return QStringList()
            << QStringLiteral("AZTEC")
            << QStringLiteral("CODE_39")
            << QStringLiteral("CODE_93")
            << QStringLiteral("CODE_128")
            << QStringLiteral("CODABAR")
            << QStringLiteral("DATA_MATRIX")
            << QStringLiteral("EAN_8")
            << QStringLiteral("EAN_13")
            << QStringLiteral("ITF")
            << QStringLiteral("PDF_417")
            << QStringLiteral("QR_CODE")
            << QStringLiteral("UPC_A")
            << QStringLiteral("UPC_E");
}

QString barcodePrettyName(const QString &format)
{
    static const QStringList pretty = QStringList()
            << QStringLiteral("Aztec")
            << QStringLiteral("Code 39")
            << QStringLiteral("Code 93")
            << QStringLiteral("Code 128")
            << QStringLiteral("Codabar")
            << QStringLiteral("Data Matrix")
            << QStringLiteral("EAN 8")
            << QStringLiteral("EAN 13")
            << QStringLiteral("ITF")
            << QStringLiteral("PDF 417")
            << QStringLiteral("QR Code")
            << QStringLiteral("UPC A")
            << QStringLiteral("UPC E");
    const int index = barcodeFormats().indexOf(format);
    return index >= 0 && index < pretty.size() ? pretty.at(index) : format;
}

bool isBarcodeFormat(const QString &format)
{
    return barcodeFormats().contains(format);
}

bool isSquareBarcode(const QString &format)
{
    return format == QLatin1String("AZTEC")
            || format == QLatin1String("MAXICODE")
            || format == QLatin1String("QR_CODE");
}

bool barcodeHasInternalPadding(const QString &format)
{
    return format == QLatin1String("PDF_417")
            || format == QLatin1String("QR_CODE");
}

int javaStringHash(const QString &value)
{
    // java.lang.String.hashCode(): s[0]*31^(n-1) + ... + s[n-1]
    // computed on UTF-16 code units, wrapping at 32 bits.
    quint32 hash = 0;
    for (int i = 0; i < value.size(); ++i) {
        hash = hash * 31u + static_cast<quint32>(value.at(i).unicode());
    }
    return static_cast<qint32>(hash);
}

QColor defaultHeaderColor(const QString &store)
{
    static const char *colors[] = {
        "#f16364", "#f58559", "#f9a43e", "#67bf74",
        "#59a2be", "#2093cd", "#ad62a7"
    };
    const int count = static_cast<int>(sizeof(colors) / sizeof(colors[0]));
    const qint64 hash = qAbs(static_cast<qint64>(javaStringHash(store)));
    return QColor(QString::fromLatin1(colors[hash % count]));
}

int colorIntFromColor(const QColor &color)
{
    if (!color.isValid()) {
        return 0;
    }
    // Android Color is 0xAARRGGBB as a signed 32-bit int.
    const quint32 argb = (static_cast<quint32>(color.alpha()) << 24)
            | (static_cast<quint32>(color.red()) << 16)
            | (static_cast<quint32>(color.green()) << 8)
            | static_cast<quint32>(color.blue());
    return static_cast<qint32>(argb);
}

QColor colorFromInt(int argb)
{
    const quint32 value = static_cast<quint32>(argb);
    return QColor(static_cast<int>((value >> 16) & 0xff),
                  static_cast<int>((value >> 8) & 0xff),
                  static_cast<int>(value & 0xff),
                  static_cast<int>((value >> 24) & 0xff));
}

bool isValidBalanceType(const QString &code)
{    // ISO 4217 codes are three uppercase letters. Catima accepts any
    // value Java's Currency understands; points are stored as empty.
    if (code.isEmpty()) {
        return true;
    }
    if (code.size() != 3) {
        return false;
    }
    for (int i = 0; i < code.size(); ++i) {
        const QChar c = code.at(i);
        if (c < QLatin1Char('A') || c > QLatin1Char('Z')) {
            return false;
        }
    }
    return true;
}

QString Card::headerColorHex() const
{
    const QColor color = hasHeaderColor
            ? colorFromInt(headerColor)
            : defaultHeaderColor(store);
    return color.name(QColor::HexRgb);
}

QVariantMap Card::toVariant() const
{
    QVariantMap map;
    map.insert(QStringLiteral("id"), id);
    map.insert(QStringLiteral("store"), store);
    map.insert(QStringLiteral("note"), note);
    map.insert(QStringLiteral("validFrom"), validFrom);
    map.insert(QStringLiteral("expiry"), expiry);
    map.insert(QStringLiteral("balance"), balance);
    map.insert(QStringLiteral("balanceType"), balanceType);
    map.insert(QStringLiteral("hasHeaderColor"), hasHeaderColor);
    map.insert(QStringLiteral("headerColor"), headerColor);
    map.insert(QStringLiteral("headerColorHex"), headerColorHex());
    map.insert(QStringLiteral("cardId"), cardId);
    map.insert(QStringLiteral("barcodeId"), barcodeId);
    map.insert(QStringLiteral("barcodeType"), barcodeType);
    map.insert(QStringLiteral("barcodeTypeName"), barcodeType.isEmpty()
               ? QString() : barcodePrettyName(barcodeType));
    map.insert(QStringLiteral("barcodeEncoding"), barcodeEncoding);
    map.insert(QStringLiteral("barcodeValue"), barcodeValue());
    map.insert(QStringLiteral("starStatus"), starStatus);
    map.insert(QStringLiteral("lastUsed"), lastUsed);
    map.insert(QStringLiteral("zoomLevel"), zoomLevel);
    map.insert(QStringLiteral("zoomLevelWidth"), zoomLevelWidth);
    map.insert(QStringLiteral("archiveStatus"), archiveStatus);
    map.insert(QStringLiteral("hasValidFrom"), validFrom > 0);
    map.insert(QStringLiteral("hasExpiry"), expiry > 0);
    map.insert(QStringLiteral("expired"), expiry > 0
               && expiry < QDateTime::currentMSecsSinceEpoch());
    return map;
}

Card Card::fromVariant(const QVariantMap &map)
{
    Card card;
    card.id = map.value(QStringLiteral("id"), -1).toInt();
    card.store = map.value(QStringLiteral("store")).toString();
    card.note = map.value(QStringLiteral("note")).toString();
    card.validFrom = map.value(QStringLiteral("validFrom")).toLongLong();
    card.expiry = map.value(QStringLiteral("expiry")).toLongLong();
    card.balance = map.value(QStringLiteral("balance"), QStringLiteral("0")).toString();
    if (card.balance.isEmpty()) {
        card.balance = QStringLiteral("0");
    }
    card.balanceType = map.value(QStringLiteral("balanceType")).toString();
    card.hasHeaderColor = map.value(QStringLiteral("hasHeaderColor")).toBool();
    card.headerColor = map.value(QStringLiteral("headerColor")).toInt();
    card.cardId = map.value(QStringLiteral("cardId")).toString();
    card.barcodeId = map.value(QStringLiteral("barcodeId")).toString();
    card.barcodeType = map.value(QStringLiteral("barcodeType")).toString();
    card.barcodeEncoding = map.value(QStringLiteral("barcodeEncoding"),
                                    QStringLiteral("ISO-8859-1")).toString();
    if (card.barcodeEncoding.isEmpty()) {
        card.barcodeEncoding = QStringLiteral("ISO-8859-1");
    }
    card.starStatus = map.value(QStringLiteral("starStatus")).toInt() == 1 ? 1 : 0;
    card.lastUsed = map.value(QStringLiteral("lastUsed")).toLongLong();
    if (card.lastUsed <= 0) {
        card.lastUsed = QDateTime::currentMSecsSinceEpoch();
    }
    card.zoomLevel = map.value(QStringLiteral("zoomLevel"), 100).toInt();
    card.zoomLevelWidth = map.value(QStringLiteral("zoomLevelWidth"), 100).toInt();
    card.archiveStatus = map.value(QStringLiteral("archiveStatus")).toInt() == 1 ? 1 : 0;
    return card;
}

bool Card::sameContentAs(const Card &other) const
{
    return store == other.store
            && note == other.note
            && validFrom == other.validFrom
            && expiry == other.expiry
            && balance == other.balance
            && balanceType == other.balanceType
            && hasHeaderColor == other.hasHeaderColor
            && headerColor == other.headerColor
            && cardId == other.cardId
            && barcodeId == other.barcodeId
            && barcodeType == other.barcodeType
            && barcodeEncoding == other.barcodeEncoding
            && starStatus == other.starStatus
            && lastUsed == other.lastUsed
            && archiveStatus == other.archiveStatus;
}

} // namespace Catima
