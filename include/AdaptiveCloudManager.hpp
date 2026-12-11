// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#pragma once

#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QNetworkAccessManager;
class QTimer;

namespace PandaManager {

struct AdaptiveServiceStats {
    qint64       firstUsedEpoch = 0;
    qint64       lastActiveEpoch = 0;
    QVector<int> sessionMinutes; // bounded history (last 50 sessions)
};

/// Zero-dependency native on-demand Cloud connection manager (Qt6::Network only).
/// - Dormant by default: 0 sockets, 0 timers, no QNetworkAccessManager allocated.
/// - Wakes only when accessed; auto-sleeps after 15 min (or per-service adaptive
///   timeout once >= 7 days of usage have accumulated for that service).
class AdaptiveCloudManager : public QObject {
    Q_OBJECT
public:
    static constexpr int    kDefaultTimeoutMinutes = 15;
    static constexpr qint64 kMinLearningSeconds    = 7LL * 24LL * 3600LL; // 1 week
    static constexpr int    kMinSessionsToAdapt    = 3;

    static AdaptiveCloudManager& instance();

    void init();

    bool adaptiveTimeoutEnabled() const;
    void setAdaptiveTimeoutEnabled(bool enabled);

    bool isServiceOnline(const QString& serviceId) const;
    int  onlineCount() const;
    bool hasActiveNetworkManager() const;

    /// Returns effective inactivity timeout in minutes for @p serviceId.
    /// Always 15 if adaptive is OFF, or < 7 days since first use, or < 3 sessions.
    int effectiveTimeoutMinutes(const QString& serviceId, qint64 nowEpoch = 0) const;
    qint64 learningRemainingSeconds(const QString& serviceId, qint64 nowEpoch = 0) const;

    void wakeService(const QString& serviceId, const QString& endpoint = QString(), const QString& token = QString());
    void touchService(const QString& serviceId);
    void sleepService(const QString& serviceId);
    void sleepAll();

    /// Records a completed session (used internally on sleep and directly in unit tests).
    void recordSessionSample(const QString& serviceId, int durationMinutes, qint64 nowEpoch = 0);
    void seedUsageHistoryForTest(const QString& serviceId,
                                 qint64 firstUsedEpoch,
                                 const QVector<int>& sessionMinutes);
    void clearHistoryForService(const QString& serviceId);

signals:
    void serviceStateChanged(const QString& serviceId, bool online, int timeoutMinutes);
    void adaptiveSettingChanged(bool enabled);
    void remoteProbeFinished(const QString& serviceId, bool ok, const QString& message);

private:
    explicit AdaptiveCloudManager(QObject* parent = nullptr);
    ~AdaptiveCloudManager() override;

    AdaptiveCloudManager(const AdaptiveCloudManager&) = delete;
    AdaptiveCloudManager& operator=(const AdaptiveCloudManager&) = delete;

    void ensureNetworkManager();
    void releaseNetworkManagerIfIdle();
    void armTimeoutTimer(const QString& serviceId);
    void probeEndpoint(const QString& serviceId, const QString& endpoint, const QString& token);
    void saveHistory() const;
    void loadHistory();

    bool                              m_adaptiveEnabled = true;
    QNetworkAccessManager*            m_nam = nullptr;
    QMap<QString, qint64>             m_sessionStartEpoch;
    QMap<QString, QTimer*>            m_timers;
    QMap<QString, AdaptiveServiceStats> m_stats;
};

} // namespace PandaManager
