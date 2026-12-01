/*
 * Catima interoperability: CSV v2, ZIP archive, Catima database and
 * card sharing URLs.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_CATIMAIO_H
#define HARBOUR_CATIMA_CATIMAIO_H

#include "card.h"

#include <QList>
#include <QObject>
#include <QPair>
#include <QVariantMap>

class CardDatabase;

class CatimaIO : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)
    Q_PROPERTY(bool passwordRequired READ passwordRequired NOTIFY passwordRequiredChanged)

public:
    explicit CatimaIO(CardDatabase *database, QObject *parent = nullptr);

    QString lastError() const { return m_lastError; }
    QString lastMessage() const { return m_lastMessage; }
    bool passwordRequired() const { return m_passwordRequired; }

    // Auto-detects Catima ZIP, bare CSV or a Catima SQLite database.
    Q_INVOKABLE bool importFile(const QString &path);
    Q_INVOKABLE bool importFileWithPassword(const QString &path, const QString &password);
    Q_INVOKABLE bool exportArchive(const QString &path);

    // Returns a card map (id = -1) suitable for the edit page, or an empty
    // map when the URL is not a Catima sharing URL.
    Q_INVOKABLE QVariantMap parseShareUrl(const QString &text);
    Q_INVOKABLE int importShareUrl(const QString &text);
    Q_INVOKABLE QString shareUrl(int cardId);
    Q_INVOKABLE bool exportShareUrlToFile(int cardId, const QString &path);

    Q_INVOKABLE QString csvForCard(int cardId);

signals:
    void lastErrorChanged();
    void lastMessageChanged();
    void passwordRequiredChanged();
    void importFinished(bool success, const QString &message);
    void exportFinished(bool success, const QString &message);

private:
    bool importArchive(const QString &path, const QString &password);
    bool importCsvText(const QString &path);
    bool importDatabase(const QString &path);
    bool importCsvContent(const QByteArray &content, QList<Catima::Card> *cards,
                          QStringList *groups, QList<QPair<int, QString> > *links,
                          QString *error) const;
    QByteArray buildCsv() const;
    void setError(const QString &error);
    void setMessage(const QString &message);
    void setPasswordRequired(bool required);

    CardDatabase *m_db;
    QString m_lastError;
    QString m_lastMessage;
    bool m_passwordRequired = false;
};

#endif // HARBOUR_CATIMA_CATIMAIO_H
