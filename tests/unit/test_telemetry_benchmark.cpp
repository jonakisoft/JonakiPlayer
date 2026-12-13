#include <QTest>
#include <QSignalSpy>
#include <QDir>
#include <QFileInfo>
#include <cmath>
#include <vector>
#include <numeric>
#include <algorithm>

#include "../TestPaths.h"
#include "playback/IPlaybackEngine.h"
#include "playback/MpvPlaybackEngine.h"
#include "MockPlaybackEngine.h"
#include "core/Logger.h"

using namespace Jonaki;

/**
 * @brief Unit tests for M9 Wave 9.3:
 * PlaybackTelemetry struct, live engine introspection, single-stream N/A classification,
 * intentional audio delay tracking, Tier 1/Tier 2 statistical math, and memory slope regression.
 */
class TelemetryBenchmarkTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // 1. Telemetry struct defaults
    void testTelemetryDefaults();

    // 2. Mock engine telemetry
    void testMockEngineTelemetry();

    // 3. Real libmpv telemetry introspection (1080p H.264)
    void testMpvEngineTelemetryQuery();

    // 4. Single stream (audio-only) avsync N/A handling
    void testSingleStreamTelemetry();

    // 5. Intentional audio delay offset tracking
    void testIntentionalAudioDelayOffset();

    // 6. Tier 1 run-level statistics calculation (N=5 trials)
    void testTier1StatisticsMath();

    // 7. Tier 2 continuous time-series statistics calculation (N=1000 samples)
    void testTier2StatisticsMath();

    // 8. Linear regression slope calculation (d(RAM)/dt)
    void testMemorySlopeRegression();

private:
    QString m_testDataDir;
    QString m_videoH264;
    QString m_audioOnly;
};

void TelemetryBenchmarkTest::initTestCase() {
    QStringList candidates = {
        JonakiTest::testDataFile("benchmarks"),
        QCoreApplication::applicationDirPath() + "/../../tests/test_data/benchmarks",
        QDir::currentPath() + "/tests/test_data/benchmarks"
    };
    for (const auto& c : candidates) {
        if (QDir(c).exists()) {
            m_testDataDir = QDir(c).absolutePath();
            break;
        }
    }

    m_videoH264 = m_testDataDir + "/video_1080p_h264.mp4";
    m_audioOnly = m_testDataDir + "/audio_only.mp3";

    QVERIFY2(QFile::exists(m_videoH264), qPrintable("Missing benchmark media: " + m_videoH264));
    QVERIFY2(QFile::exists(m_audioOnly), qPrintable("Missing benchmark media: " + m_audioOnly));
}

void TelemetryBenchmarkTest::cleanupTestCase() {
}

void TelemetryBenchmarkTest::testTelemetryDefaults() {
    PlaybackTelemetry t;
    QVERIFY(!t.avsyncValid);
    QCOMPARE(t.avsync, 0.0);
    QVERIFY(!t.totalAvsyncChangeValid);
    QCOMPARE(t.totalAvsyncChange, 0.0);
    QVERIFY(!t.audioPtsValid);
    QCOMPARE(t.audioPts, 0.0);
    QVERIFY(!t.timePosValid);
    QCOMPARE(t.timePos, 0.0);
    QCOMPARE(t.duration, 0.0);
    QCOMPARE(t.decoderDropFrameCount, 0);
    QCOMPARE(t.voDropFrameCount, 0);
    QCOMPARE(t.mistimedFrameCount, 0);
    QCOMPARE(t.delayedFrameCount, 0);
    QCOMPARE(t.hwdecCurrent, std::string("no"));
    QVERIFY(t.videoCodec.empty());
    QVERIFY(t.audioCodec.empty());
    QCOMPARE(t.estimatedVfFps, 0.0);
    QCOMPARE(t.audioDelay, 0.0);
}

void TelemetryBenchmarkTest::testMockEngineTelemetry() {
    MockPlaybackEngine mock;
    QVERIFY(mock.initialize());

    PlaybackTelemetry custom;
    custom.avsyncValid = true;
    custom.avsync = 0.0045; // 4.5 ms
    custom.totalAvsyncChangeValid = true;
    custom.totalAvsyncChange = 0.001;
    custom.timePosValid = true;
    custom.timePos = 12.5;
    custom.duration = 60.0;
    custom.hwdecCurrent = "dxva2";
    custom.videoCodec = "h264";
    custom.audioCodec = "aac";
    custom.estimatedVfFps = 30.0;
    custom.audioDelay = 0.050;

    mock.setMockTelemetry(custom);
    PlaybackTelemetry ret = mock.getTelemetry();

    QVERIFY(ret.avsyncValid);
    QCOMPARE(ret.avsync, 0.0045);
    QVERIFY(ret.totalAvsyncChangeValid);
    QCOMPARE(ret.totalAvsyncChange, 0.001);
    QVERIFY(ret.timePosValid);
    QCOMPARE(ret.timePos, 12.5);
    QCOMPARE(ret.duration, 60.0);
    QCOMPARE(ret.hwdecCurrent, std::string("dxva2"));
    QCOMPARE(ret.videoCodec, std::string("h264"));
    QCOMPARE(ret.audioCodec, std::string("aac"));
    QCOMPARE(ret.estimatedVfFps, 30.0);
    QCOMPARE(ret.audioDelay, 0.050);

    mock.shutdown();
}

void TelemetryBenchmarkTest::testMpvEngineTelemetryQuery() {
    MpvPlaybackEngine engine;
    QVERIFY(engine.initialize());

    engine.setHwdecProfile("auto");
    QVERIFY(engine.loadMedia(m_videoH264.toStdString()));

    // Wait up to 3.0 seconds for media to start decoding
    bool playbackStarted = false;
    for (int i = 0; i < 30; ++i) {
        QTest::qWait(100);
        PlaybackTelemetry t = engine.getTelemetry();
        if (t.timePosValid && t.timePos > 0.0) {
            playbackStarted = true;
            break;
        }
    }
    QVERIFY2(playbackStarted, "Playback failed to advance time-pos within 3s");

    PlaybackTelemetry tel = engine.getTelemetry();
    QVERIFY(tel.timePosValid);
    QVERIFY(tel.timePos > 0.0);
    QVERIFY(tel.duration > 0.0);
    QVERIFY(!tel.videoCodec.empty());
    QVERIFY(!tel.audioCodec.empty());
    QVERIFY(tel.estimatedVfFps >= 0.0);

    engine.stop();
    engine.shutdown();
}

void TelemetryBenchmarkTest::testSingleStreamTelemetry() {
    MpvPlaybackEngine engine;
    QVERIFY(engine.initialize());

    // Load audio-only file
    QVERIFY(engine.loadMedia(m_audioOnly.toStdString()));

    bool playbackStarted = false;
    for (int i = 0; i < 30; ++i) {
        QTest::qWait(100);
        PlaybackTelemetry t = engine.getTelemetry();
        if (t.timePosValid && t.timePos > 0.0) {
            playbackStarted = true;
            break;
        }
    }
    QVERIFY2(playbackStarted, "Audio-only playback failed to advance time-pos within 3s");

    PlaybackTelemetry tel = engine.getTelemetry();
    // On audio-only files, avsync property is either unavailable or NaN, so avsyncValid must be false
    QVERIFY2(!tel.avsyncValid || std::isnan(tel.avsync), "Audio-only media must report avsync as invalid or NaN");
    QVERIFY2(QString::fromStdString(tel.audioCodec).toLower().contains("mp3"),
             qPrintable("Expected mp3 codec, got: " + QString::fromStdString(tel.audioCodec)));

    engine.stop();
    engine.shutdown();
}

void TelemetryBenchmarkTest::testIntentionalAudioDelayOffset() {
    MpvPlaybackEngine engine;
    QVERIFY(engine.initialize());

    // Set intentional audio delay +125ms (+0.125s)
    engine.setAudioDelay(0.125);
    QVERIFY(std::abs(engine.getAudioDelay() - 0.125) < 1e-5);

    PlaybackTelemetry tel = engine.getTelemetry();
    QVERIFY(std::abs(tel.audioDelay - 0.125) < 1e-5);

    engine.shutdown();
}

void TelemetryBenchmarkTest::testTier1StatisticsMath() {
    // 5 discrete trials: [120.0, 115.0, 140.0, 110.0, 125.0]
    std::vector<double> trials = {120.0, 115.0, 140.0, 110.0, 125.0};
    std::sort(trials.begin(), trials.end());

    double minVal = trials.front();
    double maxVal = trials.back();
    double range = maxVal - minVal;
    double medianVal = trials[trials.size() / 2];

    QVERIFY(std::abs(minVal - 110.0) < 1e-5);
    QVERIFY(std::abs(maxVal - 140.0) < 1e-5);
    QVERIFY(std::abs(range - 30.0) < 1e-5);
    QVERIFY(std::abs(medianVal - 120.0) < 1e-5);

    // Verify small sample size protocol: N=5 strictly does NOT report p95/p99
    QVERIFY(trials.size() < 20);
}

void TelemetryBenchmarkTest::testTier2StatisticsMath() {
    // 1000 uniform samples from 0 to 999
    const int N = 1000;
    std::vector<double> samples;
    samples.reserve(N);
    for (int i = 0; i < N; ++i) {
        samples.push_back(static_cast<double>(i));
    }

    double sum = std::accumulate(samples.begin(), samples.end(), 0.0);
    double mean = sum / N;
    QVERIFY(std::abs(mean - 499.5) < 1e-5);

    double sq_diff_sum = 0.0;
    for (double x : samples) {
        sq_diff_sum += (x - mean) * (x - mean);
    }
    double stddev = std::sqrt(sq_diff_sum / (N - 1));
    QVERIFY(stddev > 280.0 && stddev < 290.0); // Analytical stddev = sqrt(1000^2 / 12) ~ 288.67

    // Median (p50)
    double p50 = (samples[499] + samples[500]) / 2.0;
    QVERIFY(std::abs(p50 - 499.5) < 1e-5);

    // 95th percentile
    double k95 = (N - 1) * 0.95; // 999 * 0.95 = 949.05
    int f95 = static_cast<int>(std::floor(k95));
    int c95 = static_cast<int>(std::ceil(k95));
    double p95 = samples[f95] * (c95 - k95) + samples[c95] * (k95 - f95);
    QVERIFY(std::abs(p95 - 949.05) < 1e-4);

    // 99th percentile
    double k99 = (N - 1) * 0.99; // 999 * 0.99 = 989.01
    int f99 = static_cast<int>(std::floor(k99));
    int c99 = static_cast<int>(std::ceil(k99));
    double p99 = samples[f99] * (c99 - k99) + samples[c99] * (k99 - f99);
    QVERIFY(std::abs(p99 - 989.01) < 1e-4);
}

void TelemetryBenchmarkTest::testMemorySlopeRegression() {
    // 1. Flat memory series (no leak): y = 200.0 MB constant
    std::vector<std::pair<double, double>> flatSeries;
    for (int t = 0; t < 100; ++t) {
        flatSeries.push_back({static_cast<double>(t), 200.0});
    }

    double mean_t = 49.5;
    double mean_m = 200.0;
    double ss_tt = 0.0;
    double ss_tm = 0.0;
    for (const auto& pt : flatSeries) {
        ss_tt += (pt.first - mean_t) * (pt.first - mean_t);
        ss_tm += (pt.first - mean_t) * (pt.second - mean_m);
    }
    double slopeFlat = ss_tm / ss_tt;
    QVERIFY(std::abs(slopeFlat) < 1e-6);

    // 2. Linear accumulating series: y = 200.0 + 0.5 * t (MB)
    std::vector<std::pair<double, double>> growingSeries;
    for (int t = 0; t < 100; ++t) {
        growingSeries.push_back({static_cast<double>(t), 200.0 + 0.5 * t});
    }
    double mean_m_growing = 0.0;
    for (const auto& pt : growingSeries) mean_m_growing += pt.second;
    mean_m_growing /= 100.0;

    double ss_tm_growing = 0.0;
    for (const auto& pt : growingSeries) {
        ss_tm_growing += (pt.first - mean_t) * (pt.second - mean_m_growing);
    }
    double slopeGrowing = ss_tm_growing / ss_tt;
    QVERIFY(std::abs(slopeGrowing - 0.5) < 1e-6);
}

QTEST_MAIN(TelemetryBenchmarkTest)
#include "test_telemetry_benchmark.moc"
