// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "FastSearchEngine.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QThread>
#include <QVector>

namespace PandaManager {

FastSearchEngine::FastSearchEngine(QObject* parent)
    : QObject(parent)
    , m_dirCache(256)
{
}

FastSearchEngine::~FastSearchEngine()
{
    cancelSearch();
}

void FastSearchEngine::cancelSearch()
{
    m_cancel.store(true, std::memory_order_release);
}

void FastSearchEngine::clearCache()
{
    QMutexLocker lock(&m_cacheMutex);
    m_dirCache.clear();
}

bool FastSearchEngine::isSkippedDirName(const QString& dirName, const QString& fullPath)
{
    if (dirName == QLatin1String(".git")
        || dirName == QLatin1String("node_modules")
        || dirName == QLatin1String("__pycache__")
        || dirName == QLatin1String(".cache")
        || dirName == QLatin1String(".flatpak-builder")) {
        return true;
    }
    if (fullPath == QLatin1String("/proc")
        || fullPath == QLatin1String("/sys")
        || fullPath == QLatin1String("/dev")
        || fullPath == QLatin1String("/run")) {
        return true;
    }
    return false;
}

QStringList FastSearchEngine::searchSync(const QString& rootDir,
                                         const QString& query,
                                         bool recursive,
                                         int maxResults,
                                         std::atomic<bool>* cancelFlag)
{
    const QString trimmed = query.trimmed();
    const QString cleanRoot = QDir::cleanPath(rootDir);
    if (trimmed.isEmpty() || !QDir(cleanRoot).exists()) {
        return {};
    }

    const bool useWildcard = trimmed.contains(QLatin1Char('*')) || trimmed.contains(QLatin1Char('?'));
    QRegularExpression regex;
    if (useWildcard) {
        regex = QRegularExpression(
            QRegularExpression::wildcardToRegularExpression(trimmed),
            QRegularExpression::CaseInsensitiveOption);
    }
    auto matches = [&](const QString& name) -> bool {
        return useWildcard ? regex.match(name).hasMatch()
                           : name.contains(trimmed, Qt::CaseInsensitive);
    };

    QStringList results;
    results.reserve(qMin(maxResults, 128));

    QVector<QString> queue;
    queue.reserve(128);
    queue.append(cleanRoot);

    while (!queue.isEmpty() && results.size() < maxResults) {
        if (cancelFlag && cancelFlag->load(std::memory_order_acquire)) {
            break;
        }
        const QString dirPath = queue.takeFirst();

        // Check pure-RAM LRU cache first (zero SSD I/O)
        QStringList names;
        QStringList paths;
        bool cacheHit = false;
        {
            QMutexLocker lock(&m_cacheMutex);
            if (auto* cached = m_dirCache.object(dirPath)) {
                names = cached->names;
                paths = cached->paths;
                cacheHit = true;
            }
        }

        if (!cacheHit) {
            QDir dir(dirPath);
            const auto entries = dir.entryInfoList(
                QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks);
            names.reserve(entries.size());
            paths.reserve(entries.size());
            for (const QFileInfo& fi : entries) {
                names.append(fi.fileName());
                paths.append(fi.filePath());
            }
            // Cache directories with reasonable size to cap RAM strictly
            if (names.size() <= 4000) {
                auto* entry = new CachedDirEntries{names, paths};
                QMutexLocker lock(&m_cacheMutex);
                m_dirCache.insert(dirPath, entry);
            }
        }

        for (int i = 0; i < names.size() && results.size() < maxResults; ++i) {
            const QString& name = names.at(i);
            const QString& full = paths.at(i);
            if (matches(name)) {
                results.append(full);
            }
            if (recursive && !isSkippedDirName(name, full)) {
                const QFileInfo fi(full);
                if (fi.isDir() && !fi.isSymLink()) {
                    queue.append(full);
                }
            }
        }
    }

    return results;
}

void FastSearchEngine::startAsyncSearch(const QString& rootDir,
                                        const QString& query,
                                        bool recursive,
                                        int maxResults)
{
    m_cancel.store(true, std::memory_order_release);
    const quint64 id = m_activeId.fetch_add(1, std::memory_order_acq_rel) + 1;
    m_cancel.store(false, std::memory_order_release);

    auto* thread = QThread::create([this, id, rootDir, query, recursive, maxResults] {
        QStringList found = searchSync(rootDir, query, recursive, maxResults, &m_cancel);
        if (m_activeId.load(std::memory_order_acquire) != id) {
            return;
        }
        const bool truncated = (found.size() >= maxResults);
        emit resultsReady(id, found);
        emit searchFinished(id, static_cast<int>(found.size()), truncated);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

} // namespace PandaManager
