// SPDX-License-Identifier: GPL-3.0-or-later
#include <QtTest>
#include <QDateTime>
#include <QTemporaryDir>
#include "AdaptiveCloudManager.hpp"
#include "MediaPreviewEngine.hpp"
#include "NativeMediaReader.hpp"
#include "SafeFileOps.hpp"
#include "TransferQueue.hpp"

class PandaManagerTests : public QObject {
    Q_OBJECT

private slots:
    void testExoticImageFormats()
    {
        QCOMPARE(MediaPreviewEngine::classify("photo.jxl"),  MediaPreviewEngine::MediaType::Image);
        QCOMPARE(MediaPreviewEngine::classify("img.avif"),   MediaPreviewEngine::MediaType::Image);
        QCOMPARE(MediaPreviewEngine::classify("shot.exr"),   MediaPreviewEngine::MediaType::Image);
        QCOMPARE(MediaPreviewEngine::classify("raw.qoi"),    MediaPreviewEngine::MediaType::Image);
    }

    void testExoticVideoFormats()
    {
        QCOMPARE(MediaPreviewEngine::classify("film.mkv"),  MediaPreviewEngine::MediaType::Video);
        QCOMPARE(MediaPreviewEngine::classify("game.bik"),  MediaPreviewEngine::MediaType::Video);
        QCOMPARE(MediaPreviewEngine::classify("pro.mxf"),   MediaPreviewEngine::MediaType::Video);
    }

    void testExoticAudioFormats()
    {
        QCOMPARE(MediaPreviewEngine::classify("music.flac"), MediaPreviewEngine::MediaType::Audio);
        QCOMPARE(MediaPreviewEngine::classify("dsd.dsf"),    MediaPreviewEngine::MediaType::Audio);
        QCOMPARE(MediaPreviewEngine::classify("mod.xm"),     MediaPreviewEngine::MediaType::Tracker);
        QCOMPARE(MediaPreviewEngine::classify("chip.mod"),   MediaPreviewEngine::MediaType::Tracker);
    }

    void testExoticRawFormats()
    {
        QCOMPARE(MediaPreviewEngine::classify("canon.cr3"),  MediaPreviewEngine::MediaType::RawPhoto);
        QCOMPARE(MediaPreviewEngine::classify("nikon.nef"),  MediaPreviewEngine::MediaType::RawPhoto);
    }

    void testNativeMediaMetadataExtraction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString mp3Path = dir.filePath(QStringLiteral("song.mp3"));

        // Build minimal ID3v2.3 tag with TIT2 ("Panda Song") and TPE1 ("d4ruerk")
        auto makeFrame = [](const char id[4], const QByteArray& utf8Text) {
            QByteArray payload;
            payload.append(char(3)); // UTF-8 encoding
            payload.append(utf8Text);
            const quint32 sz = static_cast<quint32>(payload.size());
            QByteArray f;
            f.append(id, 4);
            f.append(char((sz >> 24) & 0xFF));
            f.append(char((sz >> 16) & 0xFF));
            f.append(char((sz >> 8) & 0xFF));
            f.append(char(sz & 0xFF));
            f.append(char(0));
            f.append(char(0));
            f.append(payload);
            return f;
        };
        const QByteArray frames = makeFrame("TIT2", "Panda Song") + makeFrame("TPE1", "d4ruerk");
        const quint32 tagSz = static_cast<quint32>(frames.size());
        QByteArray mp3;
        mp3.append("ID3", 3);
        mp3.append(char(3)); // v2.3
        mp3.append(char(0));
        mp3.append(char(0));
        // Synchsafe 28-bit size
        mp3.append(char((tagSz >> 21) & 0x7F));
        mp3.append(char((tagSz >> 14) & 0x7F));
        mp3.append(char((tagSz >> 7) & 0x7F));
        mp3.append(char(tagSz & 0x7F));
        mp3.append(frames);
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(mp3Path, mp3));

        MediaPreviewEngine engine;
        MediaMetadata meta = engine.metadata(mp3Path);
        QCOMPARE(meta.title, QStringLiteral("Panda Song"));
        QCOMPARE(meta.artist, QStringLiteral("d4ruerk"));
    }

    void testAdaptiveCloudZeroIdleAndWeeklyLearning()
    {
        auto& acm = PandaManager::AdaptiveCloudManager::instance();
        acm.init();
        acm.sleepAll();

        // Zero-idle guarantee on startup/dormant
        QCOMPARE(acm.onlineCount(), 0);
        QVERIFY(!acm.hasActiveNetworkManager());
        QVERIFY(acm.adaptiveTimeoutEnabled());

        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const QString svcA = QStringLiteral("unit_test_gdrive");
        const QString svcB = QStringLiteral("unit_test_mega");
        acm.clearHistoryForService(svcA);
        acm.clearHistoryForService(svcB);

        // Less than 1 week (< 7 days) -> MUST stay strictly at 15 min base
        const qint64 threeDaysAgo = now - (3LL * 24LL * 3600LL);
        acm.seedUsageHistoryForTest(svcA, threeDaysAgo, {45, 50, 40, 42});
        QVERIFY(acm.learningRemainingSeconds(svcA, now) > 0);
        QCOMPARE(acm.effectiveTimeoutMinutes(svcA, now), 15);

        // >= 1 week (>= 7 days) + >= 3 sessions -> per-service dynamic adaptation
        const qint64 tenDaysAgo = now - (10LL * 24LL * 3600LL);
        acm.seedUsageHistoryForTest(svcA, tenDaysAgo, {40, 44, 38, 42}); // heavy user -> > 15m
        acm.seedUsageHistoryForTest(svcB, tenDaysAgo, {4, 5, 6, 5});     // quick burst -> < 15m
        QCOMPARE(acm.learningRemainingSeconds(svcA, now), 0);
        const int timeoutA = acm.effectiveTimeoutMinutes(svcA, now);
        const int timeoutB = acm.effectiveTimeoutMinutes(svcB, now);
        QVERIFY(timeoutA > 15);
        QVERIFY(timeoutB < 15);
        QVERIFY(timeoutA != timeoutB);

        // Toggling adaptive OFF forces exact 15 min default even after 1 week
        acm.setAdaptiveTimeoutEnabled(false);
        QCOMPARE(acm.effectiveTimeoutMinutes(svcA, now), 15);
        QCOMPARE(acm.effectiveTimeoutMinutes(svcB, now), 15);
        acm.setAdaptiveTimeoutEnabled(true);

        // On-demand wake: local mount stays 0-socket, remote endpoint creates QNetworkAccessManager
        acm.wakeService(svcB);
        QVERIFY(acm.isServiceOnline(svcB));
        QCOMPARE(acm.onlineCount(), 1);
        QVERIFY(!acm.hasActiveNetworkManager());

        acm.wakeService(svcA, QStringLiteral("https://127.0.0.1:9/dav"));
        QVERIFY(acm.isServiceOnline(svcA));
        QCOMPARE(acm.onlineCount(), 2);
        QVERIFY(acm.hasActiveNetworkManager());

        acm.sleepService(svcA);
        acm.sleepService(svcB);
        QVERIFY(!acm.isServiceOnline(svcA));
        QVERIFY(!acm.isServiceOnline(svcB));
        QCOMPARE(acm.onlineCount(), 0);
        QVERIFY(!acm.hasActiveNetworkManager());

        acm.clearHistoryForService(svcA);
        acm.clearHistoryForService(svcB);
    }

    void testTransferQueueOperations()
    {
        TransferQueue queue;
        QCOMPARE(queue.pendingCount(), 0);
        QCOMPARE(queue.completedCount(), 0);

        TransferJob job1{"/src/a.txt", "/dst/a.txt", 1024, 0, false};
        TransferJob job2{"/src/b.txt", "/dst/b.txt", 2048, 0, false};
        queue.enqueue(job1);
        queue.enqueue(job2);
        QCOMPARE(queue.pendingCount(), 2);

        queue.markCompleted("/src/a.txt");
        QCOMPARE(queue.pendingCount(), 1);
        QCOMPARE(queue.completedCount(), 1);
    }
};

QTEST_MAIN(PandaManagerTests)
#include "test_pandamanager.moc"
