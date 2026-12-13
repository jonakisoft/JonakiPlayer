#pragma once

#include <QMainWindow>
#include <QTimer>
#include <memory>

namespace Jonaki {

class IPlaybackEngine;
class MpvPlaybackEngine;
class VideoOpenGLWidget;
class TitleBarWidget;
class BottomControlBar;
class FramelessWindowHelper;
class PlaylistController;
class PlaylistDrawer;
class SubtitleManager;
class PlayPauseOverlayWidget;
class ControlBoxDialog;

/**
 * @brief Main window for JonakiPlayer.
 *
 * Implements the measured 723x399 PotPlayer default layout:
 * - 31px custom frameless title bar
 * - OpenGL video surface with mpv rendering
 * - 62px bottom control bar (22px seekbar + 40px buttons)
 * - Context menu, keyboard shortcuts, mouse gestures, and overlay feedback
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    IPlaybackEngine* engine() const;
    void openFileDialog();
    void openMediaPath(const QString& pathOrUrl);
    void openPreferencesDialog(int categoryIndex = 0, int subPageIndex = 0);
    void openUrlDialog();
    void openControlBox(int initialTab = -1);
    void togglePlaylist();
    void toggleAlwaysOnTop();
    bool isAlwaysOnTop() const { return m_alwaysOnTop; }
    void cycleAudioTrack();
    void cycleSubtitleTrack();
    void showPlaybackInfoOsd();
    void adjustZoom(double delta);
    void resetZoomAndPan();
    void snapWindowToScale(double scale);
    void adjustVideoColor(int db, int dc, int ds, int dh, bool reset = false);
    QStringList recentFiles() const;
    void clearRecentFiles();

    PlaylistController* playlistController() const { return m_playlistController.get(); }
    BottomControlBar* controlBar() const { return m_controlBar; }
    TitleBarWidget* titleBar() const { return m_titleBar; }
    ControlBoxDialog* controlBox() const { return m_controlBox; }
    PlaylistDrawer* playlistDrawer() const { return m_playlistDrawer; }

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    void setupUi();
    void setupEngine();
    void setupShortcuts();
    void connectSignals();
    void applyPersistedSettings();
    void togglePlayPauseWithOverlay();
    void triggerMouseAction(const std::string& actionName);
    void resetFullscreenIdleTimer();
    void setFullscreenControlsVisible(bool visible);
    void updateOuterFrameBorder();
    void recordRecentFile(const QString& pathOrUrl);

    std::unique_ptr<MpvPlaybackEngine> m_engine;
    std::unique_ptr<FramelessWindowHelper> m_framelessHelper;

    TitleBarWidget* m_titleBar = nullptr;
    VideoOpenGLWidget* m_videoWidget = nullptr;
    QWidget* m_idleLogoOverlay = nullptr;
    PlayPauseOverlayWidget* m_playPauseOverlay = nullptr;
    BottomControlBar* m_controlBar = nullptr;
    ControlBoxDialog* m_controlBox = nullptr;

    std::unique_ptr<PlaylistController> m_playlistController;
    PlaylistDrawer* m_playlistDrawer = nullptr;

    std::unique_ptr<SubtitleManager> m_subtitleManager;
    QTimer* m_fullscreenIdleTimer = nullptr;
    QTimer* m_singleClickTimer = nullptr;
    bool m_pausedByMinimize = false;
    bool m_pausedByFocusLost = false;
    bool m_alwaysOnTop = false;
};

} // namespace Jonaki
