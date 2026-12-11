// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "MediaPreviewEngine.hpp"
#include "NativeMediaReader.hpp"

#include <QFileInfo>
#include <QImageReader>
#include <QPainter>

using PandaManager::NativeAudioTags;
using PandaManager::NativeMediaReader;

static const QStringList IMAGE_EXTS = {
    "jpg","jpeg","png","webp","avif","jxl","heic","qoi","svg","tiff","tif",
    "psd","psb","exr","hdr","dds","tga"
};
static const QStringList RAW_EXTS     = {"cr2","cr3","nef","arw","raf","dng","orf","rw2"};
static const QStringList VIDEO_EXTS   = {"mp4","mkv","webm","mov","avi","bik","bk2","mxf","ts","m2ts","vob"};
static const QStringList AUDIO_EXTS   = {"mp3","flac","ogg","opus","wav","aiff","aac","alac","ape","dsf","dff","ac3","dts"};
static const QStringList TRACKER_EXTS = {"mod","xm","it","s3m","mid","midi"};

MediaPreviewEngine::MediaPreviewEngine(QObject* parent) : QObject(parent) {}

MediaPreviewEngine::MediaType MediaPreviewEngine::classify(const QString& filePath)
{
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (IMAGE_EXTS.contains(ext))   return MediaType::Image;
    if (RAW_EXTS.contains(ext))     return MediaType::RawPhoto;
    if (VIDEO_EXTS.contains(ext))   return MediaType::Video;
    if (AUDIO_EXTS.contains(ext))   return MediaType::Audio;
    if (TRACKER_EXTS.contains(ext)) return MediaType::Tracker;
    return MediaType::Unknown;
}

QPixmap MediaPreviewEngine::thumbnail(const QString& filePath, int size)
{
    const auto type = classify(filePath);
    switch (type) {
    case MediaType::Image: {
        QImageReader reader(filePath);
        reader.setAutoTransform(true);
        const QSize orig = reader.size();
        if (orig.isValid() && (orig.width() > size || orig.height() > size)) {
            reader.setScaledSize(orig.scaled(QSize(size, size), Qt::KeepAspectRatio));
        }
        const QImage img = reader.read();
        if (!img.isNull()) {
            return QPixmap::fromImage(img);
        }
        return makePlaceholder(filePath, size);
    }
    case MediaType::RawPhoto: {
        const QImage rawImg = NativeMediaReader::extractRawPreview(filePath, size);
        return rawImg.isNull() ? makePlaceholder(filePath, size) : QPixmap::fromImage(rawImg);
    }
    case MediaType::Audio: {
        const QByteArray cover = NativeMediaReader::extractCoverArt(filePath);
        if (!cover.isEmpty()) {
            QPixmap pm;
            if (pm.loadFromData(cover)) {
                return pm.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
        }
        return makePlaceholder(filePath, size);
    }
    default:
        return makePlaceholder(filePath, size);
    }
}

MediaMetadata MediaPreviewEngine::metadata(const QString& filePath)
{
    MediaMetadata m;
    m.container = QFileInfo(filePath).suffix().toUpper();
    if (classify(filePath) == MediaType::Audio) {
        const NativeAudioTags at = NativeMediaReader::readAudioTags(filePath);
        m.title      = at.title;
        m.artist     = at.artist;
        m.album      = at.album;
        m.sampleRate = at.sampleRate;
        m.channels   = at.channels;
    }
    return m;
}

QPixmap MediaPreviewEngine::makePlaceholder(const QString& filePath, int size)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setPen(Qt::gray);
    p.drawText(pm.rect(), Qt::AlignCenter, QFileInfo(filePath).suffix().toUpper());
    return pm;
}
