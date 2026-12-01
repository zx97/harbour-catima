/*
 * SQLite storage layer.
 *
 * Uses the exact schema of Catima (Android) so a Catima database file
 * can be opened without conversion. Schema version 20.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_CARDDATABASE_H
#define HARBOUR_CATIMA_CARDDATABASE_H

#include "card.h"

#include <QHash>
#include <QObject>
#include <QPair>
#include <QStringList>
#include <QVariantList>

class QSqlDatabase;

class CardDatabase : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    enum ArchiveFilter {
        AllCards = 0,
        Unarchived = 1,
        Archived = 2
    };

    explicit CardDatabase(QObject *parent = nullptr);
    ~CardDatabase();

    bool open(const QString &dataDir = QString());
    Q_INVOKABLE bool isOpen() const;
    Q_INVOKABLE QString databasePath() const;
    Q_INVOKABLE QString dataDir() const;
    Q_INVOKABLE QString lastError() const;
    int revision() const { return m_revision; }

    // Reading
    Q_INVOKABLE QVariantList cards(const QString &filter = QString(),
                                   const QString &group = QString(),
                                   int archiveFilter = Unarchived,
                                   const QString &order = QStringLiteral("alpha"),
                                   bool ascending = true) const;
    Q_INVOKABLE QVariantMap card(int id) const;
    Q_INVOKABLE int cardCount() const;
    Q_INVOKABLE QVariantList groups() const;
    Q_INVOKABLE QStringList cardGroups(int cardId) const;
    Q_INVOKABLE int groupCardCount(const QString &group) const;
    Q_INVOKABLE QStringList barcodeFormats() const;
    Q_INVOKABLE QString barcodePrettyName(const QString &format) const;
    Q_INVOKABLE QString defaultColorHex(const QString &store) const;

    // Writing
    Q_INVOKABLE int saveCard(const QVariantMap &card);
    Q_INVOKABLE bool deleteCard(int id);
    Q_INVOKABLE bool setStar(int id, bool starred);
    Q_INVOKABLE bool setArchived(int id, bool archived);
    Q_INVOKABLE void markUsed(int id);

    // Groups
    Q_INVOKABLE bool saveGroup(const QString &id, int order = 0);
    Q_INVOKABLE bool renameGroup(const QString &oldId, const QString &newId);
    Q_INVOKABLE bool deleteGroup(const QString &id);
    Q_INVOKABLE bool setCardGroups(int cardId, const QStringList &groupIds);

    // Card images (front/back/icon) stored next to the database.
    Q_INVOKABLE QString imagePath(int cardId, const QString &side) const;
    Q_INVOKABLE QString imageFilePath(int cardId, const QString &side) const;
    Q_INVOKABLE bool setImage(int cardId, const QString &side, const QString &sourcePath);
    bool setImageData(int cardId, const QString &side, const QByteArray &data,
                      bool notify = true);
    Q_INVOKABLE bool removeImage(int cardId, const QString &side);

    // Web link the "icon" image was downloaded from. It lives in a sidecar
    // file next to the PNG, so the Catima schema stays untouched.
    Q_INVOKABLE QString iconUrl(int cardId) const;
    Q_INVOKABLE bool setIconUrl(int cardId, const QString &url);

    // Used by CatimaIO (import/export and Catima database import).
    QList<Catima::Card> allCards() const;
    QStringList allGroupIds() const;
    QList<QPair<int, QString> > allCardGroupLinks() const;
    bool mergeImport(const QList<Catima::Card> &cards,
                     const QStringList &groups,
                     const QList<QPair<int, QString> > &links,
                     QHash<int, int> *idMap,
                     QString *error);
    bool insertCardWithId(Catima::Card card, int explicitId, int *resultId, QString *error);
    bool rebuildSearchIndex(QString *error);
    void notifyChanged();

signals:
    void changed();
    void error(const QString &message);

private:
    bool createSchema(QString *error);
    bool migrateSchema(int fromVersion, QString *error);
    bool tableExists(const QString &name) const;
    QStringList tableColumns(const QString &name) const;
    bool createTables(QString *error);
    bool ensureSearchTable();
    bool updateSearchEntry(int id, const QString &store, const QString &note, QString *error);
    bool removeSearchEntry(int id);
    bool exists(int id) const;
    QString imageFileName(int cardId, const QString &side) const;
    QString iconUrlFileName(int cardId) const;
    void migrateLegacyData(const QString &targetDir);
    QVariant nullIfEmpty(const QString &value) const;

    QSqlDatabase *m_db;
    QString m_connectionName;
    QString m_dataDir;
    QString m_lastError;
    bool m_hasFts;
    int m_revision;
};

#endif // HARBOUR_CATIMA_CARDDATABASE_H
