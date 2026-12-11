// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "AdaptiveCloudManager.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <algorithm>

namespace PandaManager {

AdaptiveCloudManager& AdaptiveCloudManager::instance()
{
    static AdaptiveCloudManager inst;
    return inst;
}

AdaptiveCloudManager::AdaptiveCloudManager(QObject* parent)
    : QObject(parent)
{
}

AdaptiveCloudManager::~AdaptiveCloudManager()
{
    if (QCoreApplication::instance()) {
        sleepAll();
    } else {
        m_timers.clear();
        m_sessionStartEpoch.clear();
        m_nam = nullptr;
    }
}

void AdaptiveCloudManager::init()
{
    m_adaptiveEnabled = QSettings().value(QStringLiteral("cloud/adaptiveTimeout"), true).toBool();
    loadHistory();
    if (auto* app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit,
                this, &AdaptiveCloudManager::sleepAll, Qt::UniqueConnection);
    }
}

bool AdaptiveCloudManager::adaptiveTimeoutEnabled() const
{
    return m_adaptiveEnabled;
}

void AdaptiveCloudManager::setAdaptiveTimeoutEnabled(bool enabled)
{
    if (m_adaptiveEnabled == enabled) {
        return;
    }
    m_adaptiveEnabled = enabled;
    QSettings().setValue(QStringLiteral("cloud/adaptiveTimeout"), m_adaptiveEnabled);

    // Re-arm timers for currently online services to reflect the new policy immediately
    const auto onlineIds = m_sessionStartEpoch.keys();
    for (const QString& id : onlineIds) {
        armTimeoutTimer(id);
        emit serviceStateChanged(id, true, effectiveTimeoutMinutes(id));
    }
    emit adaptiveSettingChanged(m_adaptiveEnabled);
}

bool AdaptiveCloudManager::isServiceOnline(const QString& serviceId) const
{
    return m_sessionStartEpoch.contains(serviceId);
}

int AdaptiveCloudManager::onlineCount() const
{
    return static_cast<int>(m_sessionStartEpoch.size());
}

bool AdaptiveCloudManager::hasActiveNetworkManager() const
{
    return m_nam != nullptr;
}

qint64 AdaptiveCloudManager::learningRemainingSeconds(const QString& serviceId, qint64 nowEpoch) const
{
    const qint64 now = (nowEpoch > 0) ? nowEpoch : QDateTime::currentSecsSinceEpoch();
    const auto it = m_stats.constFind(serviceId);
    if (it == m_stats.constEnd() || it->firstUsedEpoch <= 0) {
        return kMinLearningSeconds;
    }
    const qint64 elapsed = qMax<qint64>(0, now - it->firstUsedEpoch);
    return qMax<qint64>(0, kMinLearningSeconds - elapsed);
}

int AdaptiveCloudManager::effectiveTimeoutMinutes(const QString& serviceId, qint64 nowEpoch) const
{
    if (!m_adaptiveEnabled) {
        return kDefaultTimeoutMinutes;
    }
    const auto it = m_stats.constFind(serviceId);
    if (it == m_stats.constEnd() || it->firstUsedEpoch <= 0) {
        return kDefaultTimeoutMinutes;
    }
    const qint64 now = (nowEpoch > 0) ? nowEpoch : QDateTime::currentSecsSinceEpoch();
    if ((now - it->firstUsedEpoch) < kMinLearningSeconds) {
        return kDefaultTimeoutMinutes;
    }
    if (it->sessionMinutes.size() < kMinSessionsToAdapt) {
        return kDefaultTimeoutMinutes;
    }

    QVector<int> sorted = it->sessionMinutes;
    std::sort(sorted.begin(), sorted.end());
    const qsizetype p75Idx = qMin(sorted.size() - 1, (sorted.size() * 3) / 4);
    const int p75 = sorted.at(p75Idx);

    // Blend baseline 15 min with service-specific 75th-percentile active duration
    const int blended = qRound((0.30 * static_cast<double>(kDefaultTimeoutMinutes))
                             + (0.70 * static_cast<double>(p75)));
    return std::clamp(blended, 3, 45);
}

void AdaptiveCloudManager::wakeService(const QString& serviceId,
                                       const QString& endpoint,
                                       const QString& token)
{
    if (serviceId.isEmpty()) {
        return;
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    auto& st = m_stats[serviceId];
    if (st.firstUsedEpoch <= 0) {
        st.firstUsedEpoch = now;
    }
    st.lastActiveEpoch = now;
    saveHistory();

    const bool wasOnline = m_sessionStartEpoch.contains(serviceId);
    if (!wasOnline) {
        m_sessionStartEpoch.insert(serviceId, now);
    }

    if (!endpoint.trimmed().isEmpty()) {
        ensureNetworkManager();
        probeEndpoint(serviceId, endpoint, token);
    }

    armTimeoutTimer(serviceId);
    emit serviceStateChanged(serviceId, true, effectiveTimeoutMinutes(serviceId, now));
}

void AdaptiveCloudManager::touchService(const QString& serviceId)
{
    if (!m_sessionStartEpoch.contains(serviceId)) {
        return;
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    m_stats[serviceId].lastActiveEpoch = now;
    armTimeoutTimer(serviceId);
}

void AdaptiveCloudManager::sleepService(const QString& serviceId)
{
    if (auto* t = m_timers.take(serviceId)) {
        t->stop();
        t->deleteLater();
    }

    const qint64 startEpoch = m_sessionStartEpoch.take(serviceId);
    if (startEpoch > 0) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const int mins = qMax(1, static_cast<int>((now - startEpoch + 30) / 60));
        m_stats[serviceId].lastActiveEpoch = now;
        auto& samples = m_stats[serviceId].sessionMinutes;
        samples.append(mins);
        if (samples.size() > 50) {
            samples.remove(0, samples.size() - 50);
        }
        if (QCoreApplication::instance()) {
            saveHistory();
        }
    }

    releaseNetworkManagerIfIdle();
    emit serviceStateChanged(serviceId, false, effectiveTimeoutMinutes(serviceId));
}

void AdaptiveCloudManager::sleepAll()
{
    const auto ids = m_sessionStartEpoch.keys();
    for (const QString& id : ids) {
        sleepService(id);
    }
}

void AdaptiveCloudManager::recordSessionSample(const QString& serviceId, int durationMinutes, qint64 nowEpoch)
{
    const qint64 now = (nowEpoch > 0) ? nowEpoch : QDateTime::currentSecsSinceEpoch();
    auto& st = m_stats[serviceId];
    if (st.firstUsedEpoch <= 0) {
        st.firstUsedEpoch = now;
    }
    st.lastActiveEpoch = now;
    st.sessionMinutes.append(std::clamp(durationMinutes, 1, 120));
    while (st.sessionMinutes.size() > 50) {
        st.sessionMinutes.removeFirst();
    }
    saveHistory();
}

void AdaptiveCloudManager::seedUsageHistoryForTest(const QString& serviceId,
                                                   qint64 firstUsedEpoch,
                                                   const QVector<int>& sessionMinutes)
{
    AdaptiveServiceStats st;
    st.firstUsedEpoch = firstUsedEpoch;
    st.lastActiveEpoch = QDateTime::currentSecsSinceEpoch();
    st.sessionMinutes = sessionMinutes;
    m_stats.insert(serviceId, st);
    saveHistory();
}

void AdaptiveCloudManager::clearHistoryForService(const QString& serviceId)
{
    m_stats.remove(serviceId);
    saveHistory();
}

void AdaptiveCloudManager::ensureNetworkManager()
{
    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
    }
}

void AdaptiveCloudManager::releaseNetworkManagerIfIdle()
{
    if (m_sessionStartEpoch.isEmpty() && m_nam) {
        m_nam->deleteLater();
        m_nam = nullptr;
    }
}

void AdaptiveCloudManager::armTimeoutTimer(const QString& serviceId)
{
    QTimer* t = m_timers.value(serviceId, nullptr);
    if (!t) {
        t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, [this, serviceId] {
            sleepService(serviceId);
        });
        m_timers.insert(serviceId, t);
    }
    const int mins = effectiveTimeoutMinutes(serviceId);
    t->start(mins * 60 * 1000);
}

void AdaptiveCloudManager::probeEndpoint(const QString& serviceId,
                                         const QString& endpoint,
                                         const QString& token)
{
    if (!m_nam) return;
    const QUrl url = QUrl::fromUserInput(endpoint.trimmed());
    if (!url.isValid() || (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))) {
        return;
    }

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    if (!token.trimmed().isEmpty()) {
        req.setRawHeader("Authorization", QByteArray("Bearer ") + token.trimmed().toUtf8());
    }
    QNetworkReply* reply = m_nam->head(req);
    connect(reply, &QNetworkReply::finished, this, [this, serviceId, reply] {
        const bool ok = (reply->error() == QNetworkReply::NoError);
        const QString msg = ok ? QStringLiteral("Connected") : reply->errorString();
        reply->deleteLater();
        emit remoteProbeFinished(serviceId, ok, msg);
    });
}

void AdaptiveCloudManager::saveHistory() const
{
    QJsonObject root;
    for (auto it = m_stats.cbegin(); it != m_stats.cend(); ++it) {
        QJsonObject obj;
        obj.insert(QStringLiteral("firstUsed"), static_cast<double>(it->firstUsedEpoch));
        obj.insert(QStringLiteral("lastActive"), static_cast<double>(it->lastActiveEpoch));
        QJsonArray arr;
        for (int m : it->sessionMinutes) {
            arr.append(m);
        }
        obj.insert(QStringLiteral("sessions"), arr);
        root.insert(it.key(), obj);
    }
    QSettings().setValue(QStringLiteral("cloud/usageHistoryJson"),
                         QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void AdaptiveCloudManager::loadHistory()
{
    m_stats.clear();
    const QByteArray raw = QSettings().value(QStringLiteral("cloud/usageHistoryJson")).toByteArray();
    if (raw.isEmpty()) return;
    const QJsonDocument doc = QJsonDocument::fromJson(raw);
    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        const QJsonObject obj = it.value().toObject();
        AdaptiveServiceStats st;
        st.firstUsedEpoch = static_cast<qint64>(obj.value(QStringLiteral("firstUsed")).toDouble(0.0));
        st.lastActiveEpoch = static_cast<qint64>(obj.value(QStringLiteral("lastActive")).toDouble(0.0));
        const QJsonArray arr = obj.value(QStringLiteral("sessions")).toArray();
        for (const QJsonValue& v : arr) {
            st.sessionMinutes.append(v.toInt(15));
        }
        m_stats.insert(it.key(), st);
    }
}

} // namespace PandaManager
