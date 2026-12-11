// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QByteArray>
#include <QString>

namespace PandaManager {
namespace SafeFileOps {

/// Atomic write using QSaveFile: never truncates or corrupts existing files on failure.
bool atomicWriteFile(const QString& path, const QByteArray& data, QString* errorOut = nullptr);

/// Streams src -> temp file -> flush -> verify size/SHA-256 -> atomic rename.
bool safeCopyFile(const QString& src,
                  const QString& dst,
                  bool verifyChecksum = true,
                  QString* errorOut = nullptr);

/// Fast rename on same filesystem; verified copy + delete on cross-device move.
bool safeMoveFile(const QString& src,
                  const QString& dst,
                  QString* errorOut = nullptr);

/// Recursive directory copy with cycle guard (never copies into self/child).
bool safeCopyDir(const QString& srcDir,
                 const QString& dstDir,
                 QString* errorOut = nullptr);

/// Directory move with cycle guard and verified cross-device fallback.
bool safeMoveDir(const QString& srcDir,
                 const QString& dstDir,
                 QString* errorOut = nullptr);

/// Generates a non-colliding path like "name (1).ext" inside destDir.
QString uniqueDestinationPath(const QString& destDir, const QString& fileName);

/// Computes SHA-256 hex digest of a local file by streaming (low RAM).
QString computeSha256(const QString& filePath, QString* errorOut = nullptr);

/// Formats byte counts cleanly ("512 B", "32 KB", "1.4 MB", "2.1 GB").
QString formatByteSize(qint64 bytes);

} // namespace SafeFileOps
} // namespace PandaManager
