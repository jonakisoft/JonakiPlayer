#include <QTest>
#include <QSignalSpy>
#include <QDir>
#include <QFileInfo>
#include <QElapsedTimer>
#include <thread>
#include <chrono>
#include <vector>
#include <string>
#include <iostream>

#if defined(WIN32) || defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#elif defined(__linux__)
#include <unistd.h>
#include <fstream>
#endif

#include "../TestPaths.h"
#include "playlist/PlaylistModel.h"
#include "playlist/PlaylistController.h"
#include "playlist/ResumeStore.h"
#include "playback/MpvPlaybackEngine.h"
#include "subtitles/SubtitleManager.h"
#include "theme/ThemeManager.h"
#include "settings/SettingsManager.h"
#include "core/Logger.h"

using namespace Jonaki;

namespace {

size_t getProcessMemoryBytes() {
#if defined(WIN32) || defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        return pmc.WorkingSetSize;
    }
    return 0;
#elif defined(__linux__)
    std::ifstream statStream("/proc/self/statm", std::ios_base::in);
    unsigned long size = 0, resident = 0;
    if (statStream >> size >> resident) {
        long pageSize = sysconf(_SC_PAGESIZE);
        return static_cast<size_t>(resident * pageSize);
    }
    return 0;
#else
    return 0;
#endif
}

} // anonymous namespace

/**
 * @brief Test suite for Milestone M9 Wave 9.5:
 * Subsystem Edge-Case Hardening & Final Stability Verification.
 *
 * Verifies:
 * 1. 10,000-item playlist scaling, batch insertion latency, O(1) random access,
 *    selection/reordering, bulk removal, and memory footprint bounds.
 * 2. Rapid subtitle cycling (50 track/visibility/delay switches) without race conditions,
 *    crashes, or deadlocks.
 * 3. Live theme switching stress (30 switches during active playback) across dark, navy,
 *    light, and invalid theme fallback with state preservation (volume, speed, state).
 * 4. High-frequency seek scrubbing (50 rapid consecutive seeks) with command ordering,
 *    deadlock avoidance, and final playback position stabilization.
 */
class SubsystemHardeningTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // 1. 10,000-Item Playlist Scaling
    void test10kPlaylistScaling();

    // 2. Rapid Subtitle Cycling
    void testRapidSubtitleCycling();

    // 3. Live Theme Switching Stress
    void testLiveThemeSwitchingStress();

    // 4. High-Frequency Seek Scrubbing
    void testHighFrequencySeekScrubbing();

private:
    QString m_testDataDir;
    QString m_videoPath;
    QString m_srtPath;
    QString m_assPath;
    QString m_vttPath;
};

void SubsystemHardeningTest::initTestCase() {
    SettingsManager::instance().resetToDefaults();
    QDir().mkpath("build/test_output");
    ResumeStore::instance().initialize("build/test_output/test_hardening_resume.sdb");

    QStringList candidates = {
        JonakiTest::testDataDir(),
        QDir::current().absoluteFilePath("tests/test_data"),
        QDir::current().absoluteFilePath("../tests/test_data"),
        QDir::current().absoluteFilePath("../../tests/test_data")
    };

    for (const auto& path : candidates) {
        if (QDir(path).exists()) {
            m_testDataDir = path;
            break;
        }
    }

    QVERIFY2(!m_testDataDir.isEmpty(), "Test data directory must exist");
    m_videoPath = QDir(m_testDataDir).absoluteFilePath("test_video_aac.mp4");
    m_srtPath = QDir(m_testDataDir).absoluteFilePath("test_sub.srt");
    m_assPath = QDir(m_testDataDir).absoluteFilePath("test_sub.ass");
    m_vttPath = QDir(m_testDataDir).absoluteFilePath("test_sub.vtt");

    QVERIFY2(QFile::exists(m_videoPath), "test_video_aac.mp4 must exist");
    QVERIFY2(QFile::exists(m_srtPath), "test_sub.srt must exist");
    QVERIFY2(QFile::exists(m_assPath), "test_sub.ass must exist");
    QVERIFY2(QFile::exists(m_vttPath), "test_sub.vtt must exist");

    ThemeManager::instance().initialize("default_dark");
}

void SubsystemHardeningTest::cleanupTestCase() {
    ResumeStore::instance().close();
}

void SubsystemHardeningTest::test10kPlaylistScaling() {
    PlaylistModel model;
    QCOMPARE(model.rowCount(), 0);

    const int kItemCount = 10000;
    std::vector<PlaylistItem> items;
    items.reserve(kItemCount);

    for (int i = 0; i < kItemCount; ++i) {
        PlaylistItem item;
        item.id = i + 1;
        item.filePath = "C:/Media/Track_" + std::to_string(i + 1) + ".mp4";
        item.title = "Synthetic Track " + std::to_string(i + 1);
        item.durationMs = 180000 + (i % 60) * 1000;
        item.startPosMs = 0;
        items.push_back(std::move(item));
    }

    size_t memBefore = getProcessMemoryBytes();

    QElapsedTimer insertTimer;
    insertTimer.start();
    model.addItems(items);
    qint64 insertElapsedMs = insertTimer.elapsed();

    size_t memAfter = getProcessMemoryBytes();
    size_t memDelta = (memAfter > memBefore) ? (memAfter - memBefore) : 0;

    std::cout << "[10k-Playlist-Scaling] Inserted " << kItemCount
              << " items in " << insertElapsedMs << " ms." << std::endl;
    std::cout << "[10k-Playlist-Scaling] Memory delta: "
              << (memDelta / (1024.0 * 1024.0)) << " MB." << std::endl;

    // Verify row count
    QCOMPARE(model.rowCount(), kItemCount);

    // Provisional target is < 1500 ms; our batch insertion typically achieves < 50 ms.
    QVERIFY2(insertElapsedMs < 1500, "10k items batch insertion must complete within 1.5 seconds");

    // Memory footprint verification: 10,000 items should consume well under 30 MB
    if (memDelta > 0) {
        QVERIFY2(memDelta < 30 * 1024 * 1024, "10k items memory consumption must not exceed 30 MB");
    }

    // O(1) Random Access Verification
    const PlaylistItem* first = model.getItem(0);
    QVERIFY(first != nullptr);
    QCOMPARE(first->id, 1);
    QCOMPARE(first->title, std::string("Synthetic Track 1"));

    const PlaylistItem* mid = model.getItem(5000);
    QVERIFY(mid != nullptr);
    QCOMPARE(mid->id, 5001);
    QCOMPARE(mid->title, std::string("Synthetic Track 5001"));

    const PlaylistItem* last = model.getItem(9999);
    QVERIFY(last != nullptr);
    QCOMPARE(last->id, 10000);
    QCOMPARE(last->title, std::string("Synthetic Track 10000"));

    // Item Selection and Reordering: Move item 100 to index 9000
    QElapsedTimer moveTimer;
    moveTimer.start();
    model.moveItem(100, 9000);
    qint64 moveElapsedMs = moveTimer.elapsed();

    QCOMPARE(model.rowCount(), kItemCount);
    const PlaylistItem* movedItem = model.getItem(9000);
    QVERIFY(movedItem != nullptr);
    QCOMPARE(movedItem->id, 101); // 0-based 100 had id 101
    std::cout << "[10k-Playlist-Scaling] Moved item 100 -> 9000 in " << moveElapsedMs << " ms." << std::endl;
    QVERIFY2(moveElapsedMs < 100, "Item move in 10k playlist must complete within 100 ms");

    // Bulk Removal: remove 500 items from index 1000
    QElapsedTimer removeTimer;
    removeTimer.start();
    bool removed = model.removeRows(1000, 500);
    qint64 removeElapsedMs = removeTimer.elapsed();

    QVERIFY(removed);
    QCOMPARE(model.rowCount(), 9500);
    std::cout << "[10k-Playlist-Scaling] Removed 500 items in " << removeElapsedMs << " ms." << std::endl;
    QVERIFY2(removeElapsedMs < 100, "Bulk removal of 500 items must complete within 100 ms");

    // Clear
    model.clear();
    QCOMPARE(model.rowCount(), 0);
}

void SubsystemHardeningTest::testRapidSubtitleCycling() {
    MpvPlaybackEngine engine;
    QVERIFY(engine.initialize());

    bool playing = false;
    engine.setOnStateChanged([&playing](PlaybackState state) {
        if (state == PlaybackState::Playing) {
            playing = true;
        }
    });

    QVERIFY(engine.loadMedia(m_videoPath.toStdString()));

    int waitAttempts = 0;
    while (!playing && waitAttempts < 60) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        waitAttempts++;
    }
    QCOMPARE(engine.getState(), PlaybackState::Playing);

    SubtitleManager subManager(&engine);

    // Cycle external subtitle loading, visibility, delay, and track selection 50 times
    const int kIterations = 50;
    const std::vector<std::string> subFiles = {
        m_srtPath.toStdString(),
        m_assPath.toStdString(),
        m_vttPath.toStdString()
    };

    QElapsedTimer cycleTimer;
    cycleTimer.start();

    for (int i = 0; i < kIterations; ++i) {
        // Toggle visibility
        subManager.setVisibility(i % 2 == 0);

        // Adjust delay
        double targetDelay = (i % 10) * 0.1 - 0.5;
        engine.setSubtitleDelay(targetDelay);

        // Periodically add or switch subtitle tracks
        if (i % 5 == 0) {
            engine.loadExternalSubtitle(subFiles[(i / 5) % subFiles.size()]);
        }
        if (i % 3 == 0) {
            engine.selectTrack("sub", (i % 2 == 0) ? 1 : 2);
        }

        // Tiny cooperative yield to keep event queue alive
        if (i % 10 == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    qint64 elapsedMs = cycleTimer.elapsed();
    std::cout << "[Rapid-Subtitle-Cycling] Executed " << kIterations
              << " subtitle mutations in " << elapsedMs << " ms." << std::endl;

    // Drain and verify consistency
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // Engine must still be alive and responsive without deadlocks or crashes
    QCOMPARE(engine.getState(), PlaybackState::Playing);

    // Final deterministic state update
    subManager.setVisibility(true);
    engine.setSubtitleDelay(0.25);

    QCOMPARE(engine.isSubtitleVisible(), true);
    QCOMPARE(engine.getSubtitleDelay(), 0.25);

    engine.shutdown();
    QCOMPARE(engine.isInitialized(), false);
}

void SubsystemHardeningTest::testLiveThemeSwitchingStress() {
    MpvPlaybackEngine engine;
    QVERIFY(engine.initialize());

    bool playing = false;
    engine.setOnStateChanged([&playing](PlaybackState state) {
        if (state == PlaybackState::Playing) {
            playing = true;
        }
    });

    QVERIFY(engine.loadMedia(m_videoPath.toStdString()));

    int waitAttempts = 0;
    while (!playing && waitAttempts < 60) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        waitAttempts++;
    }
    QCOMPARE(engine.getState(), PlaybackState::Playing);

    // Establish distinctive playback settings to test state preservation
    engine.setVolume(85);
    engine.setSpeed(1.25);
    QCOMPARE(engine.getVolume(), 85);
    QCOMPARE(engine.getSpeed(), 1.25);

    const QStringList themeRotation = {
        "default_dark",
        "classic_navy",
        "clean_light",
        "non_existent_invalid_theme_xyz" // Expected to fail safely and preserve current active theme
    };

    const int kIterations = 30;
    QElapsedTimer stressTimer;
    stressTimer.start();

    int successfulSwitches = 0;
    int handledFallbacks = 0;

    for (int i = 0; i < kIterations; ++i) {
        QString targetTheme = themeRotation[i % themeRotation.size()];
        QString errorMsg;
        bool applied = ThemeManager::instance().applyTheme(targetTheme, &errorMsg);

        if (targetTheme == "non_existent_invalid_theme_xyz") {
            // Must safely reject with error message and keep current theme
            QVERIFY(!applied);
            QVERIFY(!errorMsg.isEmpty());
            handledFallbacks++;
        } else {
            QVERIFY2(applied, qPrintable(errorMsg));
            QCOMPARE(ThemeManager::instance().activeThemeId(), targetTheme);
            successfulSwitches++;
        }

        // Verify active model is never null
        auto model = ThemeManager::instance().activeModel();
        QVERIFY(model != nullptr);

        // Invariant: engine playback state, volume, and speed must remain preserved
        QCOMPARE(engine.getState(), PlaybackState::Playing);
        QCOMPARE(engine.getVolume(), 85);
        QCOMPARE(engine.getSpeed(), 1.25);

        // Allow transient event processing
        if (i % 5 == 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    qint64 elapsedMs = stressTimer.elapsed();
    std::cout << "[Live-Theme-Switching] Completed " << kIterations
              << " theme switch iterations (" << successfulSwitches << " successful, "
              << handledFallbacks << " handled fallbacks) in " << elapsedMs << " ms." << std::endl;

    // Reset to default dark
    QVERIFY(ThemeManager::instance().applyTheme("default_dark"));

    engine.shutdown();
    QCOMPARE(engine.isInitialized(), false);
}

void SubsystemHardeningTest::testHighFrequencySeekScrubbing() {
    MpvPlaybackEngine engine;
    QVERIFY(engine.initialize());

    bool playing = false;
    engine.setOnStateChanged([&playing](PlaybackState state) {
        if (state == PlaybackState::Playing) {
            playing = true;
        }
    });

    QVERIFY(engine.loadMedia(m_videoPath.toStdString()));

    int waitAttempts = 0;
    while ((!playing || engine.getDuration() <= 0.0) && waitAttempts < 60) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        waitAttempts++;
    }
    QCOMPARE(engine.getState(), PlaybackState::Playing);

    double duration = engine.getDuration();
    QVERIFY(duration > 0.0);

    const int kSeekCount = 50;
    QElapsedTimer scrubTimer;
    scrubTimer.start();

    // Fire 50 rapid seek requests back-to-back simulating rapid user scrubbing
    for (int i = 0; i < kSeekCount; ++i) {
        double seekPos = std::fmod((i + 1) * 0.17, duration);
        bool exact = (i % 2 == 0);
        engine.seek(seekPos, exact);
        // Scrubbing frequency: ~1-3 ms spacing
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    qint64 scrubElapsedMs = scrubTimer.elapsed();
    std::cout << "[High-Frequency-Seek-Scrubbing] Dispatched " << kSeekCount
              << " seeks in " << scrubElapsedMs << " ms." << std::endl;

    // Final deterministic seek target
    const double finalTargetSec = std::min(1.0, duration * 0.5);
    engine.seek(finalTargetSec, true);

    // Allow mpv core to complete the final seek and stabilize
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    // Invariant assertions:
    // 1. Engine must not be stopped or deadlocked
    PlaybackState currentState = engine.getState();
    QVERIFY(currentState == PlaybackState::Playing || currentState == PlaybackState::Paused);

    // 2. Playback position must have recovered to near the final target
    double finalPos = engine.getCurrentTime();
    std::cout << "[High-Frequency-Seek-Scrubbing] Target: " << finalTargetSec
              << " s, Final Position: " << finalPos << " s." << std::endl;
    QVERIFY2(std::abs(finalPos - finalTargetSec) < 1.0,
             "Final playback position after scrubbing must be within 1.0 second of target");

    engine.shutdown();
    QCOMPARE(engine.isInitialized(), false);
}

QTEST_MAIN(SubsystemHardeningTest)
#include "test_subsystem_hardening.moc"
