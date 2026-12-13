#include "MainWindow.h"
#include "TitleBarWidget.h"
#include "BottomControlBar.h"
#include "FramelessWindowHelper.h"
#include "ContextMenuBuilder.h"
#include "PlaylistDrawer.h"
#include "ControlBoxDialog.h"
#include "PreferencesDialog.h"
#include "OpenUrlDialog.h"
#include "JumpToTimeDialog.h"
#include "MediaInfoDialog.h"
#include "SubtitleBrowserDialog.h"
#include "FrameCaptureHelper.h"
#include "PlayPauseOverlayWidget.h"
#include "../playlist/BookmarkManager.h"
#include "../theme/ThemeManager.h"
#include "../network/UrlValidator.h"
#include <QLineEdit>
#include <QTextEdit>
#include <QPlainTextEdit>
#include "../playlist/PlaylistController.h"
#include "../playlist/ResumeStore.h"
#include "../subtitles/SubtitleManager.h"
#include "../core/Constants.h"
#include "../core/Logger.h"
#include "../core/AppPaths.h"
#include "../settings/SettingsManager.h"
#include "../playback/MpvPlaybackEngine.h"
#include "../video/VideoOpenGLWidget.h"
#include "../video/VideoColorUtils.h"
#include "../input/ActionManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStandardPaths>
#include <QDir>
#include <QFileDialog>
#include <QIcon>
#include <QInputDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <sstream>
#include <iomanip>
#include <vector>
#include <QKeyEvent>
#include <QContextMenuEvent>
#include <QMessageBox>
#include <QTimer>
#include <QApplication>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QGuiApplication>
#include <QMenu>
#include <QAction>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace Jonaki {

class IdleLogoOverlay : public QWidget {
public:
    explicit IdleLogoOverlay(QWidget* parent = nullptr)
        : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, false);
        setAutoFillBackground(false);
    }

    void setThemeColors(const QColor& bg, const QColor& fg, const QColor& accent) {
        m_bg = bg;
        m_fg = fg;
        m_accent = accent;
        update();
    }

    void setShowEmblem(bool show) {
        m_showEmblem = show;
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const bool isLight = m_bg.lightness() > 140;
        QColor canvasBg = isLight ? QColor(232, 235, 240) : QColor(18, 18, 22);
        p.fillRect(rect(), canvasBg);

        if (!m_showEmblem || width() < 160 || height() < 90) return;

        // Subtle centered PotPlayer-style vector badge + JonakiPlayer wordmark
        QColor badgeRing = isLight ? QColor(180, 186, 196, 150) : QColor(52, 52, 60, 180);
        QColor badgeFill = isLight ? QColor(220, 224, 232, 160) : QColor(28, 28, 34, 190);
        QColor wordColor = isLight ? QColor(125, 132, 145) : QColor(72, 72, 82);
        QColor accentTri = isLight ? QColor(110, 118, 132) : QColor(82, 82, 92);

        const qreal cx = width() * 0.5;
        const qreal cy = height() * 0.5;

        const qreal r = 24.0;
        const qreal logoCenterX = cx - 84.0;

        p.setPen(QPen(badgeRing, 1.8));
        p.setBrush(badgeFill);
        p.drawEllipse(QPointF(logoCenterX, cy), r, r);

        QPainterPath tri;
        tri.moveTo(logoCenterX - 6.0, cy - 9.0);
        tri.lineTo(logoCenterX + 10.0, cy);
        tri.lineTo(logoCenterX - 6.0, cy + 9.0);
        tri.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(accentTri);
        p.drawPath(tri);

        QFont f("Segoe UI", 21, QFont::DemiBold);
        f.setLetterSpacing(QFont::AbsoluteSpacing, 0.5);
        p.setFont(f);
        p.setPen(wordColor);
        p.drawText(QRectF(logoCenterX + r + 14.0, cy - 22.0, 220.0, 44.0),
                   Qt::AlignLeft | Qt::AlignVCenter, "JonakiPlayer");
    }

private:
    QColor m_bg{QColor(18, 18, 22)};
    QColor m_fg{QColor(82, 82, 92)};
    QColor m_accent{QColor(240, 180, 20)};
    bool m_showEmblem = true;
};

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setupEngine();
    setupUi();
    connectSignals();
    setupShortcuts();
    if (!ThemeManager::instance().isInitialized()) {
        ThemeManager::instance().initialize();
    }
    if (m_playPauseOverlay) {
        m_playPauseOverlay->setSkinModel(ThemeManager::instance().activeModel());
    }
    applyStartupGeometry();
    applyPersistedSettings();
}

MainWindow::~MainWindow() {
    if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->stop();
    if (m_singleClickTimer) m_singleClickTimer->stop();
    if (m_cursorIdleTimer) m_cursorIdleTimer->stop();
    if (m_trayIcon) m_trayIcon->hide();
    if (m_playPauseOverlay) m_playPauseOverlay->stopAndHide();
    if (m_engine) {
        m_engine->setOnStateChanged(nullptr);
        m_engine->setOnTimeChanged(nullptr);
        m_engine->setOnTrackListChanged(nullptr);
        m_engine->setOnError(nullptr);
    }
    FrameCaptureHelper::cancelPendingOperations();
    FrameCaptureHelper::waitForPendingOperations(300);
    if (m_engine) {
        m_engine->cancelPendingCaptures();
    }
    if (m_videoWidget) {
        m_videoWidget->cleanupRenderContext();
    }
    if (m_engine) {
        m_engine->shutdown();
    }
    QCoreApplication::removePostedEvents(this);
}

IPlaybackEngine* MainWindow::engine() const {
    return m_engine.get();
}

void MainWindow::setupEngine() {
    m_engine = std::make_unique<MpvPlaybackEngine>();
    m_engine->setEmbeddedVideoOutput(true);
    if (!m_engine->initialize()) {
        Logger::error("Failed to initialize MpvPlaybackEngine in MainWindow.");
    }

    // Initialize Resume Store SQLite database via AppPaths
    ResumeStore::instance().initialize(AppPaths::resumeDbPath().toStdString());

    m_playlistController = std::make_unique<PlaylistController>(m_engine.get(), this);
    m_subtitleManager = std::make_unique<SubtitleManager>(m_engine.get());
}

void MainWindow::setupUi() {
    setWindowTitle(QString::fromUtf8(APP_NAME.data()) + " v" + QString::fromUtf8(APP_VERSION.data()));
    setWindowIcon(QIcon(":/icons/app_icon.png"));

    // Exactly match measured PotPlayer default dimensions: 723 x 399 px
    resize(723, 399);
    setMinimumSize(300, 160);
    setAcceptDrops(true);

    auto* central = new QWidget(this);
    central->setObjectName("JonakiCentralRoot");
    central->setStyleSheet("#JonakiCentralRoot { background: #121216; border: 1px solid #2c2c32; }");
    setCentralWidget(central);

    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(1, 1, 1, 1);
    rootLayout->setSpacing(0);

    // 1. Top Custom Title Bar (31px, full width)
    m_titleBar = new TitleBarWidget(this);
    m_titleBar->setTitleText(windowTitle());
    m_titleBar->installEventFilter(this);
    rootLayout->addWidget(m_titleBar);

    // 2. Body container: Left column (Video + ControlBar) | Right full-height Playlist Drawer
    auto* bodyContainer = new QWidget(central);
    auto* bodyLayout = new QHBoxLayout(bodyContainer);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    auto* playerColumn = new QWidget(bodyContainer);
    auto* playerLayout = new QVBoxLayout(playerColumn);
    playerLayout->setContentsMargins(0, 0, 0, 0);
    playerLayout->setSpacing(0);

    m_videoWidget = new VideoOpenGLWidget(playerColumn);
    m_videoWidget->setEngine(m_engine.get());
    m_videoWidget->installEventFilter(this);
    playerLayout->addWidget(m_videoWidget, 1);

    m_idleLogoOverlay = new IdleLogoOverlay(m_videoWidget);
    m_idleLogoOverlay->setGeometry(m_videoWidget->rect());

    m_playPauseOverlay = new PlayPauseOverlayWidget(m_videoWidget);
    m_playPauseOverlay->setGeometry(m_videoWidget->rect());

    m_fullscreenIdleTimer = new QTimer(this);
    m_fullscreenIdleTimer->setSingleShot(true);
    m_fullscreenIdleTimer->setInterval(2500);
    connect(m_fullscreenIdleTimer, &QTimer::timeout, this, [this]() {
        if (isFullScreen()) {
            const bool overChrome = (m_titleBar && m_titleBar->underMouse()) ||
                                    (m_controlBar && m_controlBar->underMouse());
            if (overChrome) {
                resetFullscreenIdleTimer();
            } else {
                setFullscreenControlsVisible(false);
            }
        }
    });

    m_singleClickTimer = new QTimer(this);
    m_singleClickTimer->setSingleShot(true);
    m_singleClickTimer->setInterval(QApplication::doubleClickInterval());
    connect(m_singleClickTimer, &QTimer::timeout, this, [this]() {
        std::string action = SettingsManager::instance().getString("Mouse", "LeftSingleClick", "Play/Pause");
        triggerMouseAction(action);
    });

    m_cursorIdleTimer = new QTimer(this);
    m_cursorIdleTimer->setSingleShot(true);
    m_cursorIdleTimer->setInterval(2500);
    connect(m_cursorIdleTimer, &QTimer::timeout, this, [this]() {
        if (!isFullScreen() && m_engine && m_engine->getState() == PlaybackState::Playing &&
            SettingsManager::instance().getBool("Playback", "HideCursorDuringPlayback", true) &&
            m_videoWidget && m_videoWidget->underMouse()) {
            m_videoWidget->setCursor(Qt::BlankCursor);
        }
    });

    // 3. Bottom Skinned Controls (62px)
    m_controlBar = new BottomControlBar(playerColumn);
    m_controlBar->installEventFilter(this);
    playerLayout->addWidget(m_controlBar);

    bodyLayout->addWidget(playerColumn, 1);

    m_playlistDrawer = new PlaylistDrawer(m_playlistController.get(), bodyContainer);
    m_playlistDrawer->setVisible(false); // Collapsed by default, toggled via F8 or bottom button
    bodyLayout->addWidget(m_playlistDrawer);

    rootLayout->addWidget(bodyContainer, 1);

    // Initialize Frameless Aero-Snap Helper
    m_framelessHelper = std::make_unique<FramelessWindowHelper>(this);
    m_framelessHelper->setDraggableWidget(m_titleBar);

    Logger::info("MainWindow PotPlayer layout (723x399) constructed successfully.");
}

void MainWindow::connectSignals() {
    // Title bar signals
    connect(m_titleBar, &TitleBarWidget::mainMenuClicked, this, [this]() {
        auto menu = ContextMenuBuilder::buildMenu(this);
        menu->exec(m_titleBar->mapToGlobal(QPoint(0, m_titleBar->height())));
    });
    connect(m_titleBar, &TitleBarWidget::minimizeClicked, this, &MainWindow::showMinimized);
    connect(m_titleBar, &TitleBarWidget::maximizeRestoreClicked, this, [this]() {
        if (isMaximized()) showNormal();
        else showMaximized();
    });
    connect(m_titleBar, &TitleBarWidget::fullscreenClicked, this, [this]() {
        if (isFullScreen()) showNormal();
        else showFullScreen();
    });
    connect(m_titleBar, &TitleBarWidget::closeClicked, this, &MainWindow::close);
    connect(m_titleBar, &TitleBarWidget::pinClicked, this, &MainWindow::toggleAlwaysOnTop);

    // Control bar signals
    connect(m_controlBar, &BottomControlBar::playClicked, this, [this]() {
        m_engine->play();
        if (m_playPauseOverlay) m_playPauseOverlay->triggerPlay();
    });
    connect(m_controlBar, &BottomControlBar::pauseClicked, this, [this]() {
        m_engine->pause();
        if (m_playPauseOverlay) m_playPauseOverlay->triggerPause();
    });
    connect(m_controlBar, &BottomControlBar::stopClicked, this, [this]() {
        m_engine->stop();
    });
    connect(m_controlBar, &BottomControlBar::openFileClicked, this, &MainWindow::openFileDialog);
    connect(m_controlBar, &BottomControlBar::controlBoxClicked, this, [this]() {
        openControlBox();
    });
    connect(m_controlBar, &BottomControlBar::seekMoved, this, [this](int pos) {
        double duration = m_engine->getDuration();
        if (duration > 0.0) {
            double targetTime = (pos / 1000.0) * duration;
            m_engine->seek(targetTime, true);
        }
    });
    connect(m_controlBar, &BottomControlBar::volumeMoved, this, [this](int vol) {
        m_engine->setVolume(vol);
    });
    connect(m_controlBar, &BottomControlBar::seekStepRequested, this, [this](int deltaSec) {
        if (m_engine) {
            m_engine->seekRelative(static_cast<double>(deltaSec));
            m_engine->showOsdMessage(QString("Seek %1%2s").arg(deltaSec >= 0 ? "+" : "").arg(deltaSec).toStdString());
        }
    });
    connect(m_controlBar, &BottomControlBar::volumeStepRequested, this, [this](int deltaPercent) {
        if (m_engine) {
            int vol = std::clamp(m_engine->getVolume() + deltaPercent, 0, 200);
            m_engine->setVolume(vol);
            if (m_controlBar) m_controlBar->setVolume(vol);
            m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
        }
    });
    connect(m_controlBar, &BottomControlBar::muteToggled, this, [this]() {
        m_engine->setMute(!m_engine->isMute());
        m_controlBar->setMuted(m_engine->isMute());
    });

    connect(m_controlBar, &BottomControlBar::prevClicked, this, [this]() {
        if (m_playlistController) m_playlistController->playPrevious();
    });
    connect(m_controlBar, &BottomControlBar::nextClicked, this, [this]() {
        if (m_playlistController) m_playlistController->playNext();
    });
    connect(m_controlBar, &BottomControlBar::playlistClicked, this, &MainWindow::togglePlaylist);

    connect(m_playlistController.get(), &PlaylistController::currentItemChanged, this,
            [this](int, const PlaylistItem* item) {
                if (item) {
                    m_currentMediaPath = QString::fromStdString(item->filePath);
                    if (m_controlBar) {
                        m_controlBar->setThumbnailMediaPath(m_currentMediaPath);
                    }
                    if (m_titleBar) {
                        QString title = QString::fromStdString(item->title);
                        if (title.isEmpty()) {
                            title = QFileInfo(m_currentMediaPath).fileName();
                        }
                        m_titleBar->setTitleText(title + " - JonakiPlayer");
                    }
                }
            });

    connect(m_playlistDrawer, &PlaylistDrawer::openUrlRequested, this, &MainWindow::openUrlDialog);
    connect(m_playlistDrawer, &PlaylistDrawer::closeRequested, this, [this]() {
        if (m_playlistDrawer && m_playlistDrawer->isVisible()) {
            m_playlistDrawer->setVisible(false);
            if (m_controlBar) m_controlBar->setPlaylistOpen(false);
            if (!isMaximized() && !isFullScreen()) {
                resize(std::max(723, width() - m_playlistDrawer->width()), height());
            }
        }
    });

    // Video viewport mouse interactions & fullscreen idle detection
    connect(m_videoWidget, &VideoOpenGLWidget::leftClicked, this, [this]() {
        if (m_singleClickTimer) {
            m_singleClickTimer->start();
        }
    });
    connect(m_videoWidget, &VideoOpenGLWidget::leftDoubleClicked, this, [this]() {
        if (m_singleClickTimer) {
            m_singleClickTimer->stop();
        }
        std::string action = SettingsManager::instance().getString("Mouse", "LeftDoubleClick", "Fullscreen");
        triggerMouseAction(action);
    });
    connect(m_videoWidget, &VideoOpenGLWidget::middleClicked, this, [this]() {
        std::string action = SettingsManager::instance().getString("Mouse", "MiddleClick", "Fullscreen");
        triggerMouseAction(action);
    });
    connect(m_videoWidget, &VideoOpenGLWidget::ctrlWheelScrolled, this, [this](int deltaY) {
        adjustZoom(deltaY > 0 ? 0.1 : -0.1);
    });
    connect(m_videoWidget, &VideoOpenGLWidget::wheelScrolled, this, [this](int deltaY) {
        std::string wheelAction = SettingsManager::instance().getString("Mouse", "WheelAction", "Volume");
        int steps = (deltaY > 0) ? 1 : -1;
        if (wheelAction == "Volume") {
            int vol = std::clamp(m_engine->getVolume() + steps * 5, 0, 200);
            m_engine->setVolume(vol);
            if (m_controlBar) m_controlBar->setVolume(vol);
            m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
        } else if (wheelAction == "Seek (5 sec)") {
            int jump = SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5);
            m_engine->seekRelative(static_cast<double>(steps * jump));
        }
    });
    connect(m_videoWidget, &VideoOpenGLWidget::mouseMoved, this, [this]() {
        if (m_videoWidget) m_videoWidget->unsetCursor();
        if (isFullScreen()) {
            setFullscreenControlsVisible(true);
            resetFullscreenIdleTimer();
        } else if (m_cursorIdleTimer && m_engine && m_engine->getState() == PlaybackState::Playing) {
            m_cursorIdleTimer->start();
        }
    });

    // Engine callbacks (multi-listener so PlaylistController & --loop are never overwritten)
    m_engine->addOnStateChanged([this](PlaybackState state) {
        QMetaObject::invokeMethod(this, [this, state]() {
            m_controlBar->setPlaying(state == PlaybackState::Playing);
            if (m_idleLogoOverlay) {
                m_idleLogoOverlay->setVisible(state == PlaybackState::Stopped);
            }
        }, Qt::QueuedConnection);
    });

    m_engine->addOnTimeChanged([this](double cur, double dur) {
        double buf = m_engine ? m_engine->getBufferedDuration() : 0.0;
        QMetaObject::invokeMethod(this, [this, cur, dur, buf]() {
            m_controlBar->setPosition(cur, dur);
            m_controlBar->setBufferedDuration(buf);
        }, Qt::QueuedConnection);
    });

    m_engine->setOnChaptersChanged([this](const std::vector<ChapterInfo>& chapters) {
        std::vector<double> times;
        times.reserve(chapters.size());
        for (const auto& ch : chapters) times.push_back(ch.timeSec);
        QMetaObject::invokeMethod(this, [this, times = std::move(times)]() {
            if (m_controlBar) m_controlBar->setChapters(times);
        }, Qt::QueuedConnection);
    });

    m_engine->setOnError([this](PlaybackError err, const std::string& msg) {
        (void)err;
        QMetaObject::invokeMethod(this, [this, msg]() {
            QMessageBox::warning(this, "Playback Error", QString::fromStdString(msg));
        }, Qt::QueuedConnection);
    });

    // Theme changes
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this](const QString& themeId, const SkinThemeModel& model) {
        Q_UNUSED(themeId);
        if (m_titleBar) m_titleBar->applyTheme(model);
        if (m_controlBar) m_controlBar->applyTheme(model);
        if (m_playlistDrawer) m_playlistDrawer->applyTheme(model);
        updateOuterFrameBorder();
        if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
            idleLogo->setThemeColors(model.palette.windowBackground, model.palette.primaryText, model.palette.accentColor);
        }
        if (m_playPauseOverlay) {
            m_playPauseOverlay->setSkinModel(ThemeManager::instance().activeModel());
        }
        if (m_engine) {
            std::string osdCol = model.palette.osdText.isValid() ? model.palette.osdText.name().toStdString() : "#ffffff";
            std::string borderCol = model.palette.borderColor.isValid() ? model.palette.borderColor.name().toStdString() : "#000000";
            m_engine->setOsdColors(osdCol, borderCol);
        }
    });

    // Apply active theme on initial construction
    if (auto active = ThemeManager::instance().activeModel()) {
        if (m_titleBar) m_titleBar->applyTheme(*active);
        if (m_controlBar) m_controlBar->applyTheme(*active);
        if (m_playlistDrawer) m_playlistDrawer->applyTheme(*active);
        updateOuterFrameBorder();
        if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
            idleLogo->setThemeColors(active->palette.windowBackground, active->palette.primaryText, active->palette.accentColor);
        }
    }
}

void MainWindow::setupShortcuts() {
    ActionManager::instance().loadFromSettings();
}

void MainWindow::dispatchPlayerAction(PlayerAction act) {
    switch (act) {
        case PlayerAction::Play: if (m_engine) m_engine->play(); break;
        case PlayerAction::Pause: if (m_engine) m_engine->pause(); break;
        case PlayerAction::TogglePlayPause: togglePlayPauseWithOverlay(); break;
        case PlayerAction::Stop: if (m_engine) m_engine->stop(); break;
        case PlayerAction::JumpToBeginning:
            if (m_engine) {
                m_engine->seek(0.0, true);
                m_engine->showOsdMessage("Jump to Beginning (00:00:00)");
            }
            break;
        case PlayerAction::JumpToTime: openJumpToTimeDialog(); break;
        case PlayerAction::SeekForwardSmall:
            if (m_engine) m_engine->seekRelativeWithMode(
                SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5),
                SettingsManager::instance().getBool("Playback", "JumpKeyframe", true));
            break;
        case PlayerAction::SeekBackwardSmall:
            if (m_engine) m_engine->seekRelativeWithMode(
                -SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5),
                SettingsManager::instance().getBool("Playback", "JumpKeyframe", true));
            break;
        case PlayerAction::SeekForwardMedium:
            if (m_engine) m_engine->seekRelativeWithMode(
                SettingsManager::instance().getInt("Playback", "MediumJumpSec", 30),
                SettingsManager::instance().getBool("Playback", "JumpKeyframe", true));
            break;
        case PlayerAction::SeekBackwardMedium:
            if (m_engine) m_engine->seekRelativeWithMode(
                -SettingsManager::instance().getInt("Playback", "MediumJumpSec", 30),
                SettingsManager::instance().getBool("Playback", "JumpKeyframe", true));
            break;
        case PlayerAction::SeekForwardLarge:
            if (m_engine) m_engine->seekRelativeWithMode(
                SettingsManager::instance().getInt("Playback", "LongJumpSec", 60),
                SettingsManager::instance().getBool("Playback", "JumpKeyframe", true));
            break;
        case PlayerAction::SeekBackwardLarge:
            if (m_engine) m_engine->seekRelativeWithMode(
                -SettingsManager::instance().getInt("Playback", "LongJumpSec", 60),
                SettingsManager::instance().getBool("Playback", "JumpKeyframe", true));
            break;
        case PlayerAction::StepFrameForward: if (m_engine) m_engine->stepFrame(1); break;
        case PlayerAction::StepFrameBackward: if (m_engine) m_engine->stepFrame(-1); break;
        case PlayerAction::VolumeUp:
            if (m_engine) {
                int vol = std::min(200, m_engine->getVolume() + 5);
                m_engine->setVolume(vol);
                if (m_controlBar) m_controlBar->setVolume(vol);
                m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
            }
            break;
        case PlayerAction::VolumeDown:
            if (m_engine) {
                int vol = std::max(0, m_engine->getVolume() - 5);
                m_engine->setVolume(vol);
                if (m_controlBar) m_controlBar->setVolume(vol);
                m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
            }
            break;
        case PlayerAction::ToggleMute:
            if (m_engine) {
                bool m = !m_engine->isMute();
                m_engine->setMute(m);
                if (m_controlBar) m_controlBar->setMuted(m);
                m_engine->showOsdMessage(m ? "Audio: Muted" : "Audio: Unmuted");
            }
            break;
        case PlayerAction::SpeedUp:
            if (m_engine) m_engine->setSpeed(std::min(3.0, m_engine->getSpeed() + 0.1));
            break;
        case PlayerAction::SpeedDown:
            if (m_engine) m_engine->setSpeed(std::max(0.2, m_engine->getSpeed() - 0.1));
            break;
        case PlayerAction::SpeedReset:
            if (m_engine) m_engine->setSpeed(1.0);
            break;
        case PlayerAction::NextTrack: if (m_playlistController) m_playlistController->playNext(); break;
        case PlayerAction::PreviousTrack: if (m_playlistController) m_playlistController->playPrevious(); break;
        case PlayerAction::ToggleFullscreen:
            if (isFullScreen()) showNormal(); else showFullScreen();
            break;
        case PlayerAction::ToggleFillMode:
            if (m_engine) m_engine->setVideoFillMode(!m_engine->isVideoFillMode());
            break;
        case PlayerAction::ToggleAlwaysOnTop: toggleAlwaysOnTop(); break;
        case PlayerAction::ToggleDesktopMode: toggleDesktopMode(); break;
        case PlayerAction::TogglePlaylist: togglePlaylist(); break;
        case PlayerAction::ToggleControlBox: openControlBox(); break;
        case PlayerAction::OpenPreferences: openPreferencesDialog(); break;
        case PlayerAction::OpenMediaInfo: openMediaInfoDialog(); break;
        case PlayerAction::ShowPlaybackInfoOsd: showPlaybackInfoOsd(); break;
        case PlayerAction::OpenFile: openFileDialog(); break;
        case PlayerAction::OpenFolder: {
            QString dir = QFileDialog::getExistingDirectory(this, "Open Media Folder");
            if (!dir.isEmpty() && m_playlistController) {
                m_playlistController->addPath(dir);
                if (m_playlistController->model()->rowCount() > 0) m_playlistController->playIndex(0);
            }
            break;
        }
        case PlayerAction::OpenUrl: openUrlDialog(); break;
        case PlayerAction::LoadSubtitle: {
            QString file = QFileDialog::getOpenFileName(this, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi)");
            if (!file.isEmpty() && m_engine) {
                m_lastExternalSubPath = file;
                m_engine->loadExternalSubtitle(file.toStdString());
            }
            break;
        }
        case PlayerAction::ReloadSubtitles:
            if (m_engine) { m_engine->reloadSubtitles(); m_engine->showOsdMessage("Subtitles: Reloaded"); }
            break;
        case PlayerAction::SubtitleBrowser: openSubtitleBrowser(); break;
        case PlayerAction::CycleAudioTrack: cycleAudioTrack(); break;
        case PlayerAction::CycleSubtitleTrack: cycleSubtitleTrack(); break;
        case PlayerAction::ToggleSubtitles: if (m_subtitleManager) m_subtitleManager->toggleVisibility(); break;
        case PlayerAction::SubDelaySlower:
            if (m_subtitleManager) m_subtitleManager->adjustDelay(-SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5));
            break;
        case PlayerAction::SubDelayFaster:
            if (m_subtitleManager) m_subtitleManager->adjustDelay(SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5));
            break;
        case PlayerAction::SubDelayReset: if (m_subtitleManager) m_subtitleManager->resetDelay(); break;
        case PlayerAction::AudioDelaySlower:
            if (m_engine) m_engine->setAudioDelay(m_engine->getAudioDelay() - 0.05);
            break;
        case PlayerAction::AudioDelayFaster:
            if (m_engine) m_engine->setAudioDelay(m_engine->getAudioDelay() + 0.05);
            break;
        case PlayerAction::AudioDelayReset: if (m_engine) m_engine->setAudioDelay(0.0); break;
        case PlayerAction::ToggleEqualizer:
            if (m_engine) m_engine->setEqualizerEnabled(!m_engine->isEqualizerEnabled());
            break;
        case PlayerAction::ToggleNormalizer:
            if (m_engine) m_engine->setAudioNormalization(!m_engine->isAudioNormalizationEnabled());
            break;
        case PlayerAction::CycleShader: cyclePixelShader(); break;
        case PlayerAction::CaptureSourceFrame: FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Video, this); break;
        case PlayerAction::CaptureScreenFrame: FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Subtitles, this); break;
        case PlayerAction::CopySourceFrame: FrameCaptureHelper::captureToClipboard(m_engine.get(), CaptureMode::Video, this); break;
        case PlayerAction::CopyScreenFrame: FrameCaptureHelper::captureToClipboard(m_engine.get(), CaptureMode::Subtitles, this); break;
        case PlayerAction::ToggleSequentialCapture: FrameCaptureHelper::toggleSequentialCapture(m_engine.get(), this); break;
        case PlayerAction::ToggleRecording: FrameCaptureHelper::toggleRecording(m_engine.get()); break;
        case PlayerAction::LoopSetA: if (m_engine) m_engine->setLoopPointA(m_engine->getCurrentTime()); break;
        case PlayerAction::LoopSetB: if (m_engine) m_engine->setLoopPointB(m_engine->getCurrentTime()); break;
        case PlayerAction::LoopToggle: if (m_engine) m_engine->toggleLoop(); break;
        case PlayerAction::AddBookmark: addBookmarkAtCurrentPos(); break;
        case PlayerAction::ZoomIn: adjustZoom(0.1); break;
        case PlayerAction::ZoomOut: adjustZoom(-0.1); break;
        case PlayerAction::ZoomReset: resetZoomAndPan(); break;
        case PlayerAction::ExitApplication: close(); break;
        default: break;
    }
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    // 1. Check user-customized hotkey overrides first
    PlayerAction customAct{};
    if (ActionManager::instance().matchAction(event, customAct, true)) {
        dispatchPlayerAction(customAct);
        return;
    }

    // 2. Multimedia hardware keys
    if (SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) {
        switch (event->key()) {
            case Qt::Key_MediaPlay:
                if (m_engine) m_engine->play();
                return;
            case Qt::Key_MediaPause:
                if (m_engine) m_engine->pause();
                return;
            case Qt::Key_MediaTogglePlayPause:
                togglePlayPauseWithOverlay();
                return;
            case Qt::Key_MediaStop:
                if (m_engine) m_engine->stop();
                return;
            case Qt::Key_MediaNext:
                if (m_playlistController) m_playlistController->playNext();
                return;
            case Qt::Key_MediaPrevious:
                if (m_playlistController) m_playlistController->playPrevious();
                return;
            default:
                break;
        }
    }

    const Qt::KeyboardModifiers mods = event->modifiers();
    switch (event->key()) {
        case Qt::Key_Space:
            if (mods & Qt::ControlModifier) {
                if (m_engine) m_engine->stop();
            } else {
                togglePlayPauseWithOverlay();
            }
            break;
        case Qt::Key_S:
            if ((mods & Qt::ControlModifier) && (mods & Qt::AltModifier)) {
                if (m_engine) m_engine->stop();
            } else if (mods == Qt::NoModifier) {
                cyclePixelShader();
            }
            break;
        case Qt::Key_F:
            if (m_engine) m_engine->stepFrame(1);
            break;
        case Qt::Key_D:
            if (m_engine) m_engine->stepFrame(-1);
            break;
        case Qt::Key_Right: {
            int sec = SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5);
            if (mods & Qt::ControlModifier) {
                sec = SettingsManager::instance().getInt("Playback", "MediumJumpSec", 30);
            } else if (mods & Qt::ShiftModifier) {
                sec = SettingsManager::instance().getInt("Playback", "LongJumpSec", 60);
            }
            if (m_engine) {
                bool keyframe = SettingsManager::instance().getBool("Playback", "JumpKeyframe", true);
                m_engine->seekRelativeWithMode(static_cast<double>(sec), keyframe);
                std::string msg = "Seek +" + std::to_string(sec) + "s";
                if (SettingsManager::instance().getBool("OSD", "ShowPlaybackTime", true) && m_engine->getDuration() > 0.0) {
                    int cur = std::max(0, static_cast<int>(m_engine->getCurrentTime()));
                    int dur = std::max(0, static_cast<int>(m_engine->getDuration()));
                    msg += QString(" (%1:%2 / %3:%4)")
                               .arg(cur / 60, 2, 10, QChar('0')).arg(cur % 60, 2, 10, QChar('0'))
                               .arg(dur / 60, 2, 10, QChar('0')).arg(dur % 60, 2, 10, QChar('0')).toStdString();
                }
                m_engine->showOsdMessage(msg);
            }
            break;
        }
        case Qt::Key_Left: {
            int sec = SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5);
            if (mods & Qt::ControlModifier) {
                sec = SettingsManager::instance().getInt("Playback", "MediumJumpSec", 30);
            } else if (mods & Qt::ShiftModifier) {
                sec = SettingsManager::instance().getInt("Playback", "LongJumpSec", 60);
            }
            if (m_engine) {
                bool keyframe = SettingsManager::instance().getBool("Playback", "JumpKeyframe", true);
                m_engine->seekRelativeWithMode(-static_cast<double>(sec), keyframe);
                std::string msg = "Seek -" + std::to_string(sec) + "s";
                if (SettingsManager::instance().getBool("OSD", "ShowPlaybackTime", true) && m_engine->getDuration() > 0.0) {
                    int cur = std::max(0, static_cast<int>(m_engine->getCurrentTime()));
                    int dur = std::max(0, static_cast<int>(m_engine->getDuration()));
                    msg += QString(" (%1:%2 / %3:%4)")
                               .arg(cur / 60, 2, 10, QChar('0')).arg(cur % 60, 2, 10, QChar('0'))
                               .arg(dur / 60, 2, 10, QChar('0')).arg(dur % 60, 2, 10, QChar('0')).toStdString();
                }
                m_engine->showOsdMessage(msg);
            }
            break;
        }
        case Qt::Key_Up:
            if (m_engine) {
                int vol = std::min(200, m_engine->getVolume() + 5);
                m_engine->setVolume(vol);
                if (m_controlBar) m_controlBar->setVolume(vol);
                m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
            }
            break;
        case Qt::Key_Down:
            if (m_engine) {
                int vol = std::max(0, m_engine->getVolume() - 5);
                m_engine->setVolume(vol);
                if (m_controlBar) m_controlBar->setVolume(vol);
                m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
            }
            break;
        case Qt::Key_M:
            if (m_engine) {
                bool muted = !m_engine->isMute();
                m_engine->setMute(muted);
                if (m_controlBar) m_controlBar->setMuted(muted);
                m_engine->showOsdMessage(muted ? "Audio: Muted" : "Audio: Unmuted");
            }
            break;
        case Qt::Key_X:
            if (m_engine && mods == Qt::NoModifier) {
                double s = std::max(0.2, m_engine->getSpeed() - 0.1);
                m_engine->setSpeed(s);
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(1) << "Speed: " << s << "x";
                m_engine->showOsdMessage(ss.str());
            }
            break;
        case Qt::Key_Z:
            if (m_engine && mods == Qt::NoModifier) {
                m_engine->setSpeed(1.0);
                m_engine->showOsdMessage("Speed: 1.0x");
            }
            break;
        case Qt::Key_F7:
            openControlBox();
            break;
        case Qt::Key_F8:
            togglePlaylist();
            break;
        case Qt::Key_PageDown:
            if (m_playlistController) m_playlistController->playNext();
            break;
        case Qt::Key_PageUp:
            if (m_playlistController) m_playlistController->playPrevious();
            break;
        case Qt::Key_Less:
        case Qt::Key_Comma:
            if (event->modifiers() & Qt::ShiftModifier) {
                if (m_engine) {
                    double d = m_engine->getAudioDelay() - 0.05;
                    m_engine->setAudioDelay(d);
                    std::ostringstream ss;
                    ss << std::fixed << std::setprecision(2);
                    ss << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
                    m_engine->showOsdMessage(ss.str());
                }
            } else {
                double step = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
                if (m_subtitleManager) m_subtitleManager->adjustDelay(-step);
            }
            break;
        case Qt::Key_Greater:
        case Qt::Key_Period:
            if (event->modifiers() & Qt::ShiftModifier) {
                if (m_engine) {
                    double d = m_engine->getAudioDelay() + 0.05;
                    m_engine->setAudioDelay(d);
                    std::ostringstream ss;
                    ss << std::fixed << std::setprecision(2);
                    ss << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
                    m_engine->showOsdMessage(ss.str());
                }
            } else {
                double step = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
                if (m_subtitleManager) m_subtitleManager->adjustDelay(step);
            }
            break;
        case Qt::Key_Question:
        case Qt::Key_Slash:
            if ((event->modifiers() & Qt::ShiftModifier) || event->key() == Qt::Key_Question) {
                if (m_engine) {
                    m_engine->setAudioDelay(0.0);
                    m_engine->showOsdMessage("Audio Sync: 0.00 s (Default)");
                }
            } else {
                if (m_subtitleManager) m_subtitleManager->resetDelay();
            }
            break;
        case Qt::Key_C:
            if (mods & Qt::ControlModifier) {
                QWidget* focused = focusWidget();
                if (focused && (qobject_cast<QLineEdit*>(focused) ||
                                qobject_cast<QTextEdit*>(focused) ||
                                qobject_cast<QPlainTextEdit*>(focused))) {
                    QMainWindow::keyPressEvent(event);
                    return;
                }
                if (mods & Qt::AltModifier) {
                    FrameCaptureHelper::captureToClipboard(m_engine.get(), CaptureMode::Subtitles, this);
                } else {
                    FrameCaptureHelper::captureToClipboard(m_engine.get(), CaptureMode::Video, this);
                }
            } else if (m_engine && mods == Qt::NoModifier) {
                double s = std::min(3.0, m_engine->getSpeed() + 0.1);
                m_engine->setSpeed(s);
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(1) << "Speed: " << s << "x";
                m_engine->showOsdMessage(ss.str());
            }
            break;
        case Qt::Key_N:
            if (event->modifiers() & Qt::ShiftModifier) {
                if (m_engine) {
                    bool norm = !m_engine->isAudioNormalizationEnabled();
                    m_engine->setAudioNormalization(norm);
                    m_engine->showOsdMessage(norm ? "Normalizer: Enabled" : "Normalizer: Disabled");
                }
            }
            break;
        case Qt::Key_F6:
            if (event->modifiers() & Qt::ControlModifier) {
                if (m_engine) {
                    static const std::vector<std::pair<std::string, std::string>> ratios = {
                        {"default", "Default (Source)"},
                        {"16:9", "16:9"},
                        {"4:3", "4:3"},
                        {"16:10", "16:10"},
                        {"1:1", "1:1"}
                    };
                    std::string cur = m_engine->getAspectRatio();
                    int nextIdx = 0;
                    for (size_t i = 0; i < ratios.size(); ++i) {
                        if (ratios[i].first == cur) {
                            nextIdx = (i + 1) % ratios.size();
                            break;
                        }
                    }
                    m_engine->setAspectRatio(ratios[nextIdx].first);
                    m_engine->showOsdMessage("Aspect Ratio: " + ratios[nextIdx].second);
                }
            }
            break;
        case Qt::Key_H:
            if (event->modifiers() & Qt::AltModifier) {
                if (m_subtitleManager) m_subtitleManager->toggleVisibility();
            } else if (mods == Qt::NoModifier) {
                addBookmarkAtCurrentPos();
            }
            break;
        case Qt::Key_A:
            if (mods & Qt::AltModifier) {
                cycleAudioTrack();
            } else if (mods & Qt::ControlModifier) {
                FrameCaptureHelper::toggleRecording(m_engine.get());
            }
            break;
        case Qt::Key_L:
            if (mods & Qt::AltModifier) {
                cycleSubtitleTrack();
            }
            break;
        case Qt::Key_Backspace:
            if (m_engine) {
                m_engine->seek(0.0, true);
                m_engine->showOsdMessage("Jump to Beginning (00:00:00)");
            }
            break;
        case Qt::Key_Tab:
            showPlaybackInfoOsd();
            break;
        case Qt::Key_BracketLeft: // '['
            if (m_engine) {
                if (event->modifiers() & Qt::ShiftModifier) {
                    m_engine->clearLoopPointA();
                } else {
                    m_engine->setLoopPointA(m_engine->getCurrentTime());
                }
                m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case Qt::Key_BracketRight: // ']'
            if (m_engine) {
                if (event->modifiers() & Qt::ShiftModifier) {
                    m_engine->clearLoopPointB();
                } else {
                    m_engine->setLoopPointB(m_engine->getCurrentTime());
                }
                m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case Qt::Key_Backslash: // '\'
            if (m_engine) {
                m_engine->toggleLoop();
                m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case Qt::Key_F1:
            if (mods & Qt::ControlModifier) {
                openMediaInfoDialog();
            } else {
                QMessageBox::about(this, "About JonakiPlayer",
                                   "JonakiPlayer v" + QString::fromUtf8(APP_VERSION.data()) +
                                   "\nClean-Room PotPlayer Reimplementation\nC++20, Qt 6, libmpv");
            }
            break;
        case Qt::Key_G:
            if (mods & Qt::ControlModifier) {
                FrameCaptureHelper::toggleSequentialCapture(m_engine.get(), this);
            } else if (mods == Qt::NoModifier) {
                openJumpToTimeDialog();
            }
            break;
        case Qt::Key_F5:
            openPreferencesDialog();
            break;
        case Qt::Key_Escape:
            if (isFullScreen()) {
                showNormal();
            } else {
                QMainWindow::keyPressEvent(event);
            }
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (mods & Qt::ControlModifier) {
                if (m_engine) {
                    bool nextFill = !m_engine->isVideoFillMode();
                    m_engine->setVideoFillMode(nextFill);
                    m_engine->showOsdMessage(nextFill ? "Aspect Mode: Stretch / Fill" : "Aspect Mode: Fit Inside");
                }
            } else if (mods & Qt::ShiftModifier) {
                toggleDesktopMode();
            } else {
                if (isFullScreen()) showNormal();
                else showFullScreen();
            }
            break;
        case Qt::Key_Plus:
        case Qt::Key_Equal:
            adjustZoom(0.1);
            break;
        case Qt::Key_Minus:
        case Qt::Key_Underscore:
            adjustZoom(-0.1);
            break;
        case Qt::Key_0:
            if (mods & Qt::ControlModifier) {
                resetZoomAndPan();
            }
            break;
        case Qt::Key_1:
            if (!(mods & Qt::KeypadModifier) && mods == Qt::NoModifier) snapWindowToScale(0.5);
            break;
        case Qt::Key_2:
            if (mods & Qt::KeypadModifier) {
                if (m_engine) m_engine->setVideoPan(m_engine->getVideoPanX(), m_engine->getVideoPanY() + 0.05);
            } else if (mods == Qt::NoModifier) {
                snapWindowToScale(1.0);
            }
            break;
        case Qt::Key_3:
            if (!(mods & Qt::KeypadModifier) && mods == Qt::NoModifier) snapWindowToScale(1.5);
            break;
        case Qt::Key_4:
            if (mods & Qt::KeypadModifier) {
                if (m_engine) m_engine->setVideoPan(m_engine->getVideoPanX() - 0.05, m_engine->getVideoPanY());
            } else if (mods == Qt::NoModifier) {
                snapWindowToScale(2.0);
            }
            break;
        case Qt::Key_5:
            if (mods & Qt::KeypadModifier) resetZoomAndPan();
            break;
        case Qt::Key_6:
            if ((mods & Qt::KeypadModifier) && m_engine) {
                m_engine->setVideoPan(m_engine->getVideoPanX() + 0.05, m_engine->getVideoPanY());
            }
            break;
        case Qt::Key_8:
            if ((mods & Qt::KeypadModifier) && m_engine) {
                m_engine->setVideoPan(m_engine->getVideoPanX(), m_engine->getVideoPanY() - 0.05);
            }
            break;
        case Qt::Key_Q:
            if (mods == Qt::NoModifier) adjustVideoColor(0, 0, 0, 0, true);
            break;
        case Qt::Key_W:
            if (mods == Qt::NoModifier) adjustVideoColor(-5, 0, 0, 0);
            break;
        case Qt::Key_E:
            if (mods & Qt::ControlModifier) {
                if (mods & Qt::AltModifier) {
                    FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Subtitles, this);
                } else {
                    FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Video, this);
                }
            } else if (mods & Qt::AltModifier) {
                openSubtitleBrowser();
            } else if (mods & Qt::ShiftModifier) {
                if (m_engine) {
                    bool eq = !m_engine->isEqualizerEnabled();
                    m_engine->setEqualizerEnabled(eq);
                    m_engine->showOsdMessage(eq ? "Equalizer: Enabled" : "Equalizer: Disabled");
                }
            } else if (mods == Qt::NoModifier) {
                adjustVideoColor(+5, 0, 0, 0);
            }
            break;
        case Qt::Key_R:
            if (mods == Qt::NoModifier) adjustVideoColor(0, -5, 0, 0);
            break;
        case Qt::Key_T:
            if (mods & Qt::ControlModifier) {
                toggleAlwaysOnTop();
            } else if (mods == Qt::NoModifier) {
                adjustVideoColor(0, +5, 0, 0);
            }
            break;
        case Qt::Key_Y:
            if ((mods & Qt::ControlModifier) && (mods & Qt::AltModifier)) {
                if (m_engine) {
                    m_engine->reloadSubtitles();
                    m_engine->showOsdMessage("Subtitles: Reloaded");
                }
            } else if (mods == Qt::NoModifier) {
                adjustVideoColor(0, 0, -5, 0);
            }
            break;
        case Qt::Key_U:
            if (mods & Qt::ControlModifier) {
                openUrlDialog();
            } else if (mods == Qt::NoModifier) {
                adjustVideoColor(0, 0, +5, 0);
            }
            break;
        case Qt::Key_I:
            if (mods & Qt::ControlModifier) {
                if (m_engine) {
                    std::string cur = m_engine->getDeinterlacing();
                    std::string next = (cur == "off" || cur.empty()) ? "auto" : (cur == "auto" ? "on" : "off");
                    m_engine->setDeinterlacing(next);
                    std::string label = (next == "off" ? "Off" : (next == "auto" ? "Auto" : "On"));
                    m_engine->showOsdMessage("Deinterlacing: " + label);
                }
            } else if (mods == Qt::NoModifier) {
                adjustVideoColor(0, 0, 0, -5);
            }
            break;
        case Qt::Key_O:
            if (mods & Qt::AltModifier) {
                QString file = QFileDialog::getOpenFileName(this, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi)");
                if (!file.isEmpty() && m_engine) {
                    m_lastExternalSubPath = file;
                    m_engine->loadExternalSubtitle(file.toStdString());
                    m_engine->showOsdMessage("Subtitle loaded: " + QFileInfo(file).fileName().toStdString());
                }
            } else if (mods & Qt::ControlModifier) {
                openFileDialog();
            } else if (mods == Qt::NoModifier) {
                adjustVideoColor(0, 0, 0, +5);
            }
            break;
        default:
            QMainWindow::keyPressEvent(event);
            break;
    }
}

void MainWindow::contextMenuEvent(QContextMenuEvent* event) {
    auto menu = ContextMenuBuilder::buildMenu(this);
    menu->exec(event->globalPos());
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    const auto urls = event->mimeData()->urls();
    if (!urls.isEmpty() && m_playlistController) {
        QStringList paths;
        for (const auto& u : urls) {
            QString lp = u.toLocalFile();
            if (!lp.isEmpty()) paths.append(lp);
        }
        m_playlistController->addPaths(paths);
        if (m_playlistController->currentIndex() == -1 && m_playlistController->model()->rowCount() > 0) {
            m_playlistController->playIndex(0);
        }
    }
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    if (m_framelessHelper && m_framelessHelper->handleNativeEvent(eventType, message, result)) {
        return true;
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::openUrlDialog() {
    OpenUrlDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        QString url = dlg.getUrl();
        bool processSubtitles = dlg.isProcessSubtitlesEnabled();
        if (!url.isEmpty()) {
            if (m_subtitleManager) {
                m_subtitleManager->setNetworkSubtitleProcessingEnabled(processSubtitles);
            }
            if (m_engine) {
                m_engine->setSubtitleVisibility(processSubtitles);
            }
            if (m_playlistController) {
                m_playlistController->addPath(url);
                int lastIdx = m_playlistController->model()->rowCount() - 1;
                m_playlistController->playIndex(lastIdx);
            } else if (m_engine) {
                m_engine->loadMedia(url.toStdString());
            }
        }
    }
}

void MainWindow::openPreferencesDialog(int categoryIndex, int subPageIndex) {
    PreferencesDialog dlg(this);
    dlg.setPlaybackEngine(m_engine.get());
    dlg.selectCategoryAndSubPage(categoryIndex, subPageIndex);
    connect(&dlg, &PreferencesDialog::settingsApplied, this, [this]() {
        applyPersistedSettings();
    });
    dlg.exec();
}

void MainWindow::openFileDialog() {
    QString file = QFileDialog::getOpenFileName(
        this,
        "Open Media or Playlist",
        "",
        "Media & Playlists (*.mp4 *.mkv *.avi *.mov *.wmv *.flv *.webm *.ts *.m2ts *.mp3 *.flac *.wav *.aac *.ogg *.m4a *.opus *.dpl *.m3u *.m3u8);;All Files (*.*)");
    if (!file.isEmpty()) {
        openMediaPath(file);
    }
}

void MainWindow::openMediaPath(const QString& pathOrUrl) {
    if (pathOrUrl.isEmpty()) return;

    QString ext = QFileInfo(pathOrUrl).suffix().toLower();
    if ((ext == "dpl" || ext == "m3u" || ext == "m3u8") && m_playlistController) {
        m_playlistController->addPath(pathOrUrl);
        if (m_playlistController->model()->rowCount() > 0) {
            m_playlistController->playIndex(0);
        }
        return;
    }

    if (m_playlistController) {
        int beforeCount = m_playlistController->model()->rowCount();
        m_playlistController->addPath(pathOrUrl);
        int afterCount = m_playlistController->model()->rowCount();
        if (afterCount > beforeCount) {
            m_playlistController->playIndex(afterCount - 1);
            if (beforeCount == 0 && !UrlValidator::isValidMediaUrl(pathOrUrl) &&
                SettingsManager::instance().getBool("Playback", "AutoAddSimilarFiles", true)) {
                QFileInfo fi(pathOrUrl);
                QStringList entries = fi.dir().entryList(QDir::Files | QDir::NoSymLinks, QDir::Name);
                QStringList siblings;
                const QString curAbs = fi.absoluteFilePath();
                for (const QString& entry : entries) {
                    QString cand = fi.dir().filePath(entry);
                    if (QFileInfo(cand).absoluteFilePath() != curAbs) {
                        siblings.append(cand);
                    }
                }
                if (!siblings.isEmpty()) {
                    m_playlistController->addPaths(siblings);
                }
            }
        } else if (m_engine) {
            m_engine->loadMedia(pathOrUrl.toStdString());
        }
    } else if (m_engine) {
        m_engine->loadMedia(pathOrUrl.toStdString());
    }

    if (m_subtitleManager && !UrlValidator::isValidMediaUrl(pathOrUrl)) {
        m_subtitleManager->autoLoadMatchingSubtitles(pathOrUrl.toStdString());
        QStringList matched = m_subtitleManager->findMatchingSubtitles(pathOrUrl.toStdString());
        if (!matched.isEmpty()) m_lastExternalSubPath = matched.last();
        else m_lastExternalSubPath.clear();
    }
    m_currentMediaPath = pathOrUrl;
    if (m_titleBar) {
        QString label = UrlValidator::isValidMediaUrl(pathOrUrl)
                            ? UrlValidator::sanitizeForLogging(pathOrUrl)
                            : QFileInfo(pathOrUrl).fileName();
        if (!label.isEmpty()) {
            m_titleBar->setTitleText(label + " - JonakiPlayer");
            if (SettingsManager::instance().getBool("OSD", "ShowFilename", true) && m_engine) {
                std::string osdText = label.toStdString();
                if (SettingsManager::instance().getBool("OSD", "ShowCodecInfo", false)) {
                    std::string vc = m_engine->getVideoCodec();
                    std::string hw = m_engine->getActiveHwdecDecoder();
                    if (!vc.empty()) osdText += " [" + vc + " / " + (hw.empty() ? "sw" : hw) + "]";
                }
                m_engine->showOsdMessage(osdText,
                                         SettingsManager::instance().getInt("OSD", "DurationMs", 1500));
            }
        }
    }
    recordRecentFile(pathOrUrl);
}

void MainWindow::openJumpToTimeDialog() {
    if (!m_engine) return;
    PlaybackTelemetry tel = m_engine->getTelemetry();
    JumpToTimeDialog dlg(m_engine->getCurrentTime(), m_engine->getDuration(), tel.estimatedVfFps, this);
    if (dlg.exec() == QDialog::Accepted) {
        m_engine->seek(dlg.targetSeconds(), true);
    }
}

void MainWindow::openMediaInfoDialog() {
    MediaInfoDialog dlg(m_engine.get(), this);
    dlg.exec();
}

void MainWindow::openSubtitleBrowser() {
    SubtitleBrowserDialog dlg(m_engine.get(), m_subtitleManager.get(), m_lastExternalSubPath, this);
    dlg.exec();
}

void MainWindow::addBookmarkAtCurrentPos() {
    if (!m_engine || m_currentMediaPath.isEmpty()) return;
    int64_t ms = static_cast<int64_t>(std::max(0.0, m_engine->getCurrentTime()) * 1000.0);
    if (BookmarkManager::addBookmark(m_currentMediaPath, ms)) {
        int sec = static_cast<int>(ms / 1000);
        m_engine->showOsdMessage(
            QString::asprintf("Bookmark Added (%02d:%02d:%02d)", sec / 3600, (sec % 3600) / 60, sec % 60).toStdString());
    }
}

void MainWindow::toggleDesktopMode() {
    m_desktopMode = !m_desktopMode;
    if (m_desktopMode) {
        if (m_titleBar) m_titleBar->setVisible(false);
        if (m_controlBar) m_controlBar->setVisible(false);
        setWindowFlags((windowFlags() & ~Qt::WindowStaysOnTopHint) | Qt::WindowStaysOnBottomHint);
        if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
            setGeometry(scr->availableGeometry());
        }
        show();
        if (m_engine) m_engine->showOsdMessage("Desktop Mode: Enabled (Shift+Enter to Exit)");
    } else {
        setWindowFlags(windowFlags() & ~Qt::WindowStaysOnBottomHint);
        if (m_titleBar) m_titleBar->setVisible(true);
        if (m_controlBar) m_controlBar->setVisible(true);
        showNormal();
        if (m_engine) m_engine->showOsdMessage("Desktop Mode: Disabled");
    }
}

void MainWindow::ensureTrayIcon() {
    if (m_trayIcon) return;
    m_trayIcon = new QSystemTrayIcon(QIcon(":/icons/app_icon.png"), this);
    m_trayIcon->setToolTip("JonakiPlayer");
    auto* trayMenu = new QMenu(this);
    trayMenu->addAction("Show / Restore", this, [this]() {
        showNormal();
        raise();
        activateWindow();
    });
    trayMenu->addAction("Play / Pause", this, [this]() { togglePlayPauseWithOverlay(); });
    trayMenu->addSeparator();
    trayMenu->addAction("Exit", this, &MainWindow::close);
    m_trayIcon->setContextMenu(trayMenu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::DoubleClick || reason == QSystemTrayIcon::Trigger) {
            showNormal();
            raise();
            activateWindow();
        }
    });
}

void MainWindow::minimizeToTray() {
    ensureTrayIcon();
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        m_trayIcon->show();
        hide();
    } else {
        showMinimized();
    }
}

void MainWindow::setWindowOpacityPercent(int percent) {
    int p = std::clamp(percent, 25, 100);
    setWindowOpacity(p / 100.0);
    if (m_engine) {
        m_engine->showOsdMessage("Window Opacity: " + std::to_string(p) + "%");
    }
}

QString MainWindow::resolveShaderDir() const {
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates;
    const QByteArray envShaders = qgetenv("JONAKI_SHADERS_DIR");
    if (!envShaders.isEmpty()) {
        candidates.append(QString::fromLocal8Bit(envShaders));
    }
    candidates.append({
        appDir + "/shaders",
        appDir + "/../shaders",
        appDir + "/../../resources/shaders",
        appDir + "/../share/jonaki/shaders",
        "shaders",
        "resources/shaders",
        "../resources/shaders",
        "/usr/share/jonaki/shaders",
        "/usr/local/share/jonaki/shaders"
    });
    for (const QString& c : candidates) {
        if (QDir(c).exists() && !QDir(c).entryList({"*.glsl"}, QDir::Files).isEmpty()) {
            return QDir(c).absolutePath();
        }
    }
    return {};
}

void MainWindow::applyPixelShader(const QString& shaderFile) {
    if (!m_engine) return;
    if (shaderFile.isEmpty()) {
        m_activeShader.clear();
        m_engine->setGlslShaders({});
        m_engine->showOsdMessage("Pixel Shader: Off");
        return;
    }
    QString dir = resolveShaderDir();
    if (dir.isEmpty()) return;
    QString full = QDir(dir).filePath(shaderFile);
    if (QFileInfo::exists(full)) {
        m_activeShader = shaderFile;
        m_engine->setGlslShaders({full.toStdString()});
        m_engine->showOsdMessage("Pixel Shader: " + QFileInfo(shaderFile).completeBaseName().toStdString());
    }
}

void MainWindow::cyclePixelShader() {
    static const QStringList shaders = {
        "", "sharpen.glsl", "denoise.glsl", "grayscale.glsl", "invert.glsl", "night_vision.glsl", "levels_16_235.glsl"
    };
    int idx = shaders.indexOf(m_activeShader);
    int next = (idx + 1) % shaders.size();
    applyPixelShader(shaders[next]);
}

void MainWindow::openControlBox(int initialTab) {
    if (!m_controlBox) {
        m_controlBox = new ControlBoxDialog(
            m_engine.get(),
            m_playlistController.get(),
            m_subtitleManager.get(),
            m_controlBar,
            this);
    }
    if (m_controlBox->isVisible() && initialTab < 0) {
        m_controlBox->hide();
        return;
    }
    m_controlBox->syncFromEngine();
    if (initialTab >= 0 && m_controlBox->tabWidget() && initialTab < m_controlBox->tabWidget()->count()) {
        m_controlBox->tabWidget()->setCurrentIndex(initialTab);
    }
    // Dock cleanly beside the player if room permits, or center-offset over the player
    if (!m_controlBox->isVisible()) {
        QPoint desired = frameGeometry().topRight() + QPoint(6, 32);
        if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
            QRect avail = scr->availableGeometry();
            if (desired.x() + m_controlBox->width() > avail.right()) {
                desired = frameGeometry().topRight() - QPoint(m_controlBox->width() + 12, -38);
            }
            desired.setX(std::clamp(desired.x(), avail.left(), avail.right() - m_controlBox->width()));
            desired.setY(std::clamp(desired.y(), avail.top(), avail.bottom() - m_controlBox->height()));
        }
        m_controlBox->move(desired);
    }
    m_controlBox->show();
    m_controlBox->raise();
    m_controlBox->activateWindow();
}

void MainWindow::adjustZoom(double delta) {
    if (!m_engine) return;
    double z = std::clamp(m_engine->getVideoZoom() + delta, -1.5, 3.0);
    m_engine->setVideoZoom(z);
    if (m_controlBox && m_controlBox->isVisible()) m_controlBox->syncFromEngine();
    int pct = static_cast<int>(std::round(std::pow(2.0, z) * 100.0));
    m_engine->showOsdMessage("Zoom: " + std::to_string(pct) + "%");
}

void MainWindow::resetZoomAndPan() {
    if (!m_engine) return;
    m_engine->resetVideoZoomAndPan();
    if (m_controlBox && m_controlBox->isVisible()) m_controlBox->syncFromEngine();
    m_engine->showOsdMessage("Zoom: 100% (Reset)");
}

void MainWindow::snapWindowToScale(double scale) {
    if (isFullScreen()) showNormal();
    if (isMaximized()) showNormal();

    int vw = 720;
    int vh = 405;
    if (m_engine) {
        int dw = 0, dh = 0;
        if (m_engine->getVideoDimensions(dw, dh) && dw > 0 && dh > 0) {
            vw = dw;
            vh = dh;
        }
    }

    int chromeW = (m_playlistDrawer && m_playlistDrawer->isVisible()) ? m_playlistDrawer->width() : 0;
    int chromeH = (m_titleBar ? m_titleBar->height() : 31) + (m_controlBar ? m_controlBar->height() : 62) + 2;
    int targetW = std::max(300, static_cast<int>(std::round(vw * scale)) + chromeW + 2);
    int targetH = std::max(160, static_cast<int>(std::round(vh * scale)) + chromeH);

    if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
        QRect avail = scr->availableGeometry();
        targetW = std::min(targetW, avail.width());
        targetH = std::min(targetH, avail.height());
    }
    resize(targetW, targetH);

    if (m_engine) {
        int pct = static_cast<int>(std::round(scale * 100.0));
        m_engine->showOsdMessage("Window Size: " + std::to_string(pct) + "%");
    }
}

void MainWindow::adjustVideoColor(int db, int dc, int ds, int dh, bool reset) {
    if (!m_engine) return;
    int b = reset ? 0 : std::clamp(m_engine->getVideoBrightness() + db, -100, 100);
    int c = reset ? 0 : std::clamp(m_engine->getVideoContrast() + dc, -100, 100);
    int s = reset ? 0 : std::clamp(m_engine->getVideoSaturation() + ds, -100, 100);
    int h = reset ? 0 : std::clamp(m_engine->getVideoHue() + dh, -100, 100);
    m_engine->setVideoColor(b, c, s, h);
    auto& sm = SettingsManager::instance();
    sm.setInt("Video", "Brightness", b);
    sm.setInt("Video", "Contrast", c);
    sm.setInt("Video", "Saturation", engineSaturationToRaw(s));
    sm.setInt("Video", "Hue", h);
    if (m_controlBox && m_controlBox->isVisible()) m_controlBox->syncFromEngine();

    if (reset) {
        m_engine->showOsdMessage("Video Color: Reset");
    } else if (db != 0) {
        m_engine->showOsdMessage("Brightness: " + std::to_string(b));
    } else if (dc != 0) {
        m_engine->showOsdMessage("Contrast: " + std::to_string(c));
    } else if (ds != 0) {
        m_engine->showOsdMessage("Saturation: " + std::to_string(s));
    } else if (dh != 0) {
        m_engine->showOsdMessage("Hue: " + std::to_string(h));
    }
}

QStringList MainWindow::recentFiles() const {
    std::string raw = SettingsManager::instance().getString("History", "RecentFiles", "");
    if (raw.empty()) return {};
    QStringList list = QString::fromStdString(raw).split(";;", Qt::SkipEmptyParts);
    return list;
}

void MainWindow::recordRecentFile(const QString& pathOrUrl) {
    QString trimmed = pathOrUrl.trimmed();
    if (trimmed.isEmpty()) return;
    QStringList list = recentFiles();
    list.removeAll(trimmed);
    list.prepend(trimmed);
    while (list.size() > 12) list.removeLast();
    SettingsManager::instance().setString("History", "RecentFiles", list.join(";;").toStdString());
}

void MainWindow::clearRecentFiles() {
    SettingsManager::instance().setString("History", "RecentFiles", "");
}

void MainWindow::applyStartupGeometry() {
    auto& sm = SettingsManager::instance();
    std::string sizePref = sm.getString("Startup", "WindowSize", "723x399 (PotPlayer Baseline)");
    int targetW = 723;
    int targetH = 399;
    if (sizePref.rfind("960x540", 0) == 0) {
        targetW = 960;
        targetH = 540;
    } else if (sizePref.rfind("Last Closed", 0) == 0) {
        targetW = std::clamp(sm.getInt("Window", "Width", 723), 300, 3840);
        targetH = std::clamp(sm.getInt("Window", "Height", 399), 160, 2160);
    }
    resize(targetW, targetH);

    if (sm.getBool("Startup", "RestorePosition", true)) {
        int px = sm.getInt("Window", "PosX", -99999);
        int py = sm.getInt("Window", "PosY", -99999);
        if (px != -99999 && py != -99999) {
            if (QScreen* scr = QGuiApplication::screenAt(QPoint(px + targetW / 2, py + targetH / 2))) {
                QRect avail = scr->availableGeometry();
                px = std::clamp(px, avail.left(), std::max(avail.left(), avail.right() - targetW));
                py = std::clamp(py, avail.top(), std::max(avail.top(), avail.bottom() - targetH));
                move(px, py);
            }
        }
    }
}

void MainWindow::applyPersistedSettings() {
    auto& sm = SettingsManager::instance();
    bool showTooltips = sm.getBool("General", "ShowTooltips", true);
    if (m_titleBar) m_titleBar->setTooltipsEnabled(showTooltips);
    if (m_controlBar) m_controlBar->setTooltipsEnabled(showTooltips);

    if (m_engine) {
        m_engine->setAspectRatio(sm.getString("Video", "AspectRatio", "Default"));
        m_engine->setDeinterlacing(sm.getString("Video", "DeinterlaceMode", "off"));
        m_engine->setHwdecProfile(sm.getString("Video", "HwDec", "auto-safe"));
        m_engine->setColorRange(sm.getString("Video", "ColorRange", "Auto"));
        m_engine->setAutoRotate(sm.getBool("General", "AutoRotate", true));
        m_engine->setPreventScreenSaver(sm.getBool("Playback", "PreventScreenSaver", true));
        m_engine->setNetworkCacheKb(sm.getInt("Filter", "NetworkCacheKb", 8192));
        m_engine->setDecoderThreads(sm.getBool("Filter", "MultiThreadDecoding", true) ? 0 : 1);
        m_engine->setNormalizerParams(
            sm.getDouble("Audio", "NormTargetPeak", 0.95),
            sm.getInt("Audio", "NormMaxGain", 10));
        m_engine->setAudioNormalization(sm.getBool("Audio", "Normalization", false));

        std::string bandsStr = sm.getString("Audio", "EqualizerBands", "0;0;0;0;0;0;0;0;0;0");
        std::stringstream ss(bandsStr);
        std::string token;
        int bandIdx = 0;
        while (std::getline(ss, token, ';') && bandIdx < 10) {
            try {
                m_engine->setEqualizerBand(bandIdx, std::stod(token));
            } catch (...) {
                m_engine->setEqualizerBand(bandIdx, 0.0);
            }
            ++bandIdx;
        }
        m_engine->setEqualizerEnabled(sm.getBool("Audio", "EqualizerEnabled", false));
        m_engine->setAudioDelay(sm.getDouble("Audio", "AudioDelay", 0.0));
        m_engine->setAudioDevice(sm.getString("Audio", "OutputDevice", "auto"));
        m_engine->setSpeakerChannels(
            sm.getString("Audio", "SpeakerChannels", "Stereo (2.0 channels)"),
            sm.getBool("Audio", "ExpandStereo", false));
        m_engine->setAudioPassthrough(sm.getBool("Audio", "PassThrough", false));

        int brightness = sm.getInt("Video", "Brightness", 0);
        int contrast = sm.getInt("Video", "Contrast", 0);
        int satRaw = sm.getInt("Video", "Saturation", 66);
        int saturation = rawSaturationToEngine(satRaw);
        int hue = sm.getInt("Video", "Hue", 0);
        m_engine->setVideoColor(brightness, contrast, saturation, hue);

        int defVol = std::clamp(sm.getInt("Startup", "DefaultVolume", sm.getInt("Playback", "Volume", 100)), 0, 200);
        if (m_engine->getState() == PlaybackState::Stopped) {
            m_engine->setVolume(defVol);
            if (m_controlBar) m_controlBar->setVolume(defVol);
        }

        m_engine->setSubtitleStyle(
            sm.getString("Subtitles", "FontName", "sans-serif"),
            sm.getInt("Subtitles", "FontSize", 24),
            sm.getString("Subtitles", "FontColor", "#FFFFFFFF"),
            sm.getInt("Subtitles", "BorderSize", 2));
        m_engine->setSubtitleStyleExtended(
            sm.getBool("Subtitles", "Bold", false),
            sm.getBool("Subtitles", "Italic", false),
            sm.getBool("Subtitles", "OpaqueBox", false),
            sm.getInt("Subtitles", "ShadowOffset", 1),
            sm.getBool("Subtitles", "RenderInMargins", true));
        m_engine->setSubtitleMargin(sm.getInt("Subtitles", "VerticalMargin", 90));
        m_engine->configureOsdStyle(
            sm.getString("OSD", "FontName", "Segoe UI"),
            sm.getInt("OSD", "FontSize", 20));
    }
    if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
        std::string logoType = sm.getString("Logo", "Type", "Jonaki Default");
        idleLogo->setShowEmblem(logoType != "Blank");
    }
    if (m_subtitleManager) {
        m_subtitleManager->setVisibility(sm.getBool("Subtitles", "ShowSubtitles", true));
    }
    if (m_playlistController) {
        int rep = sm.getInt("Playback", "RepeatMode", 0);
        if (rep == 1) m_playlistController->setPlaybackOrder(PlaybackOrder::RepeatOne);
        else if (rep == 2) m_playlistController->setPlaybackOrder(PlaybackOrder::RepeatAll);
        else m_playlistController->setPlaybackOrder(PlaybackOrder::Sequential);
    }
}

void MainWindow::togglePlayPauseWithOverlay() {
    if (!m_engine) return;
    PlaybackState before = m_engine->getState();
    m_engine->togglePlayPause();
    if (m_playPauseOverlay) {
        if (before == PlaybackState::Playing) m_playPauseOverlay->triggerPause();
        else m_playPauseOverlay->triggerPlay();
    }
}

void MainWindow::triggerMouseAction(const std::string& actionName) {
    if (actionName == "Play/Pause") {
        togglePlayPauseWithOverlay();
    } else if (actionName == "Fullscreen") {
        if (isFullScreen()) showNormal();
        else showFullScreen();
    }
}

void MainWindow::resetFullscreenIdleTimer() {
    if (m_fullscreenIdleTimer && isFullScreen()) {
        m_fullscreenIdleTimer->start();
    }
}

void MainWindow::setFullscreenControlsVisible(bool visible) {
    if (m_titleBar) m_titleBar->setVisible(visible);
    if (m_controlBar) m_controlBar->setVisible(visible);
    if (m_videoWidget) {
        if (visible) m_videoWidget->unsetCursor();
        else m_videoWidget->setCursor(Qt::BlankCursor);
    }
}

void MainWindow::updateOuterFrameBorder() {
    auto* cw = centralWidget();
    if (!cw) return;
    const bool borderless = isFullScreen() || isMaximized();
    if (auto* lay = cw->layout()) {
        lay->setContentsMargins(borderless ? 0 : 1, borderless ? 0 : 1, borderless ? 0 : 1, borderless ? 0 : 1);
    }
    auto active = ThemeManager::instance().activeModel();
    QString bgHex = (active && active->palette.windowBackground.isValid()) ? active->palette.windowBackground.name() : "#121216";
    QString borderHex = (active && active->palette.borderColor.isValid()) ? active->palette.borderColor.name() : "#2c2c32";
    if (borderless) {
        cw->setStyleSheet(QString("#JonakiCentralRoot { background: %1; border: none; }").arg(bgHex));
    } else {
        cw->setStyleSheet(QString("#JonakiCentralRoot { background: %1; border: 1px solid %2; }").arg(bgHex, borderHex));
    }
}

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        if (m_titleBar) {
            m_titleBar->setMaximized(isMaximized());
        }
        updateOuterFrameBorder();
        if (isFullScreen()) {
            setFullscreenControlsVisible(true);
            resetFullscreenIdleTimer();
        } else {
            if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->stop();
            setFullscreenControlsVisible(true);
        }

        if (m_engine) {
            bool pauseOnMin = SettingsManager::instance().getBool("General", "PauseOnMinimize", true);
            if (isMinimized()) {
                if (pauseOnMin && m_engine->getState() == PlaybackState::Playing) {
                    m_pausedByMinimize = true;
                    m_engine->pause();
                }
            } else if (m_pausedByMinimize) {
                m_pausedByMinimize = false;
                if (m_engine->getState() == PlaybackState::Paused) {
                    m_engine->play();
                }
            }
        }
    } else if (event->type() == QEvent::ActivationChange && m_engine) {
        bool pauseOnBlur = SettingsManager::instance().getBool("General", "PauseOnFocusLost", false);
        if (!isActiveWindow()) {
            if (pauseOnBlur && !QApplication::activeModalWidget() && m_engine->getState() == PlaybackState::Playing) {
                m_pausedByFocusLost = true;
                m_engine->pause();
            }
        } else if (m_pausedByFocusLost) {
            m_pausedByFocusLost = false;
            if (m_engine->getState() == PlaybackState::Paused) {
                m_engine->play();
            }
        }
    }
}

void MainWindow::toggleAlwaysOnTop() {
    m_alwaysOnTop = !m_alwaysOnTop;
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    if (hwnd) {
        // Use native SetWindowPos to toggle WS_EX_TOPMOST in-place with zero HWND recreation/flicker
        SetWindowPos(hwnd,
                     m_alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                     0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
#else
    bool wasFullScreen = isFullScreen();
    bool wasMaximized = isMaximized();
    setWindowFlag(Qt::WindowStaysOnTopHint, m_alwaysOnTop);
    if (wasFullScreen) showFullScreen();
    else if (wasMaximized) showMaximized();
    else show();
#endif

    if (m_titleBar) {
        m_titleBar->setPinned(m_alwaysOnTop);
    }
    if (m_engine) {
        m_engine->showOsdMessage(m_alwaysOnTop ? "Always on Top: Enabled" : "Always on Top: Disabled");
    }
}

void MainWindow::cycleAudioTrack() {
    if (!m_engine) return;
    auto tracks = m_engine->getTracks();
    std::vector<TrackInfo> audioTracks;
    for (const auto& t : tracks) {
        if (t.type == "audio") audioTracks.push_back(t);
    }
    if (audioTracks.empty()) {
        m_engine->showOsdMessage("Audio Track: None available");
        return;
    }
    size_t nextIdx = 0;
    for (size_t i = 0; i < audioTracks.size(); ++i) {
        if (audioTracks[i].selected) {
            nextIdx = (i + 1) % audioTracks.size();
            break;
        }
    }
    const auto& next = audioTracks[nextIdx];
    m_engine->selectTrack("audio", next.id);
    std::string label = !next.title.empty() ? next.title : (!next.language.empty() ? next.language : ("Track " + std::to_string(next.id)));
    m_engine->showOsdMessage("Audio Track: " + label);
}

void MainWindow::cycleSubtitleTrack() {
    if (!m_engine) return;
    auto tracks = m_engine->getTracks();
    std::vector<TrackInfo> subTracks;
    for (const auto& t : tracks) {
        if (t.type == "sub") subTracks.push_back(t);
    }
    if (subTracks.empty()) {
        m_engine->showOsdMessage("Subtitle Track: None available");
        return;
    }
    size_t nextIdx = 0;
    for (size_t i = 0; i < subTracks.size(); ++i) {
        if (subTracks[i].selected) {
            nextIdx = (i + 1) % subTracks.size();
            break;
        }
    }
    const auto& next = subTracks[nextIdx];
    m_engine->selectTrack("sub", next.id);
    std::string label = !next.title.empty() ? next.title : (!next.language.empty() ? next.language : ("Track " + std::to_string(next.id)));
    m_engine->showOsdMessage("Subtitle Track: " + label);
}

void MainWindow::showPlaybackInfoOsd() {
    if (!m_engine) return;
    PlaybackTelemetry tel = m_engine->getTelemetry();
    std::ostringstream ss;
    ss << "File: " << (m_titleBar ? m_titleBar->windowTitle().toStdString() : "JonakiPlayer");
    if (m_playlistController) {
        const PlaylistItem* item = m_playlistController->model()->getItem(m_playlistController->currentIndex());
        if (item && !item->title.empty()) {
            ss.str("");
            ss << "Title: " << item->title;
        }
    }
    if (!tel.videoCodec.empty()) {
        ss << "\nVideo: " << tel.videoCodec
           << " | HWDEC: " << (tel.hwdecCurrent.empty() ? "no" : tel.hwdecCurrent);
        if (tel.estimatedVfFps > 0.0) {
            ss << std::fixed << std::setprecision(2) << " | " << tel.estimatedVfFps << " fps";
        }
    }
    if (!tel.audioCodec.empty()) {
        ss << "\nAudio: " << tel.audioCodec;
    }
    ss << std::fixed << std::setprecision(1)
       << "\nVolume: " << m_engine->getVolume() << "%"
       << " | Speed: " << m_engine->getSpeed() << "x";
    m_engine->showOsdMessage(ss.str(), 3000);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_videoWidget && event->type() == QEvent::Resize) {
        if (m_idleLogoOverlay) m_idleLogoOverlay->setGeometry(m_videoWidget->rect());
        if (m_playPauseOverlay) m_playPauseOverlay->setGeometry(m_videoWidget->rect());
    }
    if ((watched == m_titleBar || watched == m_controlBar) &&
        (event->type() == QEvent::MouseMove || event->type() == QEvent::Enter) &&
        isFullScreen()) {
        resetFullscreenIdleTimer();
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::togglePlaylist() {
    if (m_playlistDrawer) {
        bool vis = !m_playlistDrawer->isVisible();
        m_playlistDrawer->setVisible(vis);
        if (m_controlBar) m_controlBar->setPlaylistOpen(vis);
        if (!isMaximized() && !isFullScreen()) {
            if (vis) {
                resize(width() + m_playlistDrawer->width(), height());
            } else {
                resize(std::max(723, width() - m_playlistDrawer->width()), height());
            }
        }
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_playlistDrawer) {
        m_playlistDrawer->saveActiveAlbum();
    }
    if (!isMaximized() && !isFullScreen()) {
        auto& sm = SettingsManager::instance();
        int saveW = width();
        if (m_playlistDrawer && m_playlistDrawer->isVisible()) {
            saveW = std::max(300, saveW - m_playlistDrawer->width());
        }
        sm.setInt("Window", "Width", saveW);
        sm.setInt("Window", "Height", height());
        sm.setInt("Window", "PosX", x());
        sm.setInt("Window", "PosY", y());
        sm.saveToFile(AppPaths::configFilePath().toStdString());
    }
    if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->stop();
    if (m_singleClickTimer) m_singleClickTimer->stop();
    if (m_cursorIdleTimer) m_cursorIdleTimer->stop();
    if (m_trayIcon) m_trayIcon->hide();
    if (m_playPauseOverlay) m_playPauseOverlay->stopAndHide();
    if (m_engine) {
        m_engine->setOnStateChanged(nullptr);
        m_engine->setOnTimeChanged(nullptr);
        m_engine->setOnTrackListChanged(nullptr);
        m_engine->setOnError(nullptr);
    }
    FrameCaptureHelper::cancelPendingOperations();
    FrameCaptureHelper::waitForPendingOperations(300);
    if (m_engine) {
        m_engine->cancelPendingCaptures();
    }
    if (m_videoWidget) {
        m_videoWidget->cleanupRenderContext();
    }
    if (m_engine) {
        m_engine->shutdown();
    }
    QCoreApplication::removePostedEvents(this);
    QMainWindow::closeEvent(event);
}

} // namespace Jonaki
