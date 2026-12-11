// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>

namespace PandaManager {

struct NativeAudioTags {
    QString    title;
    QString    artist;
    QString    album;
    int        sampleRate = 0;
    int        channels   = 0;
    QByteArray coverArt;
};

/// Zero-dependency pure C++20/Qt6 media tag & embedded preview reader.
/// Replaces external TagLib, LibRaw, and FFmpeg C libraries.
class NativeMediaReader {
public:
    static NativeAudioTags readAudioTags(const QString& filePath);
    static QByteArray extractCoverArt(const QString& filePath);
    static QImage extractRawPreview(const QString& filePath, int maxDim = 1600);
};

} // namespace PandaManager
