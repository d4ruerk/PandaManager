// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "NativeMediaReader.hpp"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QtEndian>
#include <algorithm>

namespace PandaManager {

namespace {

quint32 readSyncSafe32(const uchar* p)
{
    return (static_cast<quint32>(p[0] & 0x7Fu) << 21)
         | (static_cast<quint32>(p[1] & 0x7Fu) << 14)
         | (static_cast<quint32>(p[2] & 0x7Fu) << 7)
         |  static_cast<quint32>(p[3] & 0x7Fu);
}

quint32 readBE32(const uchar* p)
{
    return (static_cast<quint32>(p[0]) << 24)
         | (static_cast<quint32>(p[1]) << 16)
         | (static_cast<quint32>(p[2]) << 8)
         |  static_cast<quint32>(p[3]);
}

quint32 readLE32(const uchar* p)
{
    return  static_cast<quint32>(p[0])
         | (static_cast<quint32>(p[1]) << 8)
         | (static_cast<quint32>(p[2]) << 16)
         | (static_cast<quint32>(p[3]) << 24);
}

QString decodeId3Text(const QByteArray& payload)
{
    if (payload.isEmpty()) {
        return {};
    }
    const uchar enc = static_cast<uchar>(payload.at(0));
    const QByteArray body = payload.mid(1);
    if (enc == 0) {
        return QString::fromLatin1(body).trimmed();
    }
    if (enc == 3) {
        return QString::fromUtf8(body).trimmed();
    }
    if (enc == 1 || enc == 2) {
        // UTF-16 (with or without BOM)
        const bool hasBom = body.size() >= 2
            && ((static_cast<uchar>(body[0]) == 0xFF && static_cast<uchar>(body[1]) == 0xFE)
             || (static_cast<uchar>(body[0]) == 0xFE && static_cast<uchar>(body[1]) == 0xFF));
        const bool bigEndian = (enc == 2)
            || (hasBom && static_cast<uchar>(body[0]) == 0xFE && static_cast<uchar>(body[1]) == 0xFF);
        const qsizetype start = hasBom ? 2 : 0;
        QString out;
        for (qsizetype i = start; i + 1 < body.size(); i += 2) {
            const uchar b0 = static_cast<uchar>(body[i]);
            const uchar b1 = static_cast<uchar>(body[i + 1]);
            const char16_t ch = bigEndian
                ? static_cast<char16_t>((b0 << 8) | b1)
                : static_cast<char16_t>((b1 << 8) | b0);
            if (ch == 0) break;
            out.append(QChar(ch));
        }
        return out.trimmed();
    }
    return QString::fromUtf8(body).trimmed();
}

void parseId3v2(const QByteArray& data, NativeAudioTags& out)
{
    if (data.size() < 10 || !data.startsWith("ID3")) {
        return;
    }
    const int major = static_cast<uchar>(data.at(3));
    if (major < 3 || major > 4) {
        return;
    }
    const quint32 tagSize = readSyncSafe32(reinterpret_cast<const uchar*>(data.constData() + 6));
    const qsizetype end = qMin<qsizetype>(data.size(), 10 + static_cast<qsizetype>(tagSize));

    qsizetype pos = 10;
    while (pos + 10 <= end) {
        const char* f = data.constData() + pos;
        if (f[0] == '\0') break;
        const QByteArray frameId(f, 4);
        const quint32 frameSize = (major == 4)
            ? readSyncSafe32(reinterpret_cast<const uchar*>(f + 4))
            : readBE32(reinterpret_cast<const uchar*>(f + 4));
        pos += 10;
        if (frameSize == 0 || pos + static_cast<qsizetype>(frameSize) > end) {
            break;
        }
        const QByteArray payload = data.mid(pos, static_cast<qsizetype>(frameSize));
        pos += static_cast<qsizetype>(frameSize);

        if (frameId == "TIT2" && out.title.isEmpty()) {
            out.title = decodeId3Text(payload);
        } else if (frameId == "TPE1" && out.artist.isEmpty()) {
            out.artist = decodeId3Text(payload);
        } else if (frameId == "TALB" && out.album.isEmpty()) {
            out.album = decodeId3Text(payload);
        } else if (frameId == "APIC" && out.coverArt.isEmpty() && payload.size() > 12) {
            const uchar enc = static_cast<uchar>(payload.at(0));
            const qsizetype mimeEnd = payload.indexOf('\0', 1);
            if (mimeEnd > 0 && mimeEnd + 2 < payload.size()) {
                qsizetype descPos = mimeEnd + 2; // skip null + picture type
                qsizetype imgStart = -1;
                if (enc == 1 || enc == 2) {
                    while (descPos + 1 < payload.size()) {
                        if (payload[descPos] == '\0' && payload[descPos + 1] == '\0') {
                            imgStart = descPos + 2;
                            break;
                        }
                        descPos += 2;
                    }
                } else {
                    const qsizetype dEnd = payload.indexOf('\0', descPos);
                    if (dEnd >= 0) imgStart = dEnd + 1;
                }
                if (imgStart > 0 && imgStart < payload.size()) {
                    out.coverArt = payload.mid(imgStart);
                }
            }
        }
    }
}

void parseVorbisComments(const QByteArray& block, NativeAudioTags& out)
{
    if (block.size() < 8) return;
    const uchar* p = reinterpret_cast<const uchar*>(block.constData());
    const quint32 vendorLen = readLE32(p);
    qsizetype pos = 4 + static_cast<qsizetype>(vendorLen);
    if (pos + 4 > block.size()) return;
    const quint32 count = readLE32(p + pos);
    pos += 4;

    for (quint32 i = 0; i < count && pos + 4 <= block.size(); ++i) {
        const quint32 len = readLE32(p + pos);
        pos += 4;
        if (pos + static_cast<qsizetype>(len) > block.size()) break;
        const QString entry = QString::fromUtf8(block.constData() + pos, static_cast<int>(len));
        pos += static_cast<qsizetype>(len);
        const qsizetype eq = entry.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        const QString key = entry.left(eq).toUpper();
        const QString val = entry.mid(eq + 1).trimmed();
        if (key == QLatin1String("TITLE") && out.title.isEmpty()) out.title = val;
        else if (key == QLatin1String("ARTIST") && out.artist.isEmpty()) out.artist = val;
        else if (key == QLatin1String("ALBUM") && out.album.isEmpty()) out.album = val;
    }
}

void parseFlac(const QByteArray& data, NativeAudioTags& out)
{
    if (data.size() < 8 || !data.startsWith("fLaC")) return;
    qsizetype pos = 4;
    while (pos + 4 <= data.size()) {
        const uchar* h = reinterpret_cast<const uchar*>(data.constData() + pos);
        const bool isLast = (h[0] & 0x80u) != 0;
        const int type = h[0] & 0x7Fu;
        const quint32 len = (static_cast<quint32>(h[1]) << 16)
                          | (static_cast<quint32>(h[2]) << 8)
                          |  static_cast<quint32>(h[3]);
        pos += 4;
        if (pos + static_cast<qsizetype>(len) > data.size()) break;
        const QByteArray block = data.mid(pos, static_cast<qsizetype>(len));
        pos += static_cast<qsizetype>(len);

        if (type == 0 && block.size() >= 18) { // STREAMINFO
            const uchar* s = reinterpret_cast<const uchar*>(block.constData());
            out.sampleRate = static_cast<int>((static_cast<quint32>(s[10]) << 12)
                                            | (static_cast<quint32>(s[11]) << 4)
                                            | ((static_cast<quint32>(s[12]) >> 4) & 0x0Fu));
            out.channels = static_cast<int>(((s[12] >> 1) & 0x07u) + 1);
        } else if (type == 4) { // VORBIS_COMMENT
            parseVorbisComments(block, out);
        } else if (type == 6 && out.coverArt.isEmpty() && block.size() > 32) { // PICTURE
            const uchar* b = reinterpret_cast<const uchar*>(block.constData());
            qsizetype p2 = 4;
            if (p2 + 4 > block.size()) continue;
            const quint32 mimeLen = readBE32(b + p2);
            p2 += 4 + static_cast<qsizetype>(mimeLen);
            if (p2 + 4 > block.size()) continue;
            const quint32 descLen = readBE32(b + p2);
            p2 += 4 + static_cast<qsizetype>(descLen) + 16; // width/height/depth/colors
            if (p2 + 4 > block.size()) continue;
            const quint32 imgLen = readBE32(b + p2);
            p2 += 4;
            if (imgLen > 0 && p2 + static_cast<qsizetype>(imgLen) <= block.size()) {
                out.coverArt = block.mid(p2, static_cast<qsizetype>(imgLen));
            }
        }
        if (isLast) break;
    }
}

void parseOggComments(const QByteArray& data, NativeAudioTags& out)
{
    const qsizetype vPos = data.indexOf("\x03vorbis");
    if (vPos >= 0) {
        parseVorbisComments(data.mid(vPos + 7), out);
        return;
    }
    const qsizetype oPos = data.indexOf("OpusTags");
    if (oPos >= 0) {
        parseVorbisComments(data.mid(oPos + 8), out);
    }
}

} // namespace

NativeAudioTags NativeMediaReader::readAudioTags(const QString& filePath)
{
    NativeAudioTags tags;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        return tags;
    }
    constexpr qint64 kMaxHeader = 4 * 1024 * 1024;
    const QByteArray head = f.read(kMaxHeader);

    if (head.startsWith("ID3")) {
        parseId3v2(head, tags);
    } else if (head.startsWith("fLaC")) {
        parseFlac(head, tags);
    } else if (head.startsWith("OggS")) {
        parseOggComments(head, tags);
    }
    return tags;
}

QByteArray NativeMediaReader::extractCoverArt(const QString& filePath)
{
    return readAudioTags(filePath).coverArt;
}

QImage NativeMediaReader::extractRawPreview(const QString& filePath, int maxDim)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    constexpr qint64 kScanLimit = 16 * 1024 * 1024;
    const QByteArray buf = f.read(kScanLimit);

    // Find the largest embedded JPEG preview (SOI = FF D8 FF, EOI = FF D9)
    QByteArray bestJpeg;
    qsizetype pos = 0;
    while (pos < buf.size() - 4) {
        const qsizetype soi = buf.indexOf("\xFF\xD8\xFF", pos);
        if (soi < 0) break;
        const qsizetype eoi = buf.indexOf("\xFF\xD9", soi + 3);
        if (eoi < 0) break;
        const qsizetype len = (eoi + 2) - soi;
        if (len > 4096 && len > bestJpeg.size()) {
            bestJpeg = buf.mid(soi, len);
        }
        pos = eoi + 2;
    }
    if (bestJpeg.isEmpty()) {
        return {};
    }

    QBuffer mem(&bestJpeg);
    mem.open(QIODevice::ReadOnly);
    QImageReader reader(&mem, "jpeg");
    reader.setAutoTransform(true);
    const QSize orig = reader.size();
    if (orig.isValid() && maxDim > 0 && (orig.width() > maxDim || orig.height() > maxDim)) {
        reader.setScaledSize(orig.scaled(QSize(maxDim, maxDim), Qt::KeepAspectRatio));
    }
    return reader.read();
}

} // namespace PandaManager
