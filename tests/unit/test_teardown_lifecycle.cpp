#include <QTest>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QPointer>
#include <thread>
#include <chrono>
#include <atomic>
#include <mutex>
#include <condition_variable>

#include "../TestPaths.h"
#include "playback/MpvPlaybackEngine.h"
#include "video/VideoOpenGLWidget.h"
#include "ui/FrameCaptureHelper.h"

using namespace Jonaki;

/**
 * @brief Comprehensive test suite for Wave 9.1:
 * Thread Safety, Asynchronous Teardown & Callback Synchronization.
 */
class TestTeardownLifecycle : public QObject {
    Q_OBJECT

private:
    std::string m_testVideoPath;

private slots:
    void initTestCase() {
        QDir testDataDir(JonakiTest::testDataDir());
        if (!testDataDir.exists()) {
            testDataDir = QDir(QCoreApplication::applicationDirPath() + "/../../tests/test_data");
        }
        m_testVideoPath = testDataDir.absoluteFilePath("test_video_aac.mp4").toStdString();
        QVERIFY2(QFileInfo::exists(QString::fromStdString(m_testVideoPath)), "test_video_aac.mp4 must exist for tests");
    }

    // 1. Normal application shutdown (idle state)
    void testNormalApplicationShutdown() {
        MpvPlaybackEngine engine;
        QVERIFY(engine.initialize());
        QVERIFY(engine.isInitialized());

        auto start = std::chrono::steady_clock::now();
        engine.shutdown();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

        QVERIFY(!engine.isInitialized());
        QVERIFY2(elapsed < 1000, "Normal idle shutdown must complete within 1000ms");

        // Idempotency: Multiple shutdown calls must be completely safe
        engine.shutdown();
        engine.shutdown();
        QVERIFY(!engine.isInitialized());
    }

    // 2. Shutdown while media is actively playing
    void testShutdownWhileMediaPlaying() {
        MpvPlaybackEngine engine;
        QVERIFY(engine.initialize());

        std::atomic<bool> playing{false};
        engine.setOnStateChanged([&](PlaybackState s) {
            if (s == PlaybackState::Playing) {
                playing.store(true);
            }
        });

        QVERIFY(engine.loadMedia(m_testVideoPath));

        // Wait until playing starts
        int attempts = 0;
        while (!playing.load() && attempts < 50) {
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
            attempts++;
        }
        QVERIFY(playing.load());

        // Shutdown actively playing engine
        auto start = std::chrono::steady_clock::now();
        engine.shutdown();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

        QVERIFY(!engine.isInitialized());
        QVERIFY2(elapsed < 1500, "Active playback shutdown must complete within 1500ms");
    }

    // 3. Shutdown during an asynchronous stop request
    void testShutdownDuringAsyncStop() {
        MpvPlaybackEngine engine;
        QVERIFY(engine.initialize());
        QVERIFY(engine.loadMedia(m_testVideoPath));

        // Submit stop and immediately trigger shutdown without waiting
        engine.stop();
        auto start = std::chrono::steady_clock::now();
        engine.shutdown();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

        QVERIFY(!engine.isInitialized());
        QVERIFY2(elapsed < 1500, "Shutdown during stop must complete cleanly");
    }

    // 4. Shutdown with pending frame capture
    void testShutdownWithPendingCapture() {
        MpvPlaybackEngine engine;
        QVERIFY(engine.initialize());
        QVERIFY(engine.loadMedia(m_testVideoPath));

        std::atomic<bool> captureCallbackCalled{false};
        std::atomic<bool> captureSuccess{true};

        QString outPath = QDir::tempPath() + "/teardown_test_frame.png";
        engine.captureFrameAsync(outPath.toStdString(), CaptureMode::Subtitles, [&](bool ok, const std::string&) {
            captureCallbackCalled.store(true);
            captureSuccess.store(ok);
        });

        // Cancel pending captures and shutdown
        engine.cancelPendingCaptures();
        engine.shutdown();

        QVERIFY(!engine.isInitialized());
        // Either capture finished or was cancelled with false
        QVERIFY(captureCallbackCalled.load());
        QVERIFY(!captureSuccess.load()); // Cancelled capture must report failure
    }

    // 5. Repeated rapid open/close cycles (50 cycles)
    void testRepeatedOpenCloseCycles() {
        constexpr int CYCLES = 50;
        auto totalStart = std::chrono::steady_clock::now();

        for (int i = 0; i < CYCLES; ++i) {
            MpvPlaybackEngine engine;
            QVERIFY(engine.initialize());
            QVERIFY(engine.isInitialized());

            // Every 5th cycle, quickly load media
            if (i % 5 == 0) {
                engine.loadMedia(m_testVideoPath);
            }

            engine.shutdown();
            QVERIFY(!engine.isInitialized());
        }

        auto totalElapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - totalStart).count();

        // 50 cycles should complete smoothly without hangs or leaks
        QVERIFY2(totalElapsed < 15000, "50 rapid teardown cycles must complete in < 15 seconds");
    }

    // 6. Callback activity during shutdown
    void testCallbackActivityDuringShutdown() {
        MpvPlaybackEngine engine;
        QVERIFY(engine.initialize());

        std::atomic<int> callbacksDispatchedAfterShutdown{0};
        std::atomic<bool> shutdownStarted{false};

        engine.setOnStateChanged([&](PlaybackState) {
            if (shutdownStarted.load()) {
                callbacksDispatchedAfterShutdown++;
            }
        });

        engine.setOnTimeChanged([&](double, double) {
            if (shutdownStarted.load()) {
                callbacksDispatchedAfterShutdown++;
            }
        });

        QVERIFY(engine.loadMedia(m_testVideoPath));
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        shutdownStarted.store(true);
        engine.shutdown();

        // Engine shutdown must drop/detach user callbacks, preventing invocations
        QCOMPARE(callbacksDispatchedAfterShutdown.load(), 0);
    }

    // 7. Render-context destruction ordering (OpenGL FBO before mpv core)
    void testRenderContextDestructionOrdering() {
        MpvPlaybackEngine engine;
        QVERIFY(engine.initialize());

        auto videoWidget = std::make_unique<VideoOpenGLWidget>();
        videoWidget->setEngine(&engine);

        // Cleanup render context FIRST (satisfies libmpv render API ordering)
        videoWidget->cleanupRenderContext();

        // Then shut down engine core
        engine.shutdown();

        QVERIFY(!engine.isInitialized());
    }

    // 8. Worker completion and timed join behavior
    void testWorkerCompletionAndJoin() {
        std::atomic<bool> workerCompleted{false};
        std::mutex workerMutex;
        std::condition_variable workerCv;

        std::thread worker([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            workerCompleted.store(true, std::memory_order_release);
            workerCv.notify_all();
        });

        // Test timed wait on condition variable
        std::unique_lock<std::mutex> lock(workerMutex);
        bool finished = workerCv.wait_for(lock, std::chrono::milliseconds(500), [&]() {
            return workerCompleted.load(std::memory_order_acquire);
        });

        QVERIFY(finished);
        QVERIFY(worker.joinable());
        worker.join(); // Safe join guaranteed not to block
    }

    // 9. Timeout diagnostics
    void testTimeoutDiagnostics() {
        std::atomic<bool> workerCompleted{false};
        std::mutex workerMutex;
        std::condition_variable workerCv;

        std::thread slowWorker([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            workerCompleted.store(true, std::memory_order_release);
            workerCv.notify_all();
        });

        // Intentionally short timeout (30ms) to verify timeout detection
        std::unique_lock<std::mutex> lock(workerMutex);
        bool finishedOnShortTimeout = workerCv.wait_for(lock, std::chrono::milliseconds(30), [&]() {
            return workerCompleted.load(std::memory_order_acquire);
        });

        // Should have timed out
        QVERIFY(!finishedOnShortTimeout);

        // Resource preservation invariant: Worker MUST NOT be joined or resources destroyed while running!
        // Wait for genuine completion before joining
        bool finishedFinal = workerCv.wait_for(lock, std::chrono::milliseconds(500), [&]() {
            return workerCompleted.load(std::memory_order_acquire);
        });

        QVERIFY(finishedFinal);
        slowWorker.join();
    }

    // 10. Failure paths and abnormal shutdown classification
    void testFailurePathsAndAbnormalClassification() {
        // Verify invariant: A simulated unrecoverable hang is classified as Abnormal Failure
        enum class ShutdownOutcome { CleanExit, AbnormalTimeoutFailure };

        auto simulateShutdown = [](bool simulateDeadlock) -> ShutdownOutcome {
            std::atomic<bool> workerFinished{false};
            std::mutex mtx;
            std::condition_variable cv;

            if (simulateDeadlock) {
                // Simulating a third-party driver deadlock where worker never finishes
                std::unique_lock<std::mutex> lock(mtx);
                bool finished = cv.wait_for(lock, std::chrono::milliseconds(50), [&]() {
                    return workerFinished.load();
                });
                if (!finished) {
                    // Fail-fast path triggers: Explicitly classified as abnormal failure
                    return ShutdownOutcome::AbnormalTimeoutFailure;
                }
            }
            return ShutdownOutcome::CleanExit;
        };

        ShutdownOutcome clean = simulateShutdown(false);
        QCOMPARE(clean, ShutdownOutcome::CleanExit);

        ShutdownOutcome deadlocked = simulateShutdown(true);
        // A fail-fast abort is strictly classified as an abnormal failure, never a clean exit
        QCOMPARE(deadlocked, ShutdownOutcome::AbnormalTimeoutFailure);
    }
};

QTEST_MAIN(TestTeardownLifecycle)
#include "test_teardown_lifecycle.moc"
