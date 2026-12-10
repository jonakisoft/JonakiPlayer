#include "MainWindow.h"
#include "TitleBarWidget.h"
#include "BottomControlBar.h"
#include "FramelessWindowHelper.h"
#include "ContextMenuBuilder.h"
#include "PlaylistDrawer.h"
#include "PreferencesDialog.h"
#include "OpenUrlDialog.h"
#include "FrameCaptureHelper.h"
#include "PlayPauseOverlayWidget.h"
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

namespace Jonaki {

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
    applyPersistedSettings();
}

MainWindow::~MainWindow() {
    if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->stop();
    if (m_singleClickTimer) m_singleClickTimer->stop();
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
    central->setStyleSheet("background: #000000;");
    setCentralWidget(central);

    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // 1. Top Custom Title Bar (31px)
    m_titleBar = new TitleBarWidget(this);
    m_titleBar->setTitleText(windowTitle());
    rootLayout->addWidget(m_titleBar);

    // 2. Middle area: Video Viewport + Dockable Playlist Drawer
    auto* middleContainer = new QWidget(central);
    auto* middleLayout = new QHBoxLayout(middleContainer);
    middleLayout->setContentsMargins(0, 0, 0, 0);
    middleLayout->setSpacing(0);

    m_videoWidget = new VideoOpenGLWidget(middleContainer);
    m_videoWidget->setEngine(m_engine.get());
    m_videoWidget->installEventFilter(this);
    middleLayout->addWidget(m_videoWidget, 1);

    m_playPauseOverlay = new PlayPauseOverlayWidget(m_videoWidget);
    m_playPauseOverlay->setGeometry(m_videoWidget->rect());

    m_fullscreenIdleTimer = new QTimer(this);
    m_fullscreenIdleTimer->setSingleShot(true);
    m_fullscreenIdleTimer->setInterval(2500);
    connect(m_fullscreenIdleTimer, &QTimer::timeout, this, [this]() {
        if (isFullScreen()) {
            setFullscreenControlsVisible(false);
        }
    });

    m_singleClickTimer = new QTimer(this);
    m_singleClickTimer->setSingleShot(true);
    m_singleClickTimer->setInterval(QApplication::doubleClickInterval());
    connect(m_singleClickTimer, &QTimer::timeout, this, [this]() {
        std::string action = SettingsManager::instance().getString("Mouse", "LeftSingleClick", "Play/Pause");
        triggerMouseAction(action);
    });

    m_playlistDrawer = new PlaylistDrawer(m_playlistController.get(), middleContainer);
    m_playlistDrawer->setVisible(false); // Collapsed by default, toggled via F8 or bottom button
    middleLayout->addWidget(m_playlistDrawer);

    rootLayout->addWidget(middleContainer, 1);

    // 3. Bottom Skinned Controls (62px)
    m_controlBar = new BottomControlBar(this);
    rootLayout->addWidget(m_controlBar);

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
        openPreferencesDialog(2, 2);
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
                if (item && m_titleBar) {
                    QString title = QString::fromStdString(item->title);
                    if (title.isEmpty()) {
                        title = QFileInfo(QString::fromStdString(item->filePath)).fileName();
                    }
                    m_titleBar->setTitleText(title + " - JonakiPlayer");
                }
            });

    connect(m_playlistDrawer, &PlaylistDrawer::closeRequested, this, [this]() {
        if (m_playlistDrawer && m_playlistDrawer->isVisible()) {
            m_playlistDrawer->setVisible(false);
            resize(std::max(723, width() - m_playlistDrawer->width()), height());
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
        if (isFullScreen()) {
            setFullscreenControlsVisible(true);
            resetFullscreenIdleTimer();
        }
    });

    // Engine callbacks (multi-listener so PlaylistController & --loop are never overwritten)
    m_engine->addOnStateChanged([this](PlaybackState state) {
        QMetaObject::invokeMethod(this, [this, state]() {
            m_controlBar->setPlaying(state == PlaybackState::Playing);
        }, Qt::QueuedConnection);
    });

    m_engine->addOnTimeChanged([this](double cur, double dur) {
        QMetaObject::invokeMethod(this, [this, cur, dur]() {
            m_controlBar->setPosition(cur, dur);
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
        if (centralWidget()) {
            centralWidget()->setStyleSheet(QString("background: %1;").arg(model.palette.windowBackground.name()));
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
        if (centralWidget()) {
            centralWidget()->setStyleSheet(QString("background: %1;").arg(active->palette.windowBackground.name()));
        }
    }
}

void MainWindow::setupShortcuts() {
    // Initialize central ActionManager catalog for keybinding lookup & menu parity
    (void)ActionManager::instance().getAllActions();
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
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
                m_engine->seekRelative(static_cast<double>(sec));
                m_engine->showOsdMessage("Seek +" + std::to_string(sec) + "s");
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
                m_engine->seekRelative(-static_cast<double>(sec));
                m_engine->showOsdMessage("Seek -" + std::to_string(sec) + "s");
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
            openPreferencesDialog(2, 2);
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
        case Qt::Key_E:
            if (event->modifiers() & Qt::ControlModifier) {
                if (event->modifiers() & Qt::AltModifier) {
                    FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Subtitles, this);
                } else {
                    FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Video, this);
                }
            } else if (event->modifiers() & Qt::ShiftModifier) {
                if (m_engine) {
                    bool eq = !m_engine->isEqualizerEnabled();
                    m_engine->setEqualizerEnabled(eq);
                    m_engine->showOsdMessage(eq ? "Equalizer: Enabled" : "Equalizer: Disabled");
                }
            }
            break;
        case Qt::Key_U:
            if (event->modifiers() & Qt::ControlModifier) {
                openUrlDialog();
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
        case Qt::Key_I:
            if (event->modifiers() & Qt::ControlModifier) {
                if (m_engine) {
                    std::string cur = m_engine->getDeinterlacing();
                    std::string next = (cur == "off" || cur.empty()) ? "auto" : (cur == "auto" ? "on" : "off");
                    m_engine->setDeinterlacing(next);
                    std::string label = (next == "off" ? "Off" : (next == "auto" ? "Auto" : "On"));
                    m_engine->showOsdMessage("Deinterlacing: " + label);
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
            }
            break;
        case Qt::Key_A:
            if (mods & Qt::AltModifier) {
                cycleAudioTrack();
            }
            break;
        case Qt::Key_L:
            if (mods & Qt::AltModifier) {
                cycleSubtitleTrack();
            }
            break;
        case Qt::Key_T:
            if (mods & Qt::ControlModifier) {
                toggleAlwaysOnTop();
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
        case Qt::Key_O:
            if (mods & Qt::AltModifier) {
                QString file = QFileDialog::getOpenFileName(this, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi)");
                if (!file.isEmpty() && m_engine) {
                    m_engine->loadExternalSubtitle(file.toStdString());
                    m_engine->showOsdMessage("Subtitle loaded: " + QFileInfo(file).fileName().toStdString());
                }
            } else if (mods & Qt::ControlModifier) {
                openFileDialog();
            }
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
            QMessageBox::about(this, "About JonakiPlayer",
                               "JonakiPlayer v" + QString::fromUtf8(APP_VERSION.data()) +
                               "\nClean-Room PotPlayer Reimplementation\nC++20, Qt 6, libmpv");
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
            if (isFullScreen()) showNormal();
            else showFullScreen();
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
        } else if (m_engine) {
            m_engine->loadMedia(pathOrUrl.toStdString());
        }
    } else if (m_engine) {
        m_engine->loadMedia(pathOrUrl.toStdString());
    }

    if (m_subtitleManager && !UrlValidator::isValidMediaUrl(pathOrUrl)) {
        m_subtitleManager->autoLoadMatchingSubtitles(pathOrUrl.toStdString());
    }
    if (m_titleBar) {
        QString label = UrlValidator::isValidMediaUrl(pathOrUrl)
                            ? UrlValidator::sanitizeForLogging(pathOrUrl)
                            : QFileInfo(pathOrUrl).fileName();
        if (!label.isEmpty()) {
            m_titleBar->setTitleText(label + " - JonakiPlayer");
        }
    }
}

void MainWindow::applyPersistedSettings() {
    auto& sm = SettingsManager::instance();
    if (m_engine) {
        m_engine->setAspectRatio(sm.getString("Video", "AspectRatio", "Default"));
        m_engine->setDeinterlacing(sm.getString("Video", "DeinterlaceMode", "off"));
        m_engine->setHwdecProfile(sm.getString("Video", "HwDec", "auto-safe"));
        m_engine->setAutoRotate(sm.getBool("General", "AutoRotate", true));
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

        int brightness = sm.getInt("Video", "Brightness", 0);
        int contrast = sm.getInt("Video", "Contrast", 0);
        int satRaw = sm.getInt("Video", "Saturation", 66);
        int saturation = (satRaw <= 66) ? ((satRaw - 66) * 100 / 66) : ((satRaw - 66) * 100 / 34);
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
        m_engine->setSubtitleMargin(sm.getInt("Subtitles", "VerticalMargin", 90));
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

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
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
    bool onTop = (windowFlags() & Qt::WindowStaysOnTopHint);
    bool wasFullScreen = isFullScreen();
    bool wasMaximized = isMaximized();
    setWindowFlag(Qt::WindowStaysOnTopHint, !onTop);
    if (wasFullScreen) showFullScreen();
    else if (wasMaximized) showMaximized();
    else show();

    if (m_engine) {
        m_engine->showOsdMessage(!onTop ? "Always on Top: Enabled" : "Always on Top: Disabled");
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
    if (watched == m_videoWidget && event->type() == QEvent::Resize && m_playPauseOverlay) {
        m_playPauseOverlay->setGeometry(m_videoWidget->rect());
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::togglePlaylist() {
    if (m_playlistDrawer) {
        bool vis = !m_playlistDrawer->isVisible();
        m_playlistDrawer->setVisible(vis);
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
    if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->stop();
    if (m_singleClickTimer) m_singleClickTimer->stop();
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
