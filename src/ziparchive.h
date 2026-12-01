/*
 * Minimal ZIP reader/writer (stored + raw deflate) used for the Catima
 * export archive. Only the subset needed by catima.csv and PNG images.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef HARBOUR_CATIMA_ZIPARCHIVE_H
#define HARBOUR_CATIMA_ZIPARCHIVE_H

#include <QByteArray>
#include <QMap>
#include <QString>

namespace Catima {

class ZipArchive
{
public:
    // Reads a ZIP from disk. Entry names are returned without their
    // directory part that some Android file pickers add.
    static bool read(const QString &path, QMap<QString, QByteArray> *entries,
                     QString *error, const QString &password = QString());

    // Writes a ZIP with known sizes (no data descriptors).
    static bool write(const QString &path, const QMap<QString, QByteArray> &entries, QString *error);
};

} // namespace Catima

#endif // HARBOUR_CATIMA_ZIPARCHIVE_H
