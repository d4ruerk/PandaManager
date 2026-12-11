// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "SafeFileOps.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUuid>

namespace PandaManager {
namespace SafeFileOps {

namespace {

bool isSelfOrSubpath(const QString& srcPath, const QString& dstPath)
{
    const QString srcClean = QDir::cleanPath(QFileInfo(srcPath).absoluteFilePath());
    const QString dstClean = QDir::cleanPath(QFileInfo(dstPath).absoluteFilePath());
    if (srcClean == dstClean) {
        return true;
    }
    return dstClean.startsWith(srcClean + QLatin1Char('/'));
}

bool streamCopyWithHash(const QString& src,
                        const QString& tmpDst,
                        bool verifyChecksum,
                        QString* errorOut)
{
    QFile inFile(src);
    if (!inFile.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = inFile.errorString();
        }
        return false;
    }

    QFile outFile(tmpDst);
    if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorOut) {
            *errorOut = outFile.errorString();
        }
        return false;
    }

    constexpr qint64 kChunkSize = 262144; // 256 KB buffer
    QByteArray buffer;
    buffer.resize(kChunkSize);

    QCryptographicHash srcHash(QCryptographicHash::Sha256);
    qint64 totalWritten = 0;

    while (!inFile.atEnd()) {
        const qint64 nRead = inFile.read(buffer.data(), kChunkSize);
        if (nRead < 0) {
            if (errorOut) {
                *errorOut = inFile.errorString();
            }
            outFile.close();
            QFile::remove(tmpDst);
            return false;
        }
        if (nRead == 0) {
            break;
        }
        if (verifyChecksum) {
            srcHash.addData(QByteArrayView(buffer.constData(), nRead));
        }
        qint64 offset = 0;
        while (offset < nRead) {
            const qint64 nWritten = outFile.write(buffer.constData() + offset, nRead - offset);
            if (nWritten <= 0) {
                if (errorOut) {
                    *errorOut = outFile.errorString();
                }
                outFile.close();
                QFile::remove(tmpDst);
                return false;
            }
            offset += nWritten;
        }
        totalWritten += nRead;
    }

    if (!outFile.flush()) {
        if (errorOut) {
            *errorOut = outFile.errorString();
        }
        outFile.close();
        QFile::remove(tmpDst);
        return false;
    }
    outFile.setPermissions(inFile.permissions());
    outFile.close();
    inFile.close();

    if (totalWritten != QFileInfo(src).size()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Size mismatch after copy");
        }
        QFile::remove(tmpDst);
        return false;
    }

    if (verifyChecksum) {
        QString verifyErr;
        const QString dstDigest = computeSha256(tmpDst, &verifyErr);
        const QString srcDigest = QString::fromLatin1(srcHash.result().toHex());
        if (dstDigest.isEmpty() || dstDigest != srcDigest) {
            if (errorOut) {
                *errorOut = verifyErr.isEmpty()
                    ? QStringLiteral("SHA-256 verification failed after copy")
                    : verifyErr;
            }
            QFile::remove(tmpDst);
            return false;
        }
    }

    return true;
}

} // namespace

bool atomicWriteFile(const QString& path, const QByteArray& data, QString* errorOut)
{
    const QFileInfo fi(path);
    if (!fi.dir().exists() && !QDir().mkpath(fi.absolutePath())) {
        if (errorOut) {
            *errorOut = QStringLiteral("Cannot create parent directory");
        }
        return false;
    }

    QSaveFile saver(path);
    saver.setDirectWriteFallback(false);
    if (!saver.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = saver.errorString();
        }
        return false;
    }

    qint64 offset = 0;
    while (offset < data.size()) {
        const qint64 written = saver.write(data.constData() + offset, data.size() - offset);
        if (written <= 0) {
            if (errorOut) {
                *errorOut = saver.errorString();
            }
            saver.cancelWriting();
            return false;
        }
        offset += written;
    }

    if (!saver.commit()) {
        if (errorOut) {
            *errorOut = saver.errorString();
        }
        return false;
    }
    return true;
}

bool safeCopyFile(const QString& src,
                  const QString& dst,
                  bool verifyChecksum,
                  QString* errorOut)
{
    const QFileInfo srcInfo(src);
    if (!srcInfo.exists() || !srcInfo.isFile()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Source file does not exist");
        }
        return false;
    }

    const QFileInfo dstInfo(dst);
    if (!dstInfo.dir().exists() && !QDir().mkpath(dstInfo.absolutePath())) {
        if (errorOut) {
            *errorOut = QStringLiteral("Cannot create destination directory");
        }
        return false;
    }

    const QString nonce = QUuid::createUuid().toString(QUuid::Id128).left(8);
    const QString tmpDst = dst + QStringLiteral(".pandamanager.") + nonce + QStringLiteral(".tmp");

    if (!streamCopyWithHash(src, tmpDst, verifyChecksum, errorOut)) {
        return false;
    }

    if (QFileInfo::exists(dst) && !QFile::remove(dst)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Cannot overwrite existing destination");
        }
        QFile::remove(tmpDst);
        return false;
    }

    if (!QFile::rename(tmpDst, dst)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Failed to commit atomic rename");
        }
        QFile::remove(tmpDst);
        return false;
    }
    return true;
}

bool safeMoveFile(const QString& src, const QString& dst, QString* errorOut)
{
    if (QDir::cleanPath(src) == QDir::cleanPath(dst)) {
        return true;
    }
    if (QFile::rename(src, dst)) {
        return true;
    }
    if (!safeCopyFile(src, dst, true, errorOut)) {
        return false;
    }
    if (!QFile::remove(src)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Copied safely, but could not remove source file");
        }
        return false;
    }
    return true;
}

bool safeCopyDir(const QString& srcDir, const QString& dstDir, QString* errorOut)
{
    if (isSelfOrSubpath(srcDir, dstDir)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Cannot copy a directory into itself");
        }
        return false;
    }

    QDir source(srcDir);
    if (!source.exists()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Source directory does not exist");
        }
        return false;
    }
    if (!QDir().mkpath(dstDir)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Cannot create destination directory");
        }
        return false;
    }

    const auto entries = source.entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo& fi : entries) {
        const QString target = dstDir + QLatin1Char('/') + fi.fileName();
        if (fi.isSymLink()) {
            const QString linkTarget = fi.symLinkTarget();
            QFile::link(linkTarget, target);
        } else if (fi.isDir()) {
            if (!safeCopyDir(fi.filePath(), target, errorOut)) {
                return false;
            }
        } else {
            if (!safeCopyFile(fi.filePath(), target, true, errorOut)) {
                return false;
            }
        }
    }
    return true;
}

bool safeMoveDir(const QString& srcDir, const QString& dstDir, QString* errorOut)
{
    if (isSelfOrSubpath(srcDir, dstDir)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Cannot move a directory into itself");
        }
        return false;
    }
    if (QDir().rename(srcDir, dstDir)) {
        return true;
    }
    if (!safeCopyDir(srcDir, dstDir, errorOut)) {
        return false;
    }
    if (!QDir(srcDir).removeRecursively()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Copied safely, but could not remove source directory");
        }
        return false;
    }
    return true;
}

QString uniqueDestinationPath(const QString& destDir, const QString& fileName)
{
    const QString cleanDir = QDir::cleanPath(destDir);
    QString candidate = cleanDir + QLatin1Char('/') + fileName;
    if (!QFileInfo::exists(candidate)) {
        return candidate;
    }

    const QFileInfo fi(fileName);
    const QString base = fi.completeBaseName();
    const QString ext = fi.suffix();
    int n = 1;
    do {
        candidate = ext.isEmpty()
            ? QStringLiteral("%1/%2 (%3)").arg(cleanDir, base).arg(n)
            : QStringLiteral("%1/%2 (%3).%4").arg(cleanDir, base).arg(n).arg(ext);
        ++n;
    } while (QFileInfo::exists(candidate) && n < 10000);
    return candidate;
}

QString computeSha256(const QString& filePath, QString* errorOut)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = f.errorString();
        }
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) {
        if (errorOut) {
            *errorOut = f.errorString();
        }
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}

QString formatByteSize(qint64 bytes)
{
    if (bytes < 0) {
        return QStringLiteral("0 B");
    }
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    const double kb = static_cast<double>(bytes) / 1024.0;
    if (kb < 1024.0) {
        return (kb < 10.0 && bytes % 1024 != 0)
            ? QStringLiteral("%1 KB").arg(kb, 0, 'f', 1)
            : QStringLiteral("%1 KB").arg(qRound64(kb));
    }
    const double mb = kb / 1024.0;
    if (mb < 1024.0) {
        return QStringLiteral("%1 MB").arg(mb, 0, 'f', 1);
    }
    const double gb = mb / 1024.0;
    return QStringLiteral("%1 GB").arg(gb, 0, 'f', 2);
}

} // namespace SafeFileOps
} // namespace PandaManager
