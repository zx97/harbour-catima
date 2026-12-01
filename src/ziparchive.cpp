/*
 * Minimal ZIP reader/writer.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "ziparchive.h"

#include <QFile>
#include <QFileInfo>
#include <QtEndian>

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/sha.h>

#include <cstring>

#include <zlib.h>

namespace {

struct ZipEntryInfo
{
    quint16 method = 0;
    quint16 actualMethod = 0;
    quint16 flags = 0;
    quint32 crc = 0;
    quint32 compressedSize = 0;
    quint32 uncompressedSize = 0;
    quint32 localOffset = 0;
    int aesStrength = 0;
};

quint16 readU16(const QByteArray &data, int offset)
{
    if (offset < 0 || offset + 2 > data.size()) {
        return 0;
    }
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar *>(data.constData() + offset));
}

quint32 readU32(const QByteArray &data, int offset)
{
    if (offset < 0 || offset + 4 > data.size()) {
        return 0;
    }
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(data.constData() + offset));
}

void appendU16(QByteArray *data, quint16 value)
{
    uchar buffer[2];
    qToLittleEndian<quint16>(value, buffer);
    data->append(reinterpret_cast<const char *>(buffer), 2);
}

void appendU32(QByteArray *data, quint32 value)
{
    uchar buffer[4];
    qToLittleEndian<quint32>(value, buffer);
    data->append(reinterpret_cast<const char *>(buffer), 4);
}

QByteArray rawDeflate(const QByteArray &input)
{
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8,
                     Z_DEFAULT_STRATEGY) != Z_OK) {
        return QByteArray();
    }

    QByteArray output;
    output.resize(static_cast<int>(deflateBound(&stream, static_cast<uLong>(input.size()))));
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    stream.avail_in = static_cast<uInt>(input.size());
    stream.next_out = reinterpret_cast<Bytef *>(output.data());
    stream.avail_out = static_cast<uInt>(output.size());

    const int result = deflate(&stream, Z_FINISH);
    const int written = static_cast<int>(stream.total_out);
    deflateEnd(&stream);

    if (result != Z_STREAM_END) {
        return QByteArray();
    }
    output.resize(written);
    return output;
}

QByteArray rawInflate(const QByteArray &input, int expectedSize)
{
    if (expectedSize < 0) {
        return QByteArray();
    }
    QByteArray output;
    output.resize(expectedSize);

    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
        return QByteArray();
    }

    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(input.constData()));
    stream.avail_in = static_cast<uInt>(input.size());
    stream.next_out = reinterpret_cast<Bytef *>(output.data());
    stream.avail_out = static_cast<uInt>(output.size());

    const int result = inflate(&stream, Z_FINISH);
    const int written = static_cast<int>(stream.total_out);
    inflateEnd(&stream);

    if (result != Z_STREAM_END && !(result == Z_OK && written == expectedSize)) {
        return QByteArray();
    }
    output.resize(written);
    return output;
}

quint32 crcOf(const QByteArray &data)
{
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, reinterpret_cast<const Bytef *>(data.constData()),
                static_cast<uInt>(data.size()));
    return static_cast<quint32>(crc);
}

QString baseName(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash >= 0 ? path.mid(slash + 1) : path;
}

bool aesCtrDecrypt(const QByteArray &key, const QByteArray &ciphertext, QByteArray *plain)
{
    const EVP_CIPHER *cipher = nullptr;
    if (key.size() == 16) {
        cipher = EVP_aes_128_ecb();
    } else if (key.size() == 24) {
        cipher = EVP_aes_192_ecb();
    } else if (key.size() == 32) {
        cipher = EVP_aes_256_ecb();
    } else {
        return false;
    }

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) {
        return false;
    }

    bool ok = EVP_EncryptInit_ex(ctx, cipher, nullptr,
                                 reinterpret_cast<const unsigned char *>(key.constData()),
                                 nullptr) == 1;
    if (ok) {
        ok = EVP_CIPHER_CTX_set_padding(ctx, 0) == 1;
    }

    plain->resize(ciphertext.size());
    unsigned char counter[16] = { 0 };
    counter[0] = 1; // WinZip AES starts its little-endian counter at 1

    const int chunkBlocks = 4096;
    QByteArray counters(chunkBlocks * 16, 0);
    QByteArray keystream(chunkBlocks * 16, 0);
    int offset = 0;
    while (ok && offset < ciphertext.size()) {
        const int remaining = ciphertext.size() - offset;
        const int blocks = qMin(chunkBlocks, (remaining + 15) / 16);
        for (int b = 0; b < blocks; ++b) {
            memcpy(counters.data() + b * 16, counter, 16);
            for (int i = 0; i < 16; ++i) {
                if (++counter[i] != 0) {
                    break;
                }
            }
        }

        int outLength = 0;
        ok = EVP_EncryptUpdate(ctx,
                               reinterpret_cast<unsigned char *>(keystream.data()),
                               &outLength,
                               reinterpret_cast<const unsigned char *>(counters.constData()),
                               blocks * 16) == 1
                && outLength == blocks * 16;
        if (!ok) {
            break;
        }

        const int count = qMin(remaining, blocks * 16);
        for (int i = 0; i < count; ++i) {
            plain->data()[offset + i] = ciphertext.at(offset + i) ^ keystream.at(i);
        }
        offset += count;
    }

    EVP_CIPHER_CTX_free(ctx);
    return ok;
}

bool winZipAesDecrypt(const QByteArray &payload, int strength, const QString &password,
                      QByteArray *compressed, QString *error)
{
    int saltSize = 0;
    int keyLength = 0;
    switch (strength) {
    case 1:
        saltSize = 8;
        keyLength = 16;
        break;
    case 2:
        saltSize = 12;
        keyLength = 24;
        break;
    case 3:
        saltSize = 16;
        keyLength = 32;
        break;
    default:
        if (error) {
            *error = QStringLiteral("Unsupported AES strength in ZIP archive");
        }
        return false;
    }

    if (payload.size() < saltSize + 2 + 10) {
        if (error) {
            *error = QStringLiteral("Truncated encrypted ZIP entry");
        }
        return false;
    }

    const QByteArray salt = payload.left(saltSize);
    const QByteArray passwordVerifier = payload.mid(saltSize, 2);
    const QByteArray ciphertext = payload.mid(saltSize + 2,
                                              payload.size() - saltSize - 2 - 10);
    const QByteArray authCode = payload.right(10);
    const QByteArray pass = password.toUtf8();

    QByteArray derived(keyLength * 2 + 2, 0);
    if (PKCS5_PBKDF2_HMAC(pass.constData(), pass.size(),
                          reinterpret_cast<const unsigned char *>(salt.constData()),
                          saltSize, 1000, EVP_sha1(), derived.size(),
                          reinterpret_cast<unsigned char *>(derived.data())) != 1) {
        if (error) {
            *error = QStringLiteral("Cannot derive the ZIP password key");
        }
        return false;
    }

    if (derived.mid(keyLength * 2, 2) != passwordVerifier) {
        if (error) {
            *error = QStringLiteral("Wrong password for this ZIP archive");
        }
        return false;
    }

    unsigned char mac[EVP_MAX_MD_SIZE];
    unsigned int macLength = 0;
    HMAC(EVP_sha1(),
         derived.constData() + keyLength, keyLength,
         reinterpret_cast<const unsigned char *>(ciphertext.constData()),
         ciphertext.size(), mac, &macLength);
    if (macLength < 10
            || memcmp(mac, authCode.constData(), 10) != 0) {
        if (error) {
            *error = QStringLiteral("Wrong password or corrupt ZIP archive");
        }
        return false;
    }

    if (!aesCtrDecrypt(derived.left(keyLength), ciphertext, compressed)) {
        if (error) {
            *error = QStringLiteral("Cannot decrypt ZIP entry");
        }
        return false;
    }
    return true;
}

} // namespace

namespace Catima {

bool ZipArchive::read(const QString &path, QMap<QString, QByteArray> *entries,
                      QString *error, const QString &password)
{
    entries->clear();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("Cannot open %1").arg(path);
        }
        return false;
    }
    const QByteArray archive = file.readAll();
    file.close();

    // Find the end-of-central-directory record, scanning backwards.
    int eocd = -1;
    const int start = qMax(0, archive.size() - 65557);
    for (int i = archive.size() - 22; i >= start; --i) {
        if (readU32(archive, i) == 0x06054b50u) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) {
        if (error) {
            *error = QStringLiteral("Not a ZIP archive");
        }
        return false;
    }

    const quint16 count = readU16(archive, eocd + 10);
    const quint32 centralOffset = readU32(archive, eocd + 16);
    int cursor = static_cast<int>(centralOffset);
    if (cursor < 0 || cursor >= archive.size()) {
        if (error) {
            *error = QStringLiteral("Corrupt ZIP central directory");
        }
        return false;
    }

    QMap<QString, ZipEntryInfo> infos;
    for (int i = 0; i < count; ++i) {
        if (readU32(archive, cursor) != 0x02014b50u) {
            if (error) {
                *error = QStringLiteral("Corrupt ZIP entry");
            }
            return false;
        }
        ZipEntryInfo info;
        info.flags = readU16(archive, cursor + 8);
        info.method = readU16(archive, cursor + 10);
        info.actualMethod = info.method;
        info.crc = readU32(archive, cursor + 16);
        info.compressedSize = readU32(archive, cursor + 20);
        info.uncompressedSize = readU32(archive, cursor + 24);
        const quint16 nameLength = readU16(archive, cursor + 28);
        const quint16 extraLength = readU16(archive, cursor + 30);
        const quint16 commentLength = readU16(archive, cursor + 32);
        info.localOffset = readU32(archive, cursor + 42);

        // WinZip AES puts its metadata in the 0x9901 extra field.
        const QByteArray extra = archive.mid(cursor + 46 + nameLength, extraLength);
        int extraPos = 0;
        while (extraPos + 4 <= extra.size()) {
            const quint16 extraId = readU16(extra, extraPos);
            const quint16 extraSize = readU16(extra, extraPos + 2);
            if (extraId == 0x9901 && extraSize >= 7
                    && extraPos + 4 + extraSize <= extra.size()) {
                info.aesStrength = static_cast<quint8>(extra.at(extraPos + 8));
                info.actualMethod = readU16(extra, extraPos + 9);
            }
            extraPos += 4 + extraSize;
        }

        if (info.flags & 0x0001) {
            if (password.isEmpty()) {
                if (error) {
                    *error = QStringLiteral("This ZIP is password-protected. "
                                            "A password is required.");
                }
                return false;
            }
            if (info.method != 99 || info.aesStrength == 0) {
                if (error) {
                    *error = QStringLiteral("Unsupported ZIP encryption. "
                                            "Only AES-protected archives can be imported.");
                }
                return false;
            }
        }

        if (info.compressedSize == 0xffffffffu || info.uncompressedSize == 0xffffffffu
                || info.localOffset == 0xffffffffu) {
            if (error) {
                *error = QStringLiteral("ZIP64 archives are not supported");
            }
            return false;
        }

        const QString name = QString::fromUtf8(archive.mid(cursor + 46, nameLength));
        infos.insert(name, info);
        cursor += 46 + nameLength + extraLength + commentLength;
    }

    for (QMap<QString, ZipEntryInfo>::const_iterator it = infos.constBegin();
         it != infos.constEnd(); ++it) {
        const ZipEntryInfo info = it.value();
        const int local = static_cast<int>(info.localOffset);
        if (local < 0 || readU32(archive, local) != 0x04034b50u) {
            if (error) {
                *error = QStringLiteral("Corrupt ZIP local header");
            }
            return false;
        }
        const quint16 nameLength = readU16(archive, local + 26);
        const quint16 extraLength = readU16(archive, local + 28);
        const int dataOffset = local + 30 + nameLength + extraLength;
        if (dataOffset < 0 || dataOffset + static_cast<int>(info.compressedSize) > archive.size()) {
            if (error) {
                *error = QStringLiteral("Truncated ZIP entry");
            }
            return false;
        }

        QByteArray compressed = archive.mid(dataOffset, static_cast<int>(info.compressedSize));
        if (info.flags & 0x0001) {
            QByteArray decrypted;
            if (!winZipAesDecrypt(compressed, info.aesStrength, password,
                                  &decrypted, error)) {
                return false;
            }
            compressed = decrypted;
        }

        QByteArray data;
        if (info.actualMethod == 0) {
            data = compressed.left(static_cast<int>(info.uncompressedSize));
        } else if (info.actualMethod == 8) {
            data = rawInflate(compressed, static_cast<int>(info.uncompressedSize));
            if (data.isNull()) {
                if (error) {
                    *error = QStringLiteral("Cannot inflate ZIP entry %1").arg(it.key());
                }
                return false;
            }
        } else {
            if (error) {
                *error = QStringLiteral("Unsupported ZIP compression method %1").arg(info.actualMethod);
            }
            return false;
        }

        if (!(info.flags & 0x0001) && crcOf(data) != info.crc) {
            if (error) {
                *error = QStringLiteral("CRC mismatch in ZIP entry %1").arg(it.key());
            }
            return false;
        }

        if (!it.key().endsWith(QLatin1Char('/'))) {
            entries->insert(baseName(it.key()), data);
        }
    }

    return true;
}

bool ZipArchive::write(const QString &path, const QMap<QString, QByteArray> &entries, QString *error)
{
    QByteArray archive;
    QByteArray central;

    for (QMap<QString, QByteArray>::const_iterator it = entries.constBegin();
         it != entries.constEnd(); ++it) {
        const QByteArray name = it.key().toUtf8();
        const QByteArray data = it.value();
        const quint32 crc = crcOf(data);
        QByteArray compressed = rawDeflate(data);
        quint16 method = 8;
        if (compressed.isNull() || compressed.size() >= data.size()) {
            compressed = data;
            method = 0;
        }

        const quint32 offset = static_cast<quint32>(archive.size());

        // Local file header
        appendU32(&archive, 0x04034b50u);
        appendU16(&archive, 20);
        appendU16(&archive, 0x0800); // UTF-8 names
        appendU16(&archive, method);
        appendU16(&archive, 0); // time
        appendU16(&archive, 0x0021); // 1980-01-01
        appendU32(&archive, crc);
        appendU32(&archive, static_cast<quint32>(compressed.size()));
        appendU32(&archive, static_cast<quint32>(data.size()));
        appendU16(&archive, static_cast<quint16>(name.size()));
        appendU16(&archive, 0);
        archive.append(name);
        archive.append(compressed);

        // Central directory entry
        appendU32(&central, 0x02014b50u);
        appendU16(&central, 20);
        appendU16(&central, 20);
        appendU16(&central, 0x0800);
        appendU16(&central, method);
        appendU16(&central, 0);
        appendU16(&central, 0x0021);
        appendU32(&central, crc);
        appendU32(&central, static_cast<quint32>(compressed.size()));
        appendU32(&central, static_cast<quint32>(data.size()));
        appendU16(&central, static_cast<quint16>(name.size()));
        appendU16(&central, 0);
        appendU16(&central, 0);
        appendU16(&central, 0);
        appendU16(&central, 0);
        appendU32(&central, 0);
        appendU32(&central, offset);
        central.append(name);
    }

    const quint32 centralOffset = static_cast<quint32>(archive.size());
    archive.append(central);

    appendU32(&archive, 0x06054b50u);
    appendU16(&archive, 0);
    appendU16(&archive, 0);
    appendU16(&archive, static_cast<quint16>(entries.size()));
    appendU16(&archive, static_cast<quint16>(entries.size()));
    appendU32(&archive, static_cast<quint32>(central.size()));
    appendU32(&archive, centralOffset);
    appendU16(&archive, 0);

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = QStringLiteral("Cannot write %1").arg(path);
        }
        return false;
    }
    const qint64 written = file.write(archive);
    file.close();
    if (written != archive.size()) {
        if (error) {
            *error = QStringLiteral("Short write on %1").arg(path);
        }
        return false;
    }
    return true;
}

} // namespace Catima
