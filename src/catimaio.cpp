/*
 * Catima interoperability.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "catimaio.h"

#include "carddatabase.h"
#include "ziparchive.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QUrl>
#include <QVariant>

namespace {

QString csvEscape(const QString &value)
{
    if (!value.contains(QLatin1Char('"')) && !value.contains(QLatin1Char(','))
            && !value.contains(QLatin1Char('\n')) && !value.contains(QLatin1Char('\r'))) {
        return value;
    }
    QString escaped = value;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QStringLiteral("\"") + escaped + QStringLiteral("\"");
}

QLatin1String csvLineEnd()
{
    return QLatin1String("\r\n");
}

QList<QStringList> parseCsv(const QString &text, QString *error)
{
    QList<QStringList> records;
    QStringList fields;
    QString field;
    bool inQuotes = false;
    bool anyData = false;

    QString content = text;
    if (content.startsWith(QChar(0xfeff))) {
        content.remove(0, 1);
    }

    for (int i = 0; i < content.size(); ++i) {
        const QChar c = content.at(i);
        if (inQuotes) {
            if (c == QLatin1Char('"')) {
                if (i + 1 < content.size() && content.at(i + 1) == QLatin1Char('"')) {
                    field += QLatin1Char('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field += c;
            }
        } else if (c == QLatin1Char('"')) {
            inQuotes = true;
            anyData = true;
        } else if (c == QLatin1Char(',')) {
            fields << field;
            field.clear();
            anyData = true;
        } else if (c == QLatin1Char('\r') || c == QLatin1Char('\n')) {
            if (c == QLatin1Char('\r') && i + 1 < content.size()
                    && content.at(i + 1) == QLatin1Char('\n')) {
                ++i;
            }
            fields << field;
            field.clear();
            if (!(fields.size() == 1 && fields.first().isEmpty())) {
                records << fields;
            }
            fields.clear();
            anyData = false;
        } else {
            field += c;
            anyData = true;
        }
    }

    if (!field.isEmpty() || !fields.isEmpty()) {
        fields << field;
        if (!(fields.size() == 1 && fields.first().isEmpty())) {
            records << fields;
        }
        anyData = true;
    }

    if (inQuotes && error) {
        *error = QStringLiteral("Unterminated quoted field in CSV");
    }
    Q_UNUSED(anyData);
    return records;
}

QString percentDecode(const QString &value)
{
    return QUrl::fromPercentEncoding(value.toUtf8());
}

QString formDecode(QString value)
{
    value.replace(QLatin1Char('+'), QLatin1Char(' '));
    return percentDecode(value);
}

bool isShareUrl(const QUrl &url)
{
    const QString host = url.host().toLower();
    QString path = url.path();
    while (path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }

    const bool knownHost = host == QLatin1String("catima.app")
            || host == QLatin1String("thelastproject.github.io")
            || host == QLatin1String("brarcher.github.io");
    if (!knownHost) {
        return false;
    }

    return path == QLatin1String("/share")
            || path == QLatin1String("/Catima/share")
            || path == QLatin1String("/loyalty-card-locker/share");
}

QString valueFor(const QHash<QString, QString> &values, const char *key,
                 const QString &fallback = QString())
{
    return values.value(QString::fromLatin1(key), fallback);
}

qint64 longValue(const QHash<QString, QString> &values, const char *key)
{
    bool ok = false;
    const qint64 value = valueFor(values, key).toLongLong(&ok);
    return ok ? value : 0;
}

QVariant recordValue(const QSqlRecord &record, const QString &name,
                     const QVariant &fallback = QVariant())
{
    const int index = record.indexOf(name);
    return index >= 0 ? record.value(index) : fallback;
}

} // namespace

CatimaIO::CatimaIO(CardDatabase *database, QObject *parent)
    : QObject(parent)
    , m_db(database)
{
}

void CatimaIO::setError(const QString &errorValue)
{
    m_lastError = errorValue;
    emit lastErrorChanged();
}

void CatimaIO::setMessage(const QString &message)
{
    m_lastMessage = message;
    emit lastMessageChanged();
}

void CatimaIO::setPasswordRequired(bool required)
{
    if (m_passwordRequired == required) {
        return;
    }
    m_passwordRequired = required;
    emit passwordRequiredChanged();
}

bool CatimaIO::importFile(const QString &path)
{
    return importFileWithPassword(path, QString());
}

bool CatimaIO::importFileWithPassword(const QString &path, const QString &password)
{
    m_lastError.clear();
    m_lastMessage.clear();
    setPasswordRequired(false);

    QFileInfo info(path);
    qWarning() << "CatimaIO: importFile" << path
               << "exists" << info.exists()
               << "file" << info.isFile()
               << "readable" << info.isReadable()
               << "size" << info.size();
    if (!info.exists() || !info.isFile()) {
        setError(QStringLiteral("File not found: %1").arg(path));
        emit importFinished(false, m_lastError);
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("Cannot read %1").arg(path));
        emit importFinished(false, m_lastError);
        return false;
    }
    const QByteArray magic = file.peek(16);
    file.close();

    bool success = false;
    if (magic.startsWith("PK\x03\x04")) {
        success = importArchive(path, password);
    } else if (magic.startsWith("SQLite format 3")) {
        success = importDatabase(path);
    } else {
        success = importCsvText(path);
    }

    qWarning() << "CatimaIO: import" << (success ? "ok" : "failed")
               << (success ? m_lastMessage : m_lastError);
    emit importFinished(success, success ? m_lastMessage : m_lastError);
    return success;
}

bool CatimaIO::importArchive(const QString &path, const QString &password)
{
    QMap<QString, QByteArray> entries;
    QString error;
    if (!Catima::ZipArchive::read(path, &entries, &error, password)) {
        setPasswordRequired(error.contains(QStringLiteral("password"),
                                          Qt::CaseInsensitive));
        setError(error);
        return false;
    }

    if (!entries.contains(QStringLiteral("catima.csv"))) {
        setError(QStringLiteral("No catima.csv in archive"));
        return false;
    }

    QList<Catima::Card> cards;
    QStringList groups;
    QList<QPair<int, QString> > links;
    if (!importCsvContent(entries.value(QStringLiteral("catima.csv")), &cards,
                          &groups, &links, &error)) {
        setError(error);
        return false;
    }

    QHash<int, int> idMap;
    if (!m_db->mergeImport(cards, groups, links, &idMap, &error)) {
        setError(error);
        return false;
    }

    const QRegularExpression imagePattern(
            QStringLiteral("^card_(\\d+)_(front|back|icon)\\.png$"));
    for (QMap<QString, QByteArray>::const_iterator it = entries.constBegin();
         it != entries.constEnd(); ++it) {
        const QRegularExpressionMatch match = imagePattern.match(it.key());
        if (!match.hasMatch()) {
            continue;
        }
        const int sourceId = match.captured(1).toInt();
        if (!idMap.contains(sourceId)) {
            continue;
        }
        m_db->setImageData(idMap.value(sourceId), match.captured(2), it.value());
    }

    setMessage(QStringLiteral("Imported %1 cards").arg(cards.size()));
    return true;
}

bool CatimaIO::importCsvText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("Cannot read %1").arg(path));
        return false;
    }
    const QByteArray content = file.readAll();
    file.close();

    QList<Catima::Card> cards;
    QStringList groups;
    QList<QPair<int, QString> > links;
    QString error;
    if (!importCsvContent(content, &cards, &groups, &links, &error)) {
        setError(error);
        return false;
    }

    if (!m_db->mergeImport(cards, groups, links, nullptr, &error)) {
        setError(error);
        return false;
    }

    setMessage(QStringLiteral("Imported %1 cards").arg(cards.size()));
    return true;
}

bool CatimaIO::importCsvContent(const QByteArray &content,
                                QList<Catima::Card> *cards,
                                QStringList *groups,
                                QList<QPair<int, QString> > *links,
                                QString *error) const
{
    const QList<QStringList> records = parseCsv(QString::fromUtf8(content), error);
    if (error && !error->isEmpty()) {
        return false;
    }
    if (records.isEmpty()) {
        *error = QStringLiteral("Empty CSV");
        return false;
    }

    int version = 1;
    int start = 0;
    if (records.first().size() == 1) {
        bool ok = false;
        const int candidate = records.first().first().toInt(&ok);
        if (ok && candidate >= 1 && candidate <= 100) {
            version = candidate;
            start = 1;
        }
    }

    if (version == 1) {
        // The first record is the cards header.
        if (start >= records.size()) {
            *error = QStringLiteral("Missing CSV header");
            return false;
        }
        const QStringList header = records.at(start);
        for (int i = start + 1; i < records.size(); ++i) {
            QHash<QString, QString> row;
            for (int j = 0; j < header.size() && j < records.at(i).size(); ++j) {
                row.insert(header.at(j), records.at(i).at(j));
            }
            Catima::Card card;
            card.store = row.value(QStringLiteral("store"));
            if (card.store.trimmed().isEmpty()) {
                continue;
            }
            card.id = row.value(QStringLiteral("_id"), QStringLiteral("-1")).toInt();
            card.note = row.value(QStringLiteral("note"));
            card.validFrom = row.value(QStringLiteral("validfrom")).toLongLong();
            card.expiry = row.value(QStringLiteral("expiry")).toLongLong();
            card.balance = row.value(QStringLiteral("balance"), QStringLiteral("0"));
            card.balanceType = row.value(QStringLiteral("balancetype"));
            card.cardId = row.value(QStringLiteral("cardid"));
            card.barcodeId = row.value(QStringLiteral("barcodeid"));
            card.barcodeType = row.value(QStringLiteral("barcodetype"));
            card.barcodeEncoding = row.value(QStringLiteral("barcodeencoding"),
                                             QStringLiteral("ISO-8859-1"));
            if (card.barcodeEncoding.isEmpty()) {
                card.barcodeEncoding = QStringLiteral("ISO-8859-1");
            }
            const QString color = row.value(QStringLiteral("headercolor"));
            if (!color.isEmpty()) {
                bool ok = false;
                card.headerColor = color.toInt(&ok);
                card.hasHeaderColor = ok;
            }
            card.starStatus = row.value(QStringLiteral("starstatus")).toInt() == 1 ? 1 : 0;
            card.lastUsed = row.value(QStringLiteral("lastused")).toLongLong();
            card.archiveStatus = row.value(QStringLiteral("archive")).toInt() == 1 ? 1 : 0;
            if (!Catima::isBarcodeFormat(card.barcodeType)) {
                card.barcodeType.clear();
            }
            cards->append(card);
        }
        return true;
    }

    enum Section { None, GroupsSection, CardsSection, LinksSection };
    Section section = None;
    QHash<QString, int> cardColumns;

    for (int i = start; i < records.size(); ++i) {
        const QStringList record = records.at(i);
        if (record.isEmpty()) {
            continue;
        }

        if (record.first() == QLatin1String("_id") && record.size() == 1) {
            section = GroupsSection;
            continue;
        }
        if (record.first() == QLatin1String("_id") && record.size() > 1) {
            section = CardsSection;
            cardColumns.clear();
            for (int j = 0; j < record.size(); ++j) {
                cardColumns.insert(record.at(j), j);
            }
            continue;
        }
        if (record.first() == QLatin1String("cardId")
                && record.size() > 1 && record.at(1) == QLatin1String("groupId")) {
            section = LinksSection;
            continue;
        }

        if (section == GroupsSection) {
            if (!record.first().isEmpty()) {
                groups->append(record.first());
            }
            continue;
        }

        if (section == CardsSection) {
            const QString store = record.value(cardColumns.value(QStringLiteral("store"), -1));
            if (store.trimmed().isEmpty()) {
                continue;
            }
            Catima::Card card;
            card.store = store;
            card.id = record.value(cardColumns.value(QStringLiteral("_id"), -1),
                                   QStringLiteral("-1")).toInt();
            card.note = record.value(cardColumns.value(QStringLiteral("note"), -1));
            card.validFrom = record.value(cardColumns.value(QStringLiteral("validfrom"), -1))
                    .toLongLong();
            card.expiry = record.value(cardColumns.value(QStringLiteral("expiry"), -1))
                    .toLongLong();
            card.balance = record.value(cardColumns.value(QStringLiteral("balance"), -1),
                                        QStringLiteral("0"));
            card.balanceType = record.value(cardColumns.value(QStringLiteral("balancetype"), -1));
            card.cardId = record.value(cardColumns.value(QStringLiteral("cardid"), -1));
            card.barcodeId = record.value(cardColumns.value(QStringLiteral("barcodeid"), -1));
            card.barcodeType = record.value(cardColumns.value(QStringLiteral("barcodetype"), -1));
            card.barcodeEncoding = record.value(
                        cardColumns.value(QStringLiteral("barcodeencoding"), -1),
                        QStringLiteral("ISO-8859-1"));
            if (card.barcodeEncoding.isEmpty()) {
                card.barcodeEncoding = QStringLiteral("ISO-8859-1");
            }
            const QString color = record.value(cardColumns.value(QStringLiteral("headercolor"), -1));
            if (!color.isEmpty()) {
                bool ok = false;
                card.headerColor = color.toInt(&ok);
                card.hasHeaderColor = ok;
            }
            card.starStatus = record.value(cardColumns.value(QStringLiteral("starstatus"), -1))
                    .toInt() == 1 ? 1 : 0;
            card.lastUsed = record.value(cardColumns.value(QStringLiteral("lastused"), -1))
                    .toLongLong();
            card.archiveStatus = record.value(cardColumns.value(QStringLiteral("archive"), -1))
                    .toInt() == 1 ? 1 : 0;
            if (!Catima::isBarcodeFormat(card.barcodeType)) {
                card.barcodeType.clear();
            }
            cards->append(card);
            continue;
        }

        if (section == LinksSection) {
            bool ok = false;
            const int cardId = record.value(0).toInt(&ok);
            const QString groupId = record.value(1);
            if (ok && !groupId.isEmpty()) {
                links->append(qMakePair(cardId, groupId));
            }
        }
    }

    return true;
}

bool CatimaIO::importDatabase(const QString &path)
{
    const QString connectionName = QStringLiteral("catima-import-%1")
            .arg(reinterpret_cast<quintptr>(this));

    QList<Catima::Card> cards;
    QStringList groups;
    QList<QPair<int, QString> > links;
    QString dbError;
    bool readOk = false;

    {
        QSqlDatabase source = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                        connectionName);
        source.setDatabaseName(path);
        source.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!source.open()) {
            dbError = source.lastError().text();
        } else {
            {
                QSqlQuery cardQuery(source);
                if (!cardQuery.exec(QStringLiteral("SELECT * FROM cards"))) {
                    dbError = cardQuery.lastError().text();
                } else {
                    while (cardQuery.next()) {
                        const QSqlRecord record = cardQuery.record();
                        Catima::Card card;
                        card.id = record.value(QStringLiteral("_id")).toInt();
                        card.store = record.value(QStringLiteral("store")).toString();
                        card.note = record.value(QStringLiteral("note")).toString();
                        card.validFrom = record.value(QStringLiteral("validfrom")).toLongLong();
                        card.expiry = record.value(QStringLiteral("expiry")).toLongLong();
                        card.balance = recordValue(record, QStringLiteral("balance"),
                                                   QStringLiteral("0")).toString();
                        card.balanceType = recordValue(record,
                                                       QStringLiteral("balancetype")).toString();
                        card.hasHeaderColor = record.indexOf(QStringLiteral("headercolor")) >= 0
                                && !record.value(QStringLiteral("headercolor")).isNull();
                        card.headerColor = recordValue(record,
                                                       QStringLiteral("headercolor")).toInt();
                        card.cardId = record.value(QStringLiteral("cardid")).toString();
                        card.barcodeId = recordValue(record,
                                                     QStringLiteral("barcodeid")).toString();
                        card.barcodeType = recordValue(record,
                                                       QStringLiteral("barcodetype")).toString();
                        card.barcodeEncoding = recordValue(
                                    record, QStringLiteral("barcodeencoding"),
                                    QStringLiteral("ISO-8859-1")).toString();
                        if (card.barcodeEncoding.isEmpty()) {
                            card.barcodeEncoding = QStringLiteral("ISO-8859-1");
                        }
                        card.starStatus = recordValue(record,
                                                      QStringLiteral("starstatus")).toInt() == 1 ? 1 : 0;
                        card.lastUsed = recordValue(record,
                                                    QStringLiteral("lastused")).toLongLong();
                        card.zoomLevel = recordValue(record, QStringLiteral("zoomlevel"), 100).toInt();
                        card.zoomLevelWidth = recordValue(record,
                                                          QStringLiteral("zoomlevelwidth"), 100).toInt();
                        card.archiveStatus = recordValue(record,
                                                         QStringLiteral("archive")).toInt() == 1 ? 1 : 0;
                        if (!Catima::isBarcodeFormat(card.barcodeType)) {
                            card.barcodeType.clear();
                        }
                        cards.append(card);
                    }
                    readOk = true;
                }
            }

            if (readOk) {
                QSqlQuery groupQuery(source);
                if (groupQuery.exec(QStringLiteral(
                        "SELECT _id FROM groups ORDER BY orderId ASC"))) {
                    while (groupQuery.next()) {
                        groups << groupQuery.value(0).toString();
                    }
                }
            }

            if (readOk) {
                QSqlQuery linkQuery(source);
                if (linkQuery.exec(QStringLiteral(
                        "SELECT cardId, groupId FROM cardsGroups"))) {
                    while (linkQuery.next()) {
                        links << qMakePair(linkQuery.value(0).toInt(),
                                           linkQuery.value(1).toString());
                    }
                }
            }

            source.close();
        }
    }
    QSqlDatabase::removeDatabase(connectionName);

    if (!readOk) {
        setError(dbError.isEmpty()
                 ? QStringLiteral("Not a Catima database")
                 : QStringLiteral("Cannot read Catima database: %1").arg(dbError));
        return false;
    }

    QHash<int, int> idMap;
    QString error;
    if (!m_db->mergeImport(cards, groups, links, &idMap, &error)) {
        setError(error);
        return false;
    }

    // Card images are normally next to the database when the whole Catima
    // data directory has been copied over. On Android the database lives in
    // databases/ and the pictures in files/, hence the second candidate.
    const QFileInfo databaseInfo(path);
    QStringList imageDirectories;
    imageDirectories << databaseInfo.absolutePath();
    imageDirectories << QDir(databaseInfo.absolutePath())
                        .filePath(QStringLiteral("../files"));

    const QRegularExpression imagePattern(
            QStringLiteral("^card_(\\d+)_(front|back|icon)\\.png$"));
    for (int d = 0; d < imageDirectories.size(); ++d) {
        const QDir imageDir(imageDirectories.at(d));
        const QStringList imageFiles = imageDir.entryList(
                QStringList() << QStringLiteral("card_*_*.png"), QDir::Files);
        for (int i = 0; i < imageFiles.size(); ++i) {
            const QRegularExpressionMatch match = imagePattern.match(imageFiles.at(i));
            if (!match.hasMatch()) {
                continue;
            }
            const int sourceId = match.captured(1).toInt();
            if (!idMap.contains(sourceId)) {
                continue;
            }
            const int targetId = idMap.value(sourceId);
            QFile imageFile(imageDir.filePath(imageFiles.at(i)));
            if (imageFile.open(QIODevice::ReadOnly)) {
                // Many cards are imported at once: do not refresh the UI once
                // per picture, mergeImport() already notified the views.
                m_db->setImageData(targetId, match.captured(2), imageFile.readAll(), false);
                imageFile.close();
            }
        }
    }

    setMessage(QStringLiteral("Imported %1 cards").arg(cards.size()));
    return true;
}

QByteArray CatimaIO::buildCsv() const
{
    QString output;
    output.reserve(4096);

    output += QStringLiteral("2") + csvLineEnd() + csvLineEnd();

    output += QStringLiteral("_id") + csvLineEnd();
    const QStringList groupIds = m_db->allGroupIds();
    for (int i = 0; i < groupIds.size(); ++i) {
        output += csvEscape(groupIds.at(i)) + csvLineEnd();
    }

    output += csvLineEnd();
    output += QStringLiteral("_id,store,note,validfrom,expiry,balance,balancetype,"
                             "cardid,barcodeid,barcodetype,barcodeencoding,headercolor,"
                             "starstatus,lastused,archive") + csvLineEnd();

    const QList<Catima::Card> cards = m_db->allCards();
    for (int i = 0; i < cards.size(); ++i) {
        const Catima::Card &card = cards.at(i);
        QStringList fields;
        fields << QString::number(card.id);
        fields << card.store;
        fields << card.note;
        fields << (card.validFrom > 0 ? QString::number(card.validFrom) : QString());
        fields << (card.expiry > 0 ? QString::number(card.expiry) : QString());
        fields << card.balance;
        fields << card.balanceType;
        fields << card.cardId;
        fields << card.barcodeId;
        fields << card.barcodeType;
        fields << card.barcodeEncoding;
        fields << (card.hasHeaderColor ? QString::number(card.headerColor) : QString());
        fields << QString::number(card.starStatus);
        fields << QString::number(card.lastUsed);
        fields << QString::number(card.archiveStatus);

        QStringList escaped;
        for (int j = 0; j < fields.size(); ++j) {
            escaped << csvEscape(fields.at(j));
        }
        output += escaped.join(QStringLiteral(",")) + csvLineEnd();
    }

    output += csvLineEnd();
    output += QStringLiteral("cardId,groupId") + csvLineEnd();
    const QList<QPair<int, QString> > links = m_db->allCardGroupLinks();
    for (int i = 0; i < links.size(); ++i) {
        output += QString::number(links.at(i).first) + QStringLiteral(",")
                + csvEscape(links.at(i).second) + csvLineEnd();
    }

    return output.toUtf8();
}

bool CatimaIO::exportArchive(const QString &path)
{
    m_lastError.clear();
    m_lastMessage.clear();

    QMap<QString, QByteArray> entries;
    entries.insert(QStringLiteral("catima.csv"), buildCsv());

    const QList<Catima::Card> cards = m_db->allCards();
    const char *sides[] = { "front", "back", "icon" };
    for (int i = 0; i < cards.size(); ++i) {
        for (int j = 0; j < 3; ++j) {
            const QString source = m_db->imagePath(cards.at(i).id, QString::fromLatin1(sides[j]));
            if (source.isEmpty()) {
                continue;
            }
            QFile file(source);
            if (file.open(QIODevice::ReadOnly)) {
                entries.insert(QStringLiteral("card_%1_%2.png")
                               .arg(cards.at(i).id).arg(QString::fromLatin1(sides[j])),
                               file.readAll());
                file.close();
            }
        }
    }

    QString error;
    if (!Catima::ZipArchive::write(path, entries, &error)) {
        setError(error);
        emit exportFinished(false, error);
        return false;
    }

    setMessage(QStringLiteral("Exported %1 cards").arg(cards.size()));
    emit exportFinished(true, m_lastMessage);
    return true;
}

QVariantMap CatimaIO::parseShareUrl(const QString &text)
{
    m_lastError.clear();

    QString candidate = text.trimmed();
    const QRegularExpression urlPattern(QStringLiteral("https?://\\S+"));
    const QRegularExpressionMatch match = urlPattern.match(candidate);
    if (match.hasMatch()) {
        candidate = match.captured(0);
    }

    const QUrl url(candidate);
    if (!url.isValid() || !isShareUrl(url)) {
        setError(QStringLiteral("Not a Catima sharing URL"));
        return QVariantMap();
    }

    QHash<QString, QString> values;

    // Legacy form: https://catima.app/share?store=...
    const QString query = percentDecode(QString::fromUtf8(url.query(QUrl::FullyEncoded).toUtf8()));
    const QStringList queryParts = query.split(QLatin1Char('&'));
    for (int i = 0; i < queryParts.size(); ++i) {
        const int equal = queryParts.at(i).indexOf(QLatin1Char('='));
        if (equal <= 0) {
            continue;
        }
        values.insert(queryParts.at(i).left(equal),
                      formDecode(queryParts.at(i).mid(equal + 1)));
    }

    // Current form: the fragment is encoded twice.
    const QString fragment = percentDecode(QString::fromUtf8(url.fragment(QUrl::FullyEncoded).toUtf8()));
    const QStringList fragmentParts = fragment.split(QLatin1Char('&'));
    for (int i = 0; i < fragmentParts.size(); ++i) {
        const int equal = fragmentParts.at(i).indexOf(QLatin1Char('='));
        if (equal <= 0) {
            continue;
        }
        values.insert(fragmentParts.at(i).left(equal),
                      formDecode(fragmentParts.at(i).mid(equal + 1)));
    }

    const QString store = valueFor(values, "store");
    const QString cardId = valueFor(values, "cardid");
    if (store.isEmpty() || cardId.isEmpty()) {
        setError(QStringLiteral("Sharing URL has no store or card ID"));
        return QVariantMap();
    }

    Catima::Card card;
    card.store = store;
    card.note = valueFor(values, "note");
    card.cardId = cardId;
    card.barcodeId = valueFor(values, "barcodeid");
    card.barcodeType = valueFor(values, "barcodetype");
    if (!Catima::isBarcodeFormat(card.barcodeType)) {
        card.barcodeType.clear();
    }
    card.barcodeEncoding = valueFor(values, "barcodeencoding", QStringLiteral("ISO-8859-1"));
    if (card.barcodeEncoding.isEmpty()) {
        card.barcodeEncoding = QStringLiteral("ISO-8859-1");
    }
    card.balance = valueFor(values, "balance", QStringLiteral("0"));
    if (card.balance.isEmpty()) {
        card.balance = QStringLiteral("0");
    }
    card.balanceType = valueFor(values, "balancetype");
    card.validFrom = longValue(values, "validfrom");
    card.expiry = longValue(values, "expiry");
    const QString color = valueFor(values, "headercolor");
    if (!color.isEmpty()) {
        bool ok = false;
        card.headerColor = color.toInt(&ok);
        card.hasHeaderColor = ok;
    }
    card.lastUsed = QDateTime::currentMSecsSinceEpoch();
    return card.toVariant();
}

int CatimaIO::importShareUrl(const QString &text)
{
    const QVariantMap card = parseShareUrl(text);
    if (card.isEmpty()) {
        return 0;
    }
    const int id = m_db->saveCard(card);
    if (id > 0) {
        setMessage(QStringLiteral("Card imported"));
    } else {
        setError(QStringLiteral("Could not save the shared card"));
    }
    return id;
}

QString CatimaIO::shareUrl(int cardId)
{
    const QVariantMap value = m_db->card(cardId);
    if (value.isEmpty()) {
        return QString();
    }
    const Catima::Card card = Catima::Card::fromVariant(value);

    QStringList parts;
    const auto append = [&parts](const QString &key, const QString &value) {
        parts << key + QStringLiteral("=")
                 + QString::fromUtf8(QUrl::toPercentEncoding(value));
    };

    append(QStringLiteral("store"), card.store);
    append(QStringLiteral("note"), card.note);
    append(QStringLiteral("balance"), card.balance);
    if (!card.balanceType.isEmpty()) {
        append(QStringLiteral("balancetype"), card.balanceType);
    }
    if (card.validFrom > 0) {
        append(QStringLiteral("validfrom"), QString::number(card.validFrom));
    }
    if (card.expiry > 0) {
        append(QStringLiteral("expiry"), QString::number(card.expiry));
    }
    append(QStringLiteral("cardid"), card.cardId);
    if (!card.barcodeId.isEmpty()) {
        append(QStringLiteral("barcodeid"), card.barcodeId);
    }
    if (!card.barcodeType.isEmpty()) {
        append(QStringLiteral("barcodetype"), card.barcodeType);
    }
    append(QStringLiteral("barcodeencoding"), card.barcodeEncoding);
    if (card.hasHeaderColor) {
        append(QStringLiteral("headercolor"), QString::number(card.headerColor));
    }

    const QString fragment = parts.join(QStringLiteral("&"));
    return QStringLiteral("https://catima.app/share#")
            + QString::fromUtf8(QUrl::toPercentEncoding(fragment));
}

bool CatimaIO::exportShareUrlToFile(int cardId, const QString &path)
{
    const QString url = shareUrl(cardId);
    if (url.isEmpty()) {
        setError(QStringLiteral("Card not found"));
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(QStringLiteral("Cannot write %1").arg(path));
        return false;
    }
    file.write(url.toUtf8());
    file.close();
    return true;
}

QString CatimaIO::csvForCard(int cardId)
{
    const QVariantMap value = m_db->card(cardId);
    if (value.isEmpty()) {
        return QString();
    }
    const Catima::Card card = Catima::Card::fromVariant(value);

    QStringList fields;
    fields << QString::number(card.id) << card.store << card.note
           << (card.validFrom > 0 ? QString::number(card.validFrom) : QString())
           << (card.expiry > 0 ? QString::number(card.expiry) : QString())
           << card.balance << card.balanceType << card.cardId << card.barcodeId
           << card.barcodeType << card.barcodeEncoding
           << (card.hasHeaderColor ? QString::number(card.headerColor) : QString())
           << QString::number(card.starStatus) << QString::number(card.lastUsed)
           << QString::number(card.archiveStatus);

    QStringList escaped;
    for (int i = 0; i < fields.size(); ++i) {
        escaped << csvEscape(fields.at(i));
    }
    return QStringLiteral("2\r\n\r\n_id\r\n\r\n_id,store,note,validfrom,expiry,balance,"
                          "balancetype,cardid,barcodeid,barcodetype,barcodeencoding,"
                          "headercolor,starstatus,lastused,archive\r\n")
            + escaped.join(QStringLiteral(",")) + QStringLiteral("\r\n\r\ncardId,groupId\r\n");
}
