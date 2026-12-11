// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QCache>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <atomic>

namespace PandaManager {

struct CachedDirEntries {
    QStringList names;
    QStringList paths;
};

/// Fast, RAM-only, zero-SSD-wear search engine.
/// Never writes index databases to disk; uses a bounded in-memory LRU cache
/// and cancellable background traversal skipping heavy build/VCS trees.
class FastSearchEngine : public QObject {
    Q_OBJECT
public:
    explicit FastSearchEngine(QObject* parent = nullptr);
    ~FastSearchEngine() override;

    /// Synchronous fast search (for MCP / tests); skips heavy dirs and respects maxResults.
    QStringList searchSync(const QString& rootDir,
                           const QString& query,
                           bool recursive = true,
                           int maxResults = 500,
                           std::atomic<bool>* cancelFlag = nullptr);

    /// Asynchronous non-blocking search; cancels any prior active search immediately.
    void startAsyncSearch(const QString& rootDir,
                          const QString& query,
                          bool recursive = true,
                          int maxResults = 500);

    void cancelSearch();
    void clearCache();

    static bool isSkippedDirName(const QString& dirName, const QString& fullPath);

signals:
    void resultsReady(quint64 searchId, const QStringList& paths);
    void searchFinished(quint64 searchId, int totalFound, bool truncated);

private:
    QMutex                           m_cacheMutex;
    QCache<QString, CachedDirEntries> m_dirCache; // max 256 dirs in RAM
    std::atomic<quint64>             m_activeId{0};
    std::atomic<bool>                m_cancel{false};
};

} // namespace PandaManager
