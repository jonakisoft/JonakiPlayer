#pragma once

#include <QMainWindow>
#include <QTimer>
#include <QSystemTrayIcon>
#include <memory>
#include "../input/ActionManager.h"
#include "../playlist/BookmarkManager.h"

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
class MprisController;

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
    void openJumpToTimeDialog();
    void openMediaInfoDialog();
    void openSubtitleBrowser();
    void openFilterManagerDialog();
    void openChapterBookmarkDialog();
    void openSceneBrowserDialog(int initialMode = 0);
    void openAbRepeatListDialog();
    void openShaderStackDialog(int initialTab = 0);
    void openExtendCropDialog();
    void openFileNavigatorDialog();
    void openEditFavoritesDialog();
    void setFinishAction(int action);
    void requestExplicitExit();
    bool isAudioStretchEnabled() const;
    void createThumbnailSheet();
    void copyCurrentSubtitle();
    void openPlaybackFinishedDialog();
    void openSkipIntroOutroDialog();
    void setAudioVisualizationMode(int mode);
    void toggleCompactAudioMode();
    bool isCompactAudioMode() const { return m_compactAudioMode; }
    void addBookmarkAtCurrentPos();
    void toggleDesktopMode();
    void minimizeToTray();
    void restoreFromTray();
    void triggerBossKey();
    QStringList favoriteItems() const;
    void addFavoriteItem(const QString& path);
    void clearFavorites();
    void setWindowOpacityPercent(int percent);
    void applyPixelShader(const QString& shaderFile);
    void togglePixelShader(const QString& shaderFile);
    void clearPixelShaders();
    void cyclePixelShader();
    QStringList availableShaders() const;
    QStringList activeShaders() const { return m_activeShaders; }
    QString activeShader() const { return m_activeShaders.isEmpty() ? QString() : m_activeShaders.first(); }
    QString shaderDirectoryPath() const { return resolveShaderDir(); }
    QString currentMediaPath() const { return m_currentMediaPath; }
    void togglePlaylist();
    void toggleAlwaysOnTop();
    void setOnTopMode(int mode);
    int onTopMode() const { return m_onTopMode; }
    bool isAlwaysOnTop() const { return m_alwaysOnTop; }
    void cycleAudioTrack();
    void cycleSubtitleTrack();
    void cycleSecondarySubtitleTrack();
    void showPlaybackInfoOsd();
    void showShortInfoOsd();
    void adjustZoom(double delta);
    void resetZoomAndPan();
    void snapWindowToScale(double scale);
    void openCustomWindowSizeDialog();
    void closePlayback();
    void reopenLastItem();
    void adjustVideoColor(int db, int dc, int ds, int dh, bool reset = false);
    QStringList recentFiles() const;
    QStringList recentFolders() const;
    void clearRecentFiles();
    void setTouchMode(bool enabled);
    bool isTouchMode() const;

    PlaylistController* playlistController() const { return m_playlistController.get(); }
    BottomControlBar* controlBar() const { return m_controlBar; }
    TitleBarWidget* titleBar() const { return m_titleBar; }
    ControlBoxDialog* controlBox() const { return m_controlBox; }
    PlaylistDrawer* playlistDrawer() const { return m_playlistDrawer; }
    void syncControlBox();
    void togglePlayPauseWithOverlay();
    void triggerPlayerAction(PlayerAction act) { dispatchPlayerAction(act); }
    void refreshBookmarkMarkers();
    void applyEffectiveSubBottomMargin();
    void applyAutoRotateForMedia();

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
    void applyStartupGeometry();
    void applyPersistedSettings();
    void dispatchPlayerAction(PlayerAction act);
    void triggerMouseAction(const std::string& actionName);
    void resetFullscreenIdleTimer();
    void setFullscreenControlsVisible(bool visible);
    void updateOuterFrameBorder();
    void updateEffectiveAlwaysOnTop();
    void recordRecentFile(const QString& pathOrUrl);
    QString resolveShaderDir() const;
    QString activeExternalSubtitlePath() const;
    int dockedPlaylistWidth() const;
    void ensureTrayIcon();
    int activeEmbeddedSubtitleOrder() const;
    void reloadAbRepeatSections();
    void deleteMediaFileWithRetry(const QString& victim, int playlistRow, int attempt = 0);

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
    std::unique_ptr<MprisController> m_mpris;

    std::unique_ptr<SubtitleManager> m_subtitleManager;
    QTimer* m_fullscreenIdleTimer = nullptr;
    QTimer* m_singleClickTimer = nullptr;
    QTimer* m_cursorIdleTimer = nullptr;
    QTimer* m_sleepTimer = nullptr;
    QSystemTrayIcon* m_trayIcon = nullptr;
    QString m_currentMediaPath;
    QString m_skippedIntroForPath;
    QString m_skippedOutroForPath;
    QString m_lastExternalSubPath;
    QStringList m_activeShaders;
    int m_finishAction = 0; // 0=Nothing, 1=ClosePlayback, 2=ExitApp
    bool m_pausedByMinimize = false;
    bool m_pausedByFocusLost = false;
    bool m_bossPaused = false;
    bool m_bossMuted = false;
    bool m_wasMaximizedBeforeTray = false;
    bool m_wasFullScreenBeforeTray = false;
    bool m_wasControlBoxVisible = false;
    bool m_cueBoundaryAdvancing = false;
    bool m_cueSettledForIndex = false;
    std::vector<MediaRepeatSection> m_abSections;
    int m_abSectionIdx = -1;
    bool m_abDelayActive = false;
    bool m_lastAbWasActive = false;
    double m_lastAbObservedSec = -1.0;
    int m_onTopMode = 0; // 0=Never, 1=Always, 2=While Playing, 3=While Playing Fullscreen
    bool m_alwaysOnTop = false;
    bool m_desktopMode = false;
    bool m_fitToVideoOnLoad = false;
    bool m_compactAudioMode = false;
    bool m_audioOnlyMode = false;
    bool m_explicitExitRequested = false;
    QSize m_preCompactSize{723, 399};
};

} // namespace Jonaki
