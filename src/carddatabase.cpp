/*
 * SQLite storage layer.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "carddatabase.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QSqlRecord>
#include <QVariant>

namespace {


QString expandedSearchText(const QString &text)
{
    // Identical to Catima's DBHelper.generateFTSContentValues(): for each
    // word, append every suffix. This lets "de" find "Décathlon".
    QString result;
    const QStringList words = text.split(QLatin1Char(' '));
    for (int i = 0; i < words.size(); ++i) {
        QString word = words.at(i);
        for (int j = 0; j < word.size(); ++j) {
            result += word;
            result += QLatin1Char(' ');
            word = word.mid(1);
        }
    }
    return result;
}

QString orderColumn(const QString &order)
{
    if (order == QLatin1String("lastAdded")) {
        return QStringLiteral("_id");
    }
    if (order == QLatin1String("lastUsed")) {
        return QStringLiteral("lastused");
    }
    if (order == QLatin1String("validFrom")) {
        return QStringLiteral("validfrom");
    }
    if (order == QLatin1String("expiry")) {
        return QStringLiteral("expiry");
    }
    return QStringLiteral("store");
}

Catima::Card cardFromRecord(const QSqlRecord &record)
{
    Catima::Card card;
    card.id = record.value(QStringLiteral("_id")).toInt();
    card.store = record.value(QStringLiteral("store")).toString();
    card.note = record.value(QStringLiteral("note")).toString();
    card.validFrom = record.value(QStringLiteral("validfrom")).toLongLong();
    card.expiry = record.value(QStringLiteral("expiry")).toLongLong();
    card.balance = record.value(QStringLiteral("balance")).toString();
    card.balanceType = record.value(QStringLiteral("balancetype")).toString();
    card.hasHeaderColor = !record.value(QStringLiteral("headercolor")).isNull();
    card.headerColor = record.value(QStringLiteral("headercolor")).toInt();
    card.cardId = record.value(QStringLiteral("cardid")).toString();
    card.barcodeId = record.value(QStringLiteral("barcodeid")).toString();
    card.barcodeType = record.value(QStringLiteral("barcodetype")).toString();
    card.barcodeEncoding = record.value(QStringLiteral("barcodeencoding")).toString();
    card.starStatus = record.value(QStringLiteral("starstatus")).toInt();
    card.lastUsed = record.value(QStringLiteral("lastused")).toLongLong();
    card.zoomLevel = record.value(QStringLiteral("zoomlevel")).toInt();
    card.zoomLevelWidth = record.value(QStringLiteral("zoomlevelwidth")).toInt();
    card.archiveStatus = record.value(QStringLiteral("archive")).toInt();
    return card;
}

QString nonNull(const QString &value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

} // namespace

CardDatabase::CardDatabase(QObject *parent)
    : QObject(parent)
    , m_db(nullptr)
    , m_hasFts(false)
    , m_revision(0)
{
}

CardDatabase::~CardDatabase()
{
    if (m_db) {
        m_db->close();
        delete m_db;
        m_db = nullptr;
    }
    if (!m_connectionName.isEmpty()) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool CardDatabase::open(const QString &dataDir)
{
    if (m_db && m_db->isOpen()) {
        return true;
    }

    m_dataDir = dataDir;
    if (m_dataDir.isEmpty()) {
        const QByteArray override = qgetenv("CATIMA_DATA_DIR");
        if (!override.isEmpty()) {
            m_dataDir = QString::fromLocal8Bit(override);
        } else {
            // Sailjail only grants write access to
            // ~/.local/share/<organisation>/<application>; libsailfishapp takes
            // both names from the desktop file.
            m_dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            if (m_dataDir.isEmpty()) {
                m_dataDir = QDir::homePath()
                        + QStringLiteral("/.local/share/harbour-catima");
            }
            migrateLegacyData(m_dataDir);
        }
    }

    QDir dir(m_dataDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        m_lastError = QStringLiteral("Cannot create data directory: %1").arg(m_dataDir);
        emit error(m_lastError);
        return false;
    }
    if (!dir.exists(QStringLiteral("images")) && !dir.mkpath(QStringLiteral("images"))) {
        m_lastError = QStringLiteral("Cannot create image directory");
        emit error(m_lastError);
        return false;
    }

    m_connectionName = QStringLiteral("catima-%1").arg(reinterpret_cast<quintptr>(this));
    m_db = new QSqlDatabase(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName));
    m_db->setDatabaseName(dir.filePath(QStringLiteral("Catima.db")));

    if (!m_db->open()) {
        m_lastError = m_db->lastError().text();
        emit error(m_lastError);
        return false;
    }

    QSqlQuery pragma(*m_db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = OFF"));

    const bool schemaCreated = createSchema(&m_lastError);
    if (!schemaCreated) {
        emit error(m_lastError);
        return false;
    }

    ensureSearchTable();
    return true;
}

bool CardDatabase::isOpen() const
{
    return m_db && m_db->isOpen();
}

QString CardDatabase::databasePath() const
{
    return m_db ? m_db->databaseName() : QString();
}

QString CardDatabase::dataDir() const
{
    return m_dataDir;
}

QString CardDatabase::lastError() const
{
    return m_lastError;
}

bool CardDatabase::tableExists(const QString &name) const
{
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("SELECT 1 FROM sqlite_master WHERE type='table' AND name = ?"));
    query.addBindValue(name);
    return query.exec() && query.next();
}

QStringList CardDatabase::tableColumns(const QString &name) const
{
    QStringList columns;
    QSqlQuery query(*m_db);
    // The table name is an internal constant, never user input.
    if (query.exec(QStringLiteral("PRAGMA table_info(%1)").arg(name))) {
        while (query.next()) {
            columns << query.value(1).toString();
        }
    }
    return columns;
}

bool CardDatabase::createTables(QString *error)
{
    QSqlQuery query(*m_db);

    if (!query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS groups("
                                   "_id TEXT primary key not null,"
                                   "orderId INTEGER DEFAULT '0')"))) {
        *error = query.lastError().text();
        return false;
    }

    if (!query.exec(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS cards("
                "_id INTEGER primary key autoincrement,"
                "store TEXT not null,"
                "note TEXT not null,"
                "validfrom INTEGER,"
                "expiry INTEGER,"
                "balance TEXT not null DEFAULT '0',"
                "balancetype TEXT,"
                "headercolor INTEGER,"
                "cardid TEXT not null,"
                "barcodeid TEXT,"
                "barcodetype TEXT,"
                "barcodeencoding TEXT not null,"
                "starstatus INTEGER DEFAULT '0',"
                "lastused INTEGER DEFAULT '0',"
                "zoomlevel INTEGER DEFAULT '100',"
                "zoomlevelwidth INTEGER DEFAULT '100',"
                "archive INTEGER DEFAULT '0')"))) {
        *error = query.lastError().text();
        return false;
    }

    if (!query.exec(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS cardsGroups("
                "cardId INTEGER,"
                "groupId TEXT,"
                "primary key (cardId, groupId))"))) {
        *error = query.lastError().text();
        return false;
    }

    return true;
}

bool CardDatabase::migrateSchema(int fromVersion, QString *error)
{
    Q_UNUSED(fromVersion)

    if (!m_db->transaction()) {
        *error = m_db->lastError().text();
        return false;
    }

    QSqlQuery query(*m_db);

    // Groups: the very first schema had no orderId column.
    if (!tableExists(QStringLiteral("groups"))) {
        if (!query.exec(QStringLiteral("CREATE TABLE groups("
                                       "_id TEXT primary key not null,"
                                       "orderId INTEGER DEFAULT '0')"))) {
            *error = query.lastError().text();
            m_db->rollback();
            return false;
        }
    } else if (!tableColumns(QStringLiteral("groups")).contains(QStringLiteral("orderId"))) {
        if (!query.exec(QStringLiteral("ALTER TABLE groups ADD COLUMN orderId INTEGER DEFAULT '0'"))) {
            *error = query.lastError().text();
            m_db->rollback();
            return false;
        }
    }

    if (!tableExists(QStringLiteral("cardsGroups"))) {
        if (!query.exec(QStringLiteral(
                "CREATE TABLE cardsGroups(cardId INTEGER, groupId TEXT,"
                " primary key (cardId, groupId))"))) {
            *error = query.lastError().text();
            m_db->rollback();
            return false;
        }
    }

    // Rebuild the cards table with the current Catima schema. This is the
    // same end state as Catima's own migrations 10 and 20, and it fixes the
    // NOT NULL constraints that changed over time.
    const QStringList oldColumns = tableColumns(QStringLiteral("cards"));
    if (oldColumns.isEmpty()) {
        m_db->rollback();
        *error = QStringLiteral("Cannot read the cards table");
        return false;
    }

    query.exec(QStringLiteral("DROP TABLE IF EXISTS cards_new"));
    if (!query.exec(QStringLiteral(
            "CREATE TABLE cards_new("
            "_id INTEGER primary key autoincrement,"
            "store TEXT not null,"
            "note TEXT not null,"
            "validfrom INTEGER,"
            "expiry INTEGER,"
            "balance TEXT not null DEFAULT '0',"
            "balancetype TEXT,"
            "headercolor INTEGER,"
            "cardid TEXT not null,"
            "barcodeid TEXT,"
            "barcodetype TEXT,"
            "barcodeencoding TEXT not null,"
            "starstatus INTEGER DEFAULT '0',"
            "lastused INTEGER DEFAULT '0',"
            "zoomlevel INTEGER DEFAULT '100',"
            "zoomlevelwidth INTEGER DEFAULT '100',"
            "archive INTEGER DEFAULT '0')"))) {
        *error = query.lastError().text();
        m_db->rollback();
        return false;
    }

    const QStringList target = QStringList()
            << QStringLiteral("_id") << QStringLiteral("store") << QStringLiteral("note")
            << QStringLiteral("validfrom") << QStringLiteral("expiry")
            << QStringLiteral("balance") << QStringLiteral("balancetype")
            << QStringLiteral("headercolor") << QStringLiteral("cardid")
            << QStringLiteral("barcodeid") << QStringLiteral("barcodetype")
            << QStringLiteral("barcodeencoding") << QStringLiteral("starstatus")
            << QStringLiteral("lastused") << QStringLiteral("zoomlevel")
            << QStringLiteral("zoomlevelwidth") << QStringLiteral("archive");

    QStringList sources;
    for (int i = 0; i < target.size(); ++i) {
        const QString column = target.at(i);
        if (!oldColumns.contains(column)) {
            if (column == QLatin1String("note")) {
                sources << QStringLiteral("''");
            } else if (column == QLatin1String("balance")) {
                sources << QStringLiteral("'0'");
            } else if (column == QLatin1String("barcodeencoding")) {
                sources << QStringLiteral("'ISO-8859-1'");
            } else if (column == QLatin1String("zoomlevel")
                       || column == QLatin1String("zoomlevelwidth")) {
                sources << QStringLiteral("100");
            } else if (column == QLatin1String("starstatus")
                       || column == QLatin1String("lastused")
                       || column == QLatin1String("archive")) {
                sources << QStringLiteral("0");
            } else {
                sources << QStringLiteral("NULL");
            }
        } else if (column == QLatin1String("barcodetype")) {
            sources << QStringLiteral("NULLIF(barcodetype, '')");
        } else if (column == QLatin1String("barcodeencoding")) {
            sources << QStringLiteral("COALESCE(barcodeencoding, 'ISO-8859-1')");
        } else {
            sources << column;
        }
    }

    const QString copySql = QStringLiteral("INSERT INTO cards_new(%1) SELECT %2 FROM cards")
            .arg(target.join(QStringLiteral(",")), sources.join(QStringLiteral(",")));
    if (!query.exec(copySql)) {
        *error = query.lastError().text();
        m_db->rollback();
        return false;
    }

    if (!query.exec(QStringLiteral("DROP TABLE cards"))
            || !query.exec(QStringLiteral("ALTER TABLE cards_new RENAME TO cards"))) {
        *error = query.lastError().text();
        m_db->rollback();
        return false;
    }

    // The search index is derived data: drop it so ensureSearchTable()
    // recreates it with the current content.
    query.exec(QStringLiteral("DROP TABLE IF EXISTS fts"));

    if (!m_db->commit()) {
        *error = m_db->lastError().text();
        return false;
    }
    return true;
}

bool CardDatabase::createSchema(QString *error)
{
    QSqlQuery query(*m_db);

    int version = 0;
    if (query.exec(QStringLiteral("PRAGMA user_version")) && query.next()) {
        version = query.value(0).toInt();
    }
    query.finish();

    const bool hasCards = tableExists(QStringLiteral("cards"));
    if (hasCards && version > 0 && version < 20) {
        if (!migrateSchema(version, error)) {
            return false;
        }
    }

    if (!createTables(error)) {
        return false;
    }

    if (version < 20) {
        if (!query.exec(QStringLiteral("PRAGMA user_version=20"))) {
            *error = query.lastError().text();
            return false;
        }
    }
    return true;
}

bool CardDatabase::ensureSearchTable()
{
    QSqlQuery query(*m_db);
    if (query.exec(QStringLiteral(
            "SELECT sql FROM sqlite_master WHERE type='table' AND name='fts'"))) {
        if (query.next()) {
            const QString sql = query.value(0).toString();
            m_hasFts = sql.contains(QStringLiteral("fts4"), Qt::CaseInsensitive)
                    || sql.contains(QStringLiteral("fts5"), Qt::CaseInsensitive);
            return m_hasFts;
        }
    }
    query.finish();

    // New database: try to create the same FTS4 table Catima uses.
    if (query.exec(QStringLiteral("CREATE VIRTUAL TABLE fts USING fts4("
                                  "store, note, tokenize=unicode61)"))) {
        m_hasFts = true;
        rebuildSearchIndex(nullptr);
        return true;
    }

    m_hasFts = false;
    return false;
}

QVariantList CardDatabase::cards(const QString &filter,
                                 const QString &group,
                                 int archiveFilter,
                                 const QString &order,
                                 bool ascending) const
{
    QVariantList result;
    if (!isOpen()) {
        return result;
    }

    QString sql = QStringLiteral("SELECT cards.* FROM cards");
    QStringList where;
    QVariantList bindings;

    if (m_hasFts && !filter.trimmed().isEmpty()) {
        sql += QStringLiteral(" JOIN fts ON fts.rowid = cards._id");
        where << QStringLiteral("fts MATCH ?");
        bindings << QStringList(filter.trimmed().split(QLatin1Char(' ')))
                        .join(QStringLiteral("* ")) + QStringLiteral("*");
    }

    if (!group.isEmpty()) {
        where << QStringLiteral("cards._id IN (SELECT cardId FROM cardsGroups WHERE groupId = ?)");
        bindings << group;
    }

    if (archiveFilter == Unarchived) {
        where << QStringLiteral("cards.archive = 0");
    } else if (archiveFilter == Archived) {
        where << QStringLiteral("cards.archive = 1");
    }

    if (!filter.trimmed().isEmpty() && !m_hasFts) {
        where << QStringLiteral("(cards.store LIKE ? OR cards.note LIKE ?)");
        const QString like = QStringLiteral("%") + filter.trimmed() + QStringLiteral("%");
        bindings << like << like;
    }

    if (!where.isEmpty()) {
        sql += QStringLiteral(" WHERE ") + where.join(QStringLiteral(" AND "));
    }

    sql += QStringLiteral(" ORDER BY cards.archive ASC, cards.starstatus DESC,"
                          " (CASE WHEN cards.%1 IS NULL THEN 1 ELSE 0 END),"
                          " cards.%1 COLLATE NOCASE %2,"
                          " cards.store COLLATE NOCASE ASC")
            .arg(orderColumn(order),
                 ascending ? QStringLiteral("ASC") : QStringLiteral("DESC"));

    QSqlQuery query(*m_db);
    query.prepare(sql);
    for (int i = 0; i < bindings.size(); ++i) {
        query.addBindValue(bindings.at(i));
    }

    if (!query.exec()) {
        // A malformed FTS query (quotes, operators) must not break the UI.
        if (m_hasFts) {
            QSqlQuery fallback(*m_db);
            fallback.prepare(QStringLiteral(
                    "SELECT * FROM cards WHERE (store LIKE ? OR note LIKE ?) ORDER BY archive ASC, starstatus DESC, store COLLATE NOCASE ASC"));
            const QString like = QStringLiteral("%") + filter.trimmed() + QStringLiteral("%");
            fallback.addBindValue(like);
            fallback.addBindValue(like);
            if (fallback.exec()) {
                while (fallback.next()) {
                    result << cardFromRecord(fallback.record()).toVariant();
                }
                return result;
            }
        }
        return result;
    }

    while (query.next()) {
        result << cardFromRecord(query.record()).toVariant();
    }
    return result;
}

QVariantMap CardDatabase::card(int id) const
{
    if (!isOpen() || id <= 0) {
        return QVariantMap();
    }

    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("SELECT * FROM cards WHERE _id = ?"));
    query.addBindValue(id);
    if (!query.exec() || !query.next()) {
        return QVariantMap();
    }

    const QSqlRecord record = query.record();
    return cardFromRecord(record).toVariant();
}

int CardDatabase::cardCount() const
{
    if (!isOpen()) {
        return 0;
    }
    QSqlQuery query(*m_db);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM cards")) || !query.next()) {
        return 0;
    }
    return query.value(0).toInt();
}

QVariantList CardDatabase::groups() const
{
    QVariantList result;
    if (!isOpen()) {
        return result;
    }
    QSqlQuery query(*m_db);
    if (!query.exec(QStringLiteral(
            "SELECT _id, orderId,"
            " (SELECT COUNT(*) FROM cardsGroups WHERE groupId = groups._id) AS cardCount"
            " FROM groups ORDER BY orderId ASC, _id COLLATE NOCASE ASC"))) {
        return result;
    }
    while (query.next()) {
        QVariantMap group;
        group.insert(QStringLiteral("id"), query.value(0).toString());
        group.insert(QStringLiteral("order"), query.value(1).toInt());
        group.insert(QStringLiteral("cardCount"), query.value(2).toInt());
        result << group;
    }
    return result;
}

QStringList CardDatabase::cardGroups(int cardId) const
{
    QStringList result;
    if (!isOpen()) {
        return result;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("SELECT groupId FROM cardsGroups WHERE cardId = ? ORDER BY groupId"));
    query.addBindValue(cardId);
    if (query.exec()) {
        while (query.next()) {
            result << query.value(0).toString();
        }
    }
    return result;
}

int CardDatabase::groupCardCount(const QString &group) const
{
    if (!isOpen()) {
        return 0;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM cardsGroups WHERE groupId = ?"));
    query.addBindValue(group);
    if (query.exec() && query.next()) {
        return query.value(0).toInt();
    }
    return 0;
}

QStringList CardDatabase::barcodeFormats() const
{
    return Catima::barcodeFormats();
}

QString CardDatabase::barcodePrettyName(const QString &format) const
{
    return Catima::barcodePrettyName(format);
}

QString CardDatabase::defaultColorHex(const QString &store) const
{
    return Catima::defaultHeaderColor(store).name(QColor::HexRgb);
}

int CardDatabase::saveCard(const QVariantMap &map)
{
    if (!isOpen()) {
        return 0;
    }

    QVariantMap values = map;
    if (values.value(QStringLiteral("hasHeaderColor")).toBool()
            && !values.contains(QStringLiteral("headerColor"))
            && values.contains(QStringLiteral("headerColorHex"))) {
        values.insert(QStringLiteral("headerColor"),
                      Catima::colorIntFromColor(QColor(values.value(QStringLiteral("headerColorHex")).toString())));
    }

    Catima::Card card = Catima::Card::fromVariant(values);
    if (card.store.trimmed().isEmpty() || card.cardId.isEmpty()) {
        m_lastError = QStringLiteral("Store and card ID are required");
        emit error(m_lastError);
        return 0;
    }
    if (card.barcodeType.isEmpty()) {
        card.barcodeType.clear();
    } else if (!Catima::isBarcodeFormat(card.barcodeType)) {
        m_lastError = QStringLiteral("Unknown barcode format: %1").arg(card.barcodeType);
        emit error(m_lastError);
        return 0;
    }
    if (card.lastUsed <= 0) {
        card.lastUsed = QDateTime::currentMSecsSinceEpoch();
    }

    if (!m_db->transaction()) {
        m_lastError = m_db->lastError().text();
        emit error(m_lastError);
        return 0;
    }

    QSqlQuery query(*m_db);
    if (card.id > 0 && exists(card.id)) {
        query.prepare(QStringLiteral(
                "UPDATE cards SET store=?, note=?, validfrom=?, expiry=?, balance=?,"
                " balancetype=?, headercolor=?, cardid=?, barcodeid=?, barcodetype=?,"
                " barcodeencoding=?, starstatus=?, lastused=?, zoomlevel=?,"
                " zoomlevelwidth=?, archive=? WHERE _id=?"));
        query.addBindValue(nonNull(card.store));
        query.addBindValue(nonNull(card.note));
        query.addBindValue(card.validFrom > 0 ? QVariant(card.validFrom) : QVariant());
        query.addBindValue(card.expiry > 0 ? QVariant(card.expiry) : QVariant());
        query.addBindValue(card.balance.isEmpty() ? QStringLiteral("0") : nonNull(card.balance));
        query.addBindValue(nullIfEmpty(card.balanceType));
        query.addBindValue(card.hasHeaderColor ? QVariant(card.headerColor) : QVariant());
        query.addBindValue(nonNull(card.cardId));
        query.addBindValue(nullIfEmpty(card.barcodeId));
        query.addBindValue(nullIfEmpty(card.barcodeType));
        query.addBindValue(nonNull(card.barcodeEncoding));
        query.addBindValue(card.starStatus);
        query.addBindValue(card.lastUsed);
        query.addBindValue(card.zoomLevel);
        query.addBindValue(card.zoomLevelWidth);
        query.addBindValue(card.archiveStatus);
        query.addBindValue(card.id);
    } else {
        query.prepare(QStringLiteral(
                "INSERT INTO cards(store, note, validfrom, expiry, balance, balancetype,"
                " headercolor, cardid, barcodeid, barcodetype, barcodeencoding,"
                " starstatus, lastused, zoomlevel, zoomlevelwidth, archive)"
                " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
        query.addBindValue(nonNull(card.store));
        query.addBindValue(nonNull(card.note));
        query.addBindValue(card.validFrom > 0 ? QVariant(card.validFrom) : QVariant());
        query.addBindValue(card.expiry > 0 ? QVariant(card.expiry) : QVariant());
        query.addBindValue(card.balance.isEmpty() ? QStringLiteral("0") : nonNull(card.balance));
        query.addBindValue(nullIfEmpty(card.balanceType));
        query.addBindValue(card.hasHeaderColor ? QVariant(card.headerColor) : QVariant());
        query.addBindValue(nonNull(card.cardId));
        query.addBindValue(nullIfEmpty(card.barcodeId));
        query.addBindValue(nullIfEmpty(card.barcodeType));
        query.addBindValue(nonNull(card.barcodeEncoding));
        query.addBindValue(card.starStatus);
        query.addBindValue(card.lastUsed);
        query.addBindValue(card.zoomLevel);
        query.addBindValue(card.zoomLevelWidth);
        query.addBindValue(card.archiveStatus);
    }

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        m_db->rollback();
        emit error(m_lastError);
        return 0;
    }

    const int id = card.id > 0 ? card.id : query.lastInsertId().toInt();
    card.id = id;
    updateSearchEntry(id, card.store, card.note, nullptr);

    if (!m_db->commit()) {
        m_lastError = m_db->lastError().text();
        m_db->rollback();
        emit error(m_lastError);
        return 0;
    }

    notifyChanged();
    return id;
}

// Older versions kept everything in ~/.local/share/harbour-catima, outside the
// Sailjail sandbox. The sandbox only whitelists
// ~/.local/share/<organisation>/<application>, so the database and the pictures
// are copied once. When the old directory is not visible (sandboxed launch),
// the copy is skipped silently and the wallet simply starts empty.
void CardDatabase::migrateLegacyData(const QString &targetDir)
{
    const QString legacyDir = QDir::homePath()
            + QStringLiteral("/.local/share/harbour-catima");
    if (QDir::cleanPath(legacyDir) == QDir::cleanPath(targetDir)) {
        return;
    }

    const QDir target(targetDir);
    if (QFile::exists(target.filePath(QStringLiteral(".legacy-migration")))
            || QFile::exists(target.filePath(QStringLiteral("Catima.db")))) {
        return;
    }

    const QDir legacy(legacyDir);
    const QString legacyDb = legacy.filePath(QStringLiteral("Catima.db"));
    if (!QFile::exists(legacyDb)) {
        return;
    }

    if (!target.exists() && !QDir(m_dataDir).mkpath(QStringLiteral("."))) {
        qWarning() << "cannot create" << targetDir;
        return;
    }
    QDir(targetDir).mkpath(QStringLiteral("images"));

    if (!QFile::copy(legacyDb, target.filePath(QStringLiteral("Catima.db")))) {
        qWarning() << "cannot copy" << legacyDb << "to" << targetDir;
        return;
    }
    // Catima on Android leaves the database in WAL mode; bring the side files
    // along so no recent card is lost.
    const QStringList sideFiles = QStringList()
            << QStringLiteral("Catima.db-wal") << QStringLiteral("Catima.db-shm");
    for (int i = 0; i < sideFiles.size(); ++i) {
        const QString source = legacy.filePath(sideFiles.at(i));
        if (QFile::exists(source)) {
            QFile::copy(source, target.filePath(sideFiles.at(i)));
        }
    }

    const QDir legacyImages(legacy.filePath(QStringLiteral("images")));
    const QStringList images = legacyImages.entryList(QDir::Files);
    for (int i = 0; i < images.size(); ++i) {
        QFile::copy(legacyImages.filePath(images.at(i)),
                    QDir(targetDir).filePath(QStringLiteral("images/") + images.at(i)));
    }

    QFile marker(target.filePath(QStringLiteral(".legacy-migration")));
    if (marker.open(QIODevice::WriteOnly)) {
        marker.write(QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8());
        marker.write("\n");
        marker.close();
    }
    qInfo() << "migrated" << legacyDir << "->" << targetDir
            << images.size() << "pictures";
}

bool CardDatabase::deleteCard(int id)
{
    if (!isOpen() || id <= 0) {
        return false;
    }
    if (!m_db->transaction()) {
        return false;
    }

    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("DELETE FROM cards WHERE _id = ?"));
    query.addBindValue(id);
    bool ok = query.exec();

    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM cardsGroups WHERE cardId = ?"));
        query.addBindValue(id);
        ok = query.exec();
    }
    if (ok) {
        removeSearchEntry(id);
    }
    if (ok) {
        ok = m_db->commit();
    } else {
        m_db->rollback();
    }

    if (!ok) {
        m_lastError = query.lastError().text();
        emit error(m_lastError);
        return false;
    }

    for (int i = 0; i < 3; ++i) {
        const char *side = i == 0 ? "front" : (i == 1 ? "back" : "icon");
        QFile::remove(imageFileName(id, QString::fromLatin1(side)));
    }
    QFile::remove(iconUrlFileName(id));
    notifyChanged();
    return true;
}

bool CardDatabase::setStar(int id, bool starred)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("UPDATE cards SET starstatus = ? WHERE _id = ?"));
    query.addBindValue(starred ? 1 : 0);
    query.addBindValue(id);
    if (!query.exec()) {
        return false;
    }
    notifyChanged();
    return true;
}

bool CardDatabase::setArchived(int id, bool archived)
{
    if (!isOpen()) {
        return false;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("UPDATE cards SET archive = ? WHERE _id = ?"));
    query.addBindValue(archived ? 1 : 0);
    query.addBindValue(id);
    if (!query.exec()) {
        return false;
    }
    notifyChanged();
    return true;
}

void CardDatabase::markUsed(int id)
{
    if (!isOpen()) {
        return;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("UPDATE cards SET lastused = ? WHERE _id = ?"));
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    query.addBindValue(id);
    if (query.exec()) {
        notifyChanged();
    }
}

bool CardDatabase::saveGroup(const QString &id, int order)
{
    if (!isOpen() || id.trimmed().isEmpty()) {
        return false;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("INSERT OR REPLACE INTO groups(_id, orderId) VALUES(?, ?)"));
    query.addBindValue(id.trimmed());
    query.addBindValue(order);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        emit error(m_lastError);
        return false;
    }
    notifyChanged();
    return true;
}

bool CardDatabase::renameGroup(const QString &oldId, const QString &newId)
{
    if (!isOpen() || newId.trimmed().isEmpty() || oldId == newId) {
        return false;
    }
    if (!m_db->transaction()) {
        return false;
    }

    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO groups(_id, orderId) "
                                 "SELECT ?, orderId FROM groups WHERE _id = ?"));
    query.addBindValue(newId.trimmed());
    query.addBindValue(oldId);
    bool ok = query.exec();

    if (ok) {
        query.prepare(QStringLiteral("UPDATE OR IGNORE cardsGroups SET groupId = ? WHERE groupId = ?"));
        query.addBindValue(newId.trimmed());
        query.addBindValue(oldId);
        ok = query.exec();
    }
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM cardsGroups WHERE groupId = ?"));
        query.addBindValue(oldId);
        ok = query.exec();
    }
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM groups WHERE _id = ?"));
        query.addBindValue(oldId);
        ok = query.exec();
    }

    if (!ok) {
        m_db->rollback();
        m_lastError = query.lastError().text();
        emit error(m_lastError);
        return false;
    }
    if (!m_db->commit()) {
        return false;
    }
    notifyChanged();
    return true;
}

bool CardDatabase::deleteGroup(const QString &id)
{
    if (!isOpen()) {
        return false;
    }
    if (!m_db->transaction()) {
        return false;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("DELETE FROM cardsGroups WHERE groupId = ?"));
    query.addBindValue(id);
    bool ok = query.exec();
    if (ok) {
        query.prepare(QStringLiteral("DELETE FROM groups WHERE _id = ?"));
        query.addBindValue(id);
        ok = query.exec();
    }
    if (!ok) {
        m_db->rollback();
        return false;
    }
    if (!m_db->commit()) {
        return false;
    }
    notifyChanged();
    return true;
}

bool CardDatabase::setCardGroups(int cardId, const QStringList &groupIds)
{
    if (!isOpen()) {
        return false;
    }
    if (!m_db->transaction()) {
        return false;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("DELETE FROM cardsGroups WHERE cardId = ?"));
    query.addBindValue(cardId);
    bool ok = query.exec();

    for (int i = 0; ok && i < groupIds.size(); ++i) {
        query.prepare(QStringLiteral(
                "INSERT OR IGNORE INTO cardsGroups(cardId, groupId) "
                "SELECT ?, _id FROM groups WHERE _id = ?"));
        query.addBindValue(cardId);
        query.addBindValue(groupIds.at(i));
        ok = query.exec();
    }

    if (!ok) {
        m_db->rollback();
        return false;
    }
    if (!m_db->commit()) {
        return false;
    }
    notifyChanged();
    return true;
}

QString CardDatabase::imageFileName(int cardId, const QString &side) const
{
    if (side != QLatin1String("front") && side != QLatin1String("back") && side != QLatin1String("icon")) {
        return QString();
    }
    return QDir(m_dataDir).filePath(QStringLiteral("images/card_%1_%2.png").arg(cardId).arg(side));
}

QString CardDatabase::imagePath(int cardId, const QString &side) const
{
    const QString path = imageFileName(cardId, side);
    return !path.isEmpty() && QFile::exists(path) ? path : QString();
}

QString CardDatabase::imageFilePath(int cardId, const QString &side) const
{
    return imageFileName(cardId, side);
}

bool CardDatabase::setImageData(int cardId, const QString &side, const QByteArray &data,
                                bool notify)
{
    const QString target = imageFileName(cardId, side);
    if (target.isEmpty() || data.isEmpty()) {
        return false;
    }
    QImage image;
    if (!image.loadFromData(data, "PNG")) {
        m_lastError = QStringLiteral("Invalid PNG data for card %1").arg(cardId);
        emit error(m_lastError);
        return false;
    }
    if (!image.save(target, "PNG")) {
        m_lastError = QStringLiteral("Cannot save image: %1").arg(target);
        emit error(m_lastError);
        return false;
    }
    if (notify) {
        notifyChanged();
    }
    return true;
}

QString CardDatabase::iconUrlFileName(int cardId) const
{
    return QDir(m_dataDir).filePath(QStringLiteral("images/card_%1_icon.url").arg(cardId));
}

QString CardDatabase::iconUrl(int cardId) const
{
    if (cardId <= 0) {
        return QString();
    }
    QFile file(iconUrlFileName(cardId));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll()).trimmed();
}

bool CardDatabase::setIconUrl(int cardId, const QString &url)
{
    if (cardId <= 0) {
        return false;
    }
    const QString target = iconUrlFileName(cardId);
    if (url.isEmpty()) {
        return !QFile::exists(target) || QFile::remove(target);
    }
    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        m_lastError = QStringLiteral("Cannot save image link: %1").arg(target);
        emit error(m_lastError);
        return false;
    }
    file.write(url.toUtf8());
    file.write("\n");
    file.close();
    return true;
}

bool CardDatabase::setImage(int cardId, const QString &side, const QString &sourcePath)
{
    const QString target = imageFileName(cardId, side);
    if (target.isEmpty()) {
        return false;
    }
    QImage image(sourcePath);
    if (image.isNull()) {
        m_lastError = QStringLiteral("Cannot read image: %1").arg(sourcePath);
        emit error(m_lastError);
        return false;
    }
    if (!image.save(target, "PNG")) {
        m_lastError = QStringLiteral("Cannot save image: %1").arg(target);
        emit error(m_lastError);
        return false;
    }
    notifyChanged();
    return true;
}

bool CardDatabase::removeImage(int cardId, const QString &side)
{
    const QString target = imageFileName(cardId, side);
    if (target.isEmpty() || !QFile::exists(target)) {
        return false;
    }
    if (!QFile::remove(target)) {
        return false;
    }
    if (side == QLatin1String("icon")) {
        QFile::remove(iconUrlFileName(cardId));
    }
    notifyChanged();
    return true;
}

QList<Catima::Card> CardDatabase::allCards() const
{
    QList<Catima::Card> result;
    if (!isOpen()) {
        return result;
    }
    QSqlQuery query(*m_db);
    if (!query.exec(QStringLiteral("SELECT * FROM cards ORDER BY _id ASC"))) {
        return result;
    }
    while (query.next()) {
        result << cardFromRecord(query.record());
    }
    return result;
}

QStringList CardDatabase::allGroupIds() const
{
    QStringList result;
    if (!isOpen()) {
        return result;
    }
    QSqlQuery query(*m_db);
    if (query.exec(QStringLiteral("SELECT _id FROM groups ORDER BY orderId ASC, _id ASC"))) {
        while (query.next()) {
            result << query.value(0).toString();
        }
    }
    return result;
}

QList<QPair<int, QString> > CardDatabase::allCardGroupLinks() const
{
    QList<QPair<int, QString> > result;
    if (!isOpen()) {
        return result;
    }
    QSqlQuery query(*m_db);
    if (query.exec(QStringLiteral("SELECT cardId, groupId FROM cardsGroups ORDER BY cardId ASC"))) {
        while (query.next()) {
            result << qMakePair(query.value(0).toInt(), query.value(1).toString());
        }
    }
    return result;
}

bool CardDatabase::exists(int id) const
{
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("SELECT 1 FROM cards WHERE _id = ?"));
    query.addBindValue(id);
    return query.exec() && query.next();
}

QVariant CardDatabase::nullIfEmpty(const QString &value) const
{
    return value.isEmpty() ? QVariant() : QVariant(value);
}

bool CardDatabase::updateSearchEntry(int id, const QString &store, const QString &note, QString *error)
{
    if (!m_hasFts) {
        return true;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("DELETE FROM fts WHERE rowid = ?"));
    query.addBindValue(id);
    if (!query.exec()) {
        if (error) {
            *error = query.lastError().text();
        }
        return false;
    }
    query.prepare(QStringLiteral("INSERT INTO fts(rowid, store, note) VALUES(?, ?, ?)"));
    query.addBindValue(id);
    query.addBindValue(expandedSearchText(store));
    query.addBindValue(expandedSearchText(note));
    if (!query.exec()) {
        if (error) {
            *error = query.lastError().text();
        }
        return false;
    }
    return true;
}

bool CardDatabase::removeSearchEntry(int id)
{
    if (!m_hasFts) {
        return true;
    }
    QSqlQuery query(*m_db);
    query.prepare(QStringLiteral("DELETE FROM fts WHERE rowid = ?"));
    query.addBindValue(id);
    return query.exec();
}

bool CardDatabase::rebuildSearchIndex(QString *error)
{
    if (!m_hasFts) {
        return true;
    }
    QSqlQuery query(*m_db);
    if (!query.exec(QStringLiteral("DELETE FROM fts"))) {
        if (error) {
            *error = query.lastError().text();
        }
        return false;
    }
    const QList<Catima::Card> cardsList = allCards();
    for (int i = 0; i < cardsList.size(); ++i) {
        if (!updateSearchEntry(cardsList.at(i).id, cardsList.at(i).store,
                               cardsList.at(i).note, error)) {
            return false;
        }
    }
    return true;
}

bool CardDatabase::insertCardWithId(Catima::Card card, int explicitId, int *resultId, QString *error)
{
    QSqlQuery query(*m_db);
    const bool isUpdate = explicitId > 0 && exists(explicitId);
    if (isUpdate) {
        query.prepare(QStringLiteral(
                "UPDATE cards SET store=?, note=?, validfrom=?, expiry=?, balance=?,"
                " balancetype=?, headercolor=?, cardid=?, barcodeid=?, barcodetype=?,"
                " barcodeencoding=?, starstatus=?, lastused=?, zoomlevel=?,"
                " zoomlevelwidth=?, archive=? WHERE _id=?"));
    } else if (explicitId > 0) {
        query.prepare(QStringLiteral(
                "INSERT INTO cards(_id, store, note, validfrom, expiry, balance, balancetype,"
                " headercolor, cardid, barcodeid, barcodetype, barcodeencoding,"
                " starstatus, lastused, zoomlevel, zoomlevelwidth, archive)"
                " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
        query.addBindValue(explicitId);
    } else {
        query.prepare(QStringLiteral(
                "INSERT INTO cards(store, note, validfrom, expiry, balance, balancetype,"
                " headercolor, cardid, barcodeid, barcodetype, barcodeencoding,"
                " starstatus, lastused, zoomlevel, zoomlevelwidth, archive)"
                " VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    }

    query.addBindValue(nonNull(card.store));
    query.addBindValue(nonNull(card.note));
    query.addBindValue(card.validFrom > 0 ? QVariant(card.validFrom) : QVariant());
    query.addBindValue(card.expiry > 0 ? QVariant(card.expiry) : QVariant());
    query.addBindValue(card.balance.isEmpty() ? QStringLiteral("0") : nonNull(card.balance));
    query.addBindValue(nullIfEmpty(card.balanceType));
    query.addBindValue(card.hasHeaderColor ? QVariant(card.headerColor) : QVariant());
    query.addBindValue(nonNull(card.cardId));
    query.addBindValue(nullIfEmpty(card.barcodeId));
    query.addBindValue(nullIfEmpty(card.barcodeType));
    query.addBindValue(nonNull(card.barcodeEncoding));
    query.addBindValue(card.starStatus);
    query.addBindValue(card.lastUsed);
    query.addBindValue(card.zoomLevel);
    query.addBindValue(card.zoomLevelWidth);
    query.addBindValue(card.archiveStatus);
    if (isUpdate) {
        query.addBindValue(explicitId);
    }

    if (!query.exec()) {
        if (error) {
            *error = query.lastError().text();
        }
        return false;
    }

    const int id = explicitId > 0 ? explicitId : query.lastInsertId().toInt();
    card.id = id;
    if (!updateSearchEntry(id, card.store, card.note, error)) {
        return false;
    }
    if (resultId) {
        *resultId = id;
    }
    return true;
}

bool CardDatabase::mergeImport(const QList<Catima::Card> &cards,
                               const QStringList &groups,
                               const QList<QPair<int, QString> > &links,
                               QHash<int, int> *idMap,
                               QString *error)
{
    if (!isOpen()) {
        return false;
    }
    if (!m_db->transaction()) {
        if (error) {
            *error = m_db->lastError().text();
        }
        return false;
    }

    QHash<int, int> map;
    for (int i = 0; i < cards.size(); ++i) {
        const Catima::Card incoming = cards.at(i);
        Catima::Card existing;
        bool hasExisting = false;
        if (incoming.id > 0) {
            const QVariantMap mapValue = card(incoming.id);
            if (!mapValue.isEmpty()) {
                existing = Catima::Card::fromVariant(mapValue);
                hasExisting = true;
            }
        }

        int resultId = 0;
        bool ok = true;
        if (hasExisting && existing.sameContentAs(incoming)) {
            resultId = incoming.id;
        } else if (hasExisting) {
            Catima::Card copy = incoming;
            copy.id = -1;
            ok = insertCardWithId(copy, -1, &resultId, error);
        } else {
            ok = insertCardWithId(incoming, incoming.id > 0 ? incoming.id : -1, &resultId, error);
        }

        if (!ok) {
            m_db->rollback();
            return false;
        }
        map.insert(incoming.id, resultId);
    }

    for (int i = 0; i < groups.size(); ++i) {
        QSqlQuery query(*m_db);
        query.prepare(QStringLiteral("INSERT OR IGNORE INTO groups(_id, orderId) VALUES(?, ?)"));
        query.addBindValue(groups.at(i));
        query.addBindValue(i);
        if (!query.exec()) {
            if (error) {
                *error = query.lastError().text();
            }
            m_db->rollback();
            return false;
        }
    }

    for (int i = 0; i < links.size(); ++i) {
        const int cardId = map.value(links.at(i).first, links.at(i).first);
        QSqlQuery query(*m_db);
        query.prepare(QStringLiteral(
                "INSERT OR IGNORE INTO cardsGroups(cardId, groupId) "
                "SELECT ?, _id FROM groups WHERE _id = ?"));
        query.addBindValue(cardId);
        query.addBindValue(links.at(i).second);
        if (!query.exec()) {
            if (error) {
                *error = query.lastError().text();
            }
            m_db->rollback();
            return false;
        }
    }

    if (!m_db->commit()) {
        if (error) {
            *error = m_db->lastError().text();
        }
        return false;
    }

    if (idMap) {
        *idMap = map;
    }
    notifyChanged();
    return true;
}

void CardDatabase::notifyChanged()
{
    ++m_revision;
    emit changed();
}
