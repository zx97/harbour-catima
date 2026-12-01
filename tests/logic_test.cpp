/*
 * Local logic tests for harbour-catima.
 *
 * These run on a normal Linux host with Qt 6 (Core + Sql) and do not need
 * Sailfish, Silica, a camera or zxing. They exercise the database schema,
 * Catima CSV/ZIP interoperability and the sharing URL parser.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "carddatabase.h"
#include "card.h"
#include "catimaio.h"
#include "ziparchive.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTextStream>
#include <QSqlDatabase>
#include <QSqlQuery>

static int failures = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            QTextStream(stderr) << "FAIL " << __FILE__ << ":" << __LINE__ \
                                << " " #condition << "\n"; \
            ++failures; \
        } \
    } while (0)

static QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

static void writeFile(const QString &path, const QByteArray &content)
{
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(content);
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    CHECK(temp.isValid());

    const QString firstDir = temp.path() + QStringLiteral("/first");
    const QString secondDir = temp.path() + QStringLiteral("/second");
    const QString thirdDir = temp.path() + QStringLiteral("/third");
    QDir().mkpath(firstDir);
    QDir().mkpath(secondDir);
    QDir().mkpath(thirdDir);

    // --- Database, cards, groups, search --------------------------------
    CardDatabase db;
    CHECK(db.open(firstDir));
    CHECK(db.isOpen());
    CHECK(db.cardCount() == 0);

    QVariantMap card;
    card.insert(QStringLiteral("store"), QStringLiteral("Grocery Store"));
    card.insert(QStringLiteral("note"), QStringLiteral("Quite necessary, \"really\"\nSecond line"));
    card.insert(QStringLiteral("cardId"), QStringLiteral("dhd"));
    card.insert(QStringLiteral("barcodeType"), QStringLiteral("QR_CODE"));
    card.insert(QStringLiteral("barcodeEncoding"), QStringLiteral("ISO-8859-1"));
    card.insert(QStringLiteral("balance"), QStringLiteral("150.25"));
    card.insert(QStringLiteral("balanceType"), QStringLiteral("EUR"));
    card.insert(QStringLiteral("hasHeaderColor"), true);
    card.insert(QStringLiteral("headerColor"),
                Catima::colorIntFromColor(QColor(QStringLiteral("#123456"))));
    const int cardId = db.saveCard(card);
    CHECK(cardId > 0);
    CHECK(db.cardCount() == 1);

    const QVariantMap saved = db.card(cardId);
    CHECK(saved.value(QStringLiteral("store")).toString() == QStringLiteral("Grocery Store"));
    CHECK(saved.value(QStringLiteral("cardId")).toString() == QStringLiteral("dhd"));
    CHECK(saved.value(QStringLiteral("barcodeValue")).toString() == QStringLiteral("dhd"));
    CHECK(saved.value(QStringLiteral("balance")).toString() == QStringLiteral("150.25"));
    CHECK(saved.value(QStringLiteral("headerColorHex")).toString() == QStringLiteral("#123456"));
    CHECK(saved.value(QStringLiteral("barcodeTypeName")).toString() == QStringLiteral("QR Code"));

    CHECK(db.cards(QStringLiteral("rocery")).size() == 1);
    CHECK(db.cards(QStringLiteral("necessary")).size() == 1);
    CHECK(db.cards(QStringLiteral("absent")).isEmpty());

    CHECK(db.saveGroup(QStringLiteral("Food")));
    CHECK(db.saveGroup(QStringLiteral("Health")));
    CHECK(db.setCardGroups(cardId, QStringList() << QStringLiteral("Food")));
    CHECK(db.cardGroups(cardId) == QStringList() << QStringLiteral("Food"));
    CHECK(db.groups().size() == 2);
    CHECK(db.cards(QString(), QStringLiteral("Food")).size() == 1);
    CHECK(db.cards(QString(), QStringLiteral("Health")).isEmpty());
    CHECK(db.groupCardCount(QStringLiteral("Food")) == 1);

    // Default colour parity with Catima's LetterBitmap.
    CHECK(db.defaultColorHex(QStringLiteral("Grocery Store")) == QStringLiteral("#67bf74"));

    // --- Update, star and archive ----------------------------------------
    QVariantMap updated = saved;
    updated.insert(QStringLiteral("store"), QStringLiteral("Grocery Store, updated"));
    CHECK(db.saveCard(updated) == cardId);
    CHECK(db.card(cardId).value(QStringLiteral("store")).toString()
          == QStringLiteral("Grocery Store, updated"));
    CHECK(db.setStar(cardId, true));
    CHECK(db.card(cardId).value(QStringLiteral("starStatus")).toInt() == 1);
    CHECK(db.setArchived(cardId, true));
    CHECK(db.card(cardId).value(QStringLiteral("archiveStatus")).toInt() == 1);
    CHECK(db.setArchived(cardId, false));
    updated.insert(QStringLiteral("store"), QStringLiteral("Grocery Store"));
    CHECK(db.saveCard(updated) == cardId);

    // --- Images ----------------------------------------------------------
    QImage image(40, 20, QImage::Format_ARGB32);
    image.fill(QColor(QStringLiteral("#ff0000")));
    const QString imageSource = temp.path() + QStringLiteral("/front.png");
    CHECK(image.save(imageSource, "PNG"));
    CHECK(db.setImage(cardId, QStringLiteral("front"), imageSource));
    CHECK(!db.imagePath(cardId, QStringLiteral("front")).isEmpty());
    CHECK(db.imageFilePath(cardId, QStringLiteral("front")).endsWith(
              QStringLiteral("card_1_front.png")));

    // --- Archive export --------------------------------------------------
    CatimaIO io(&db);
    const QString archive = temp.path() + QStringLiteral("/export.zip");
    CHECK(io.exportArchive(archive));
    CHECK(QFile::exists(archive));
    const QString keepArchive = qEnvironmentVariable("CATIMA_KEEP_ARCHIVE");
    if (!keepArchive.isEmpty()) {
        QFile::remove(keepArchive);
        QFile::copy(archive, keepArchive);
    }

    QMap<QString, QByteArray> entries;
    QString zipError;
    CHECK(Catima::ZipArchive::read(archive, &entries, &zipError));
    const QByteArray csv = entries.value(QStringLiteral("catima.csv"));
    const QString csvText = QString::fromUtf8(csv);
    CHECK(csvText.startsWith(QStringLiteral("2\r\n\r\n")));
    CHECK(csvText.contains(QStringLiteral("_id,store,note,validfrom,expiry,balance")));
    CHECK(csvText.contains(QStringLiteral("\"Quite necessary, \"\"really\"\"\nSecond line\"")));
    CHECK(csvText.contains(QStringLiteral("cardId,groupId\r\n1,Food")));
    CHECK(entries.contains(QStringLiteral("card_1_front.png")));

    // --- Archive import into a fresh database ----------------------------
    CardDatabase db2;
    CHECK(db2.open(secondDir));
    CatimaIO io2(&db2);
    CHECK(io2.importFile(archive));
    CHECK(db2.cardCount() == 1);
    const QVariantMap imported = db2.card(1);
    CHECK(imported.value(QStringLiteral("store")).toString() == QStringLiteral("Grocery Store"));
    CHECK(imported.value(QStringLiteral("note")).toString().contains(QStringLiteral("Second line")));
    CHECK(imported.value(QStringLiteral("balanceType")).toString() == QStringLiteral("EUR"));
    CHECK(imported.value(QStringLiteral("headerColorHex")).toString() == QStringLiteral("#123456"));
    CHECK(!db2.imagePath(1, QStringLiteral("front")).isEmpty());
    CHECK(db2.cardGroups(1) == QStringList() << QStringLiteral("Food"));

    // Importing the same archive twice must not duplicate the card.
    CHECK(io2.importFile(archive));
    CHECK(db2.cardCount() == 1);

    // --- Sharing URLs ----------------------------------------------------
    const QString url = io.shareUrl(cardId);
    CHECK(url.startsWith(QStringLiteral("https://catima.app/share#")));
    CHECK(url.contains(QStringLiteral("store%3DGrocery")));

    const QVariantMap parsed = io.parseShareUrl(url);
    CHECK(parsed.value(QStringLiteral("store")).toString() == QStringLiteral("Grocery Store"));
    CHECK(parsed.value(QStringLiteral("cardId")).toString() == QStringLiteral("dhd"));
    CHECK(parsed.value(QStringLiteral("note")).toString().contains(QStringLiteral("really")));
    CHECK(parsed.value(QStringLiteral("balance")).toString() == QStringLiteral("150.25"));
    CHECK(parsed.value(QStringLiteral("barcodeType")).toString() == QStringLiteral("QR_CODE"));
    CHECK(parsed.value(QStringLiteral("headerColor")).toInt()
          == Catima::colorIntFromColor(QColor(QStringLiteral("#123456"))));

    // The example from Catima's documentation.
    const QVariantMap documented = io.parseShareUrl(QStringLiteral(
            "https://catima.app/share#store%3DGrocery%2BStore%26note%3DQuite%2Bnecessary"
            "%26balance%3D150%26cardid%3Ddhd%26barcodetype%3DAZTEC"
            "%26headercolor%3D-9977996"));
    CHECK(documented.value(QStringLiteral("store")).toString() == QStringLiteral("Grocery Store"));
    CHECK(documented.value(QStringLiteral("note")).toString() == QStringLiteral("Quite necessary"));
    CHECK(documented.value(QStringLiteral("barcodeType")).toString() == QStringLiteral("AZTEC"));
    CHECK(documented.value(QStringLiteral("headerColor")).toInt() == -9977996);

    // Legacy query form.
    const QVariantMap legacy = io.parseShareUrl(QStringLiteral(
            "https://catima.app/share?store=Grocery%20Store&note=Quite%20necessary"
            "&cardid=dhd&barcodetype=AZTEC"));
    CHECK(legacy.value(QStringLiteral("store")).toString() == QStringLiteral("Grocery Store"));

    // Values containing the URL syntax characters.
    {
        QVariantMap tricky = saved;
        tricky.remove(QStringLiteral("id"));
        tricky.insert(QStringLiteral("store"), QStringLiteral("A&B = C"));
        tricky.insert(QStringLiteral("note"), QStringLiteral("x&y=z?#"));
        const int trickyId = db.saveCard(tricky);
        CHECK(trickyId > 0);
        const QVariantMap roundtrip = io.parseShareUrl(io.shareUrl(trickyId));
        CHECK(roundtrip.value(QStringLiteral("store")).toString()
              == QStringLiteral("A&B = C"));
        CHECK(roundtrip.value(QStringLiteral("note")).toString()
              == QStringLiteral("x&y=z?#"));
        CHECK(db.deleteCard(trickyId));
    }

    // Sharing URL inside a message.
    const QVariantMap inMessage = io.parseShareUrl(
            QStringLiteral("I want to share a card with you\n\nGrocery: ") + url);
    CHECK(inMessage.value(QStringLiteral("cardId")).toString() == QStringLiteral("dhd"));

    // Not a sharing URL.
    CHECK(io.parseShareUrl(QStringLiteral("https://example.com/x")).isEmpty());

    // Import through the URL path.
    CHECK(io2.importShareUrl(url) > 0);
    CHECK(db2.cardCount() == 2); // importShareUrl always creates a new card

    // --- Catima database import ------------------------------------------
    CardDatabase db3;
    CHECK(db3.open(thirdDir));
    CatimaIO io3(&db3);
    CHECK(io3.importFile(db.databasePath()));
    CHECK(db3.cardCount() == 1);
    CHECK(db3.card(1).value(QStringLiteral("store")).toString()
          == QStringLiteral("Grocery Store"));

    // --- Bare CSV v1 import ----------------------------------------------
    const QString v1Path = temp.path() + QStringLiteral("/v1.csv");
    writeFile(v1Path, QByteArray(
            "_id,store,note,validfrom,expiry,balance,balancetype,cardid,"
            "barcodeid,barcodetype,barcodeencoding,headercolor,starstatus,lastused,archive\n"
            "9,Bakery,,,,\"0\",,abc,,CODE_128,ISO-8859-1,-16766866,1,1700000000,0\n"));
    CardDatabase db4;
    CHECK(db4.open(temp.path() + QStringLiteral("/fourth")));
    CatimaIO io4(&db4);
    if (!io4.importFile(v1Path)) QTextStream(stderr) << "V1 import error: " << io4.lastError() << "\n";
    CHECK(io4.importFile(v1Path));
    CHECK(db4.cardCount() == 1);
    const QVariantMap bakery = db4.card(9);
    CHECK(bakery.value(QStringLiteral("store")).toString() == QStringLiteral("Bakery"));
    CHECK(bakery.value(QStringLiteral("barcodeType")).toString() == QStringLiteral("CODE_128"));
    CHECK(bakery.value(QStringLiteral("starStatus")).toInt() == 1);
    CHECK(bakery.value(QStringLiteral("headerColorHex")).toString() == QStringLiteral("#00286e"));
    Q_UNUSED(readFile);


    // --- Migration of an old Catima database ------------------------------
    {
        const QString oldDir = temp.path() + QStringLiteral("/old");
        QDir().mkpath(oldDir);
        {
            QSqlDatabase oldDb = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                           QStringLiteral("legacy"));
            oldDb.setDatabaseName(oldDir + QStringLiteral("/Catima.db"));
            CHECK(oldDb.open());
            QSqlQuery query(oldDb);
            CHECK(query.exec(QStringLiteral(
                    "CREATE TABLE cards(_id INTEGER primary key autoincrement,"
                    " store TEXT not null, cardid TEXT not null, barcodetype TEXT not null)")));
            CHECK(query.exec(QStringLiteral(
                    "INSERT INTO cards(store, cardid, barcodetype)"
                    " VALUES('Old Shop', 'OLD1', '')")));
            CHECK(query.exec(QStringLiteral("PRAGMA user_version=1")));
            oldDb.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("legacy"));

        CardDatabase migrated;
        CHECK(migrated.open(oldDir));
        CHECK(migrated.cardCount() == 1);
        const QVariantMap oldCard = migrated.card(1);
        CHECK(oldCard.value(QStringLiteral("store")).toString()
              == QStringLiteral("Old Shop"));
        CHECK(oldCard.value(QStringLiteral("note")).toString().isEmpty());
        CHECK(oldCard.value(QStringLiteral("barcodeEncoding")).toString()
              == QStringLiteral("ISO-8859-1"));
        QVariantMap newCard;
        newCard.insert(QStringLiteral("store"), QStringLiteral("After migration"));
        newCard.insert(QStringLiteral("cardId"), QStringLiteral("MIGRATED"));
        CHECK(migrated.saveCard(newCard) > 0);
        CHECK(migrated.saveGroup(QStringLiteral("Imported")));
    }

    QTextStream(stdout) << (failures == 0 ? "ALL TESTS PASSED" : "FAILURES") << "\n";
    return failures == 0 ? 0 : 1;
}
