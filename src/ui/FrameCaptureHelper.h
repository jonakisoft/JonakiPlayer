#pragma once

#include <QString>
#include <QWidget>
#include "../playback/IPlaybackEngine.h"

namespace Jonaki {

/**
 * @brief Manages frame capture operations, directory configuration, collision avoidance,
 * and clipboard snapshot placement in the Qt application layer.
 */
class FrameCaptureHelper {
public:
    static QString defaultCaptureDirectory();
    static QString getCaptureDirectory(IPlaybackEngine* engine = nullptr);
    static void setCaptureDirectory(const QString& dir);
    static void chooseCaptureDirectory(QWidget* parent = nullptr);
    static QString getCaptureFormat();
    static void setCaptureFormat(const QString& fmt);
    static int getCaptureQuality();
    static void setCaptureQuality(int quality);
    static QString getFilenameTemplate();
    static void setFilenameTemplate(const QString& tmpl);
    static void configureFilenameTemplate(QWidget* parent = nullptr);
    static QString generateTemplatedFilePath(IPlaybackEngine* engine, const QString& dirPath, const QString& ext = "");
    static bool ensureDirectoryExists(const QString& dirPath);

    static QString generateUniqueFilePath(const QString& dirPath, const QString& prefix = "Jonaki", const QString& ext = "");

    static bool captureToFile(IPlaybackEngine* engine, CaptureMode mode, QWidget* parent = nullptr);
    static bool saveFrameAs(IPlaybackEngine* engine, CaptureMode mode, QWidget* parent = nullptr);
    static bool deleteLastSavedFrame(IPlaybackEngine* engine = nullptr);
    static bool captureToClipboard(IPlaybackEngine* engine, CaptureMode mode, QWidget* parent = nullptr);
    static void toggleSequentialCapture(IPlaybackEngine* engine, QWidget* parent = nullptr, int intervalMs = -1);
    static void configureSequentialCapture(IPlaybackEngine* engine, QWidget* parent = nullptr);
    static bool isSequentialCaptureActive();
    static void toggleRecording(IPlaybackEngine* engine);
    static void toggleAudioRecording(IPlaybackEngine* engine);
    static void openCaptureFolder(QWidget* parent = nullptr);

    // Lifecycle coordination & shutdown synchronization
    static void cancelPendingOperations();
    static bool waitForPendingOperations(int timeoutMs = 1000);
    static int activeCapturesCount();
};

} // namespace Jonaki
