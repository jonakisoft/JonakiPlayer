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
#include "FilterManagerDialog.h"
#include "ExtendCropDialog.h"
#include "ShaderStackDialog.h"
#include "ChapterBookmarkDialog.h"
#include "SceneBrowserDialog.h"
#include "AbRepeatListDialog.h"
#include "FileNavigatorDialog.h"
#include "FrameCaptureHelper.h"
#include "PlayPauseOverlayWidget.h"
#include "../playlist/BookmarkManager.h"
#include "../theme/ThemeManager.h"
#include "../network/UrlValidator.h"
#include <QLineEdit>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QAbstractSpinBox>
#include <QKeySequenceEdit>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QComboBox>
#include <QCheckBox>
#include <QClipboard>
#include "../playlist/PlaylistController.h"
#include "../playlist/ResumeStore.h"
#include "../subtitles/SubtitleManager.h"
#include "../core/Constants.h"
#include "../core/Logger.h"
#include "../core/AppPaths.h"
#include "../platform/PlatformWindowHelper.h"
#include "../platform/MprisController.h"
#include "../settings/SettingsManager.h"
#include "../playback/MpvPlaybackEngine.h"
#include "../video/VideoOpenGLWidget.h"
#include "../video/ThumbnailExtractor.h"
#include "../video/VideoColorUtils.h"
#include "../input/ActionManager.h"

#include <QVBoxLayout>
#include <array>
#include <cmath>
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
#include <QWindow>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QRandomGenerator>
#include <QProgressDialog>
#include <QScreen>
#include <atomic>
#include <thread>
#include <QGuiApplication>
#include <QListWidget>
#include <QMenu>
#include <QAction>
#include <functional>
#include <cmath>

namespace Jonaki {

class IdleLogoOverlay : public QWidget {
public:
    explicit IdleLogoOverlay(QWidget* parent = nullptr)
        : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, false);
        setAutoFillBackground(false);
        m_vizTimer = new QTimer(this);
        m_vizTimer->setInterval(33);
        connect(m_vizTimer, &QTimer::timeout, this, [this]() {
            m_phase += 0.14;
            double levelBoost = 0.0;
            if (m_audioLevelProvider) {
                double lv = m_audioLevelProvider();
                if (lv > 0.01) levelBoost = std::clamp(lv, 0.08, 1.0);
            }
            for (size_t i = 0; i < m_bars.size(); ++i) {
                double f = static_cast<double>(i);
                double wave = 0.45
                    + 0.25 * std::sin(m_phase * 1.7 + f * 0.45)
                    + 0.18 * std::cos(m_phase * 2.9 - f * 0.72)
                    + 0.12 * std::sin(m_phase * 4.1 + f * 1.13);
                if (levelBoost > 0.0) {
                    wave = wave * (0.35 + 0.85 * levelBoost);
                }
                double env = std::clamp(wave, 0.06, 0.98);
                m_bars[i] = m_bars[i] * 0.45 + env * 0.55;
                if (m_bars[i] > m_peaks[i]) {
                    m_peaks[i] = m_bars[i];
                } else {
                    m_peaks[i] = std::max(m_bars[i], m_peaks[i] - 0.018);
                }
            }
            update();
        });
    }

    ~IdleLogoOverlay() override {
        if (m_vizTimer) m_vizTimer->stop();
    }

    void setAudioLevelProvider(std::function<double()> provider) {
        m_audioLevelProvider = std::move(provider);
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

    void setClassicStyle(bool classic) {
        m_classicStyle = classic;
        update();
    }

    void setShowOnLoad(bool showOnLoad) {
        m_showOnLoad = showOnLoad;
        update();
    }

    void setLoading(bool loading) {
        if (loading && !m_isLoading && m_randomOnLoad) {
            m_randomVariant = QRandomGenerator::global()->bounded(3);
        }
        m_isLoading = loading;
        update();
    }

    void setRandomOnLoad(bool randomOn) {
        m_randomOnLoad = randomOn;
        if (randomOn) m_randomVariant = QRandomGenerator::global()->bounded(3);
        update();
    }

    void setCustomBgColor(const QColor& col) {
        m_customBgColor = col;
        update();
    }

    void setCustomLogoPath(const QString& path) {
        if (m_customLogoPath == path) return;
        m_customLogoPath = path;
        m_customLogo = (!path.isEmpty() && QFileInfo::exists(path)) ? QImage(path) : QImage();
        update();
    }

    void setVisualizationMode(int mode) {
        m_vizMode = std::clamp(mode, 0, 3);
        syncVizTimer();
        update();
    }

    void setPlaybackVisualizationState(bool playing, bool audioOnly) {
        m_isPlaying = playing;
        m_audioMode = audioOnly;
        syncVizTimer();
        update();
    }

    void setCoverArt(const QImage& art, const QString& trackTitle) {
        m_coverArt = art;
        m_trackTitle = trackTitle;
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        Q_UNUSED(event);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const bool isLight = m_customBgColor.isValid() ? (m_customBgColor.lightness() > 140) : (m_bg.lightness() > 140);
        QColor canvasBg = m_customBgColor.isValid()
                              ? m_customBgColor
                              : (isLight ? QColor(232, 235, 240) : QColor(18, 18, 22));
        p.fillRect(rect(), canvasBg);

        if (!m_coverArt.isNull() && width() >= 140 && height() >= 120) {
            const int vizReserved = (m_vizMode != 0 && m_audioMode && height() >= 180) ? 42 : 0;
            int maxDim = std::min(width() - 40, height() - 56 - vizReserved);
            QImage scaled = m_coverArt.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            int x = (width() - scaled.width()) / 2;
            int y = (height() - scaled.height() - 22 - vizReserved) / 2;
            p.drawImage(x, y, scaled);
            if (!m_trackTitle.isEmpty()) {
                p.setPen(isLight ? QColor(50, 55, 65) : QColor(210, 212, 220));
                p.setFont(QFont("Segoe UI", 10, QFont::DemiBold));
                p.drawText(QRect(16, y + scaled.height() + 6, width() - 32, 22),
                           Qt::AlignCenter | Qt::TextSingleLine, m_trackTitle);
            }
            if (vizReserved > 0) {
                QRect vizRect(24, height() - 40, width() - 48, 30);
                drawVisualization(p, vizRect, isLight);
            }
            return;
        }

        if (m_vizMode != 0 && m_audioMode && width() >= 140 && height() >= 90) {
            QRect vizRect(width() / 8, height() / 5, (width() * 3) / 4, (height() * 3) / 5);
            drawVisualization(p, vizRect, isLight);
            if (!m_trackTitle.isEmpty()) {
                p.setPen(isLight ? QColor(50, 55, 65) : QColor(210, 212, 220));
                p.setFont(QFont("Segoe UI", 10, QFont::DemiBold));
                p.drawText(QRect(16, height() - 34, width() - 32, 24),
                           Qt::AlignCenter | Qt::TextSingleLine, m_trackTitle);
            }
            return;
        }

        if (!m_showEmblem || (m_isLoading && !m_showOnLoad) || width() < 160 || height() < 90) return;

        if (!m_customLogo.isNull()) {
            int maxW = std::max(64, width() - 60);
            int maxH = std::max(64, height() - 60);
            QImage scaled = m_customLogo.scaled(maxW, maxH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.drawImage((width() - scaled.width()) / 2, (height() - scaled.height()) / 2, scaled);
            return;
        }

        // Subtle centered badge + JonakiPlayer wordmark
        const bool effectiveClassic = m_randomOnLoad ? (m_randomVariant == 1) : m_classicStyle;
        const bool radiantVariant = (m_randomOnLoad && m_randomVariant == 2);
        QColor badgeRing = (effectiveClassic || radiantVariant)
                               ? (radiantVariant ? QColor(110, 200, 255, 200) : QColor(240, 180, 20, 190))
                               : (isLight ? QColor(180, 186, 196, 150) : QColor(52, 52, 60, 180));
        QColor badgeFill = (effectiveClassic || radiantVariant)
                               ? (radiantVariant ? QColor(24, 38, 52, 200)
                                                 : (isLight ? QColor(245, 215, 130, 110) : QColor(42, 36, 22, 200)))
                               : (isLight ? QColor(220, 224, 232, 160) : QColor(28, 28, 34, 190));
        QColor wordColor = isLight ? QColor(125, 132, 145) : QColor(72, 72, 82);
        QColor accentTri = (effectiveClassic || radiantVariant)
                               ? (radiantVariant ? QColor(110, 200, 255, 225) : QColor(240, 180, 20, 220))
                               : (isLight ? QColor(110, 118, 132) : QColor(82, 82, 92));

        const qreal cx = width() * 0.5;
        const qreal cy = height() * 0.5;

        const qreal r = 24.0;
        const qreal logoCenterX = cx - 84.0;

        p.setPen(QPen(badgeRing, 1.8));
        p.setBrush(badgeFill);
        if (effectiveClassic) {
            p.drawRoundedRect(QRectF(logoCenterX - r, cy - r, r * 2.0, r * 2.0), 8.0, 8.0);
        } else {
            p.drawEllipse(QPointF(logoCenterX, cy), r, r);
        }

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
    void syncVizTimer() {
        if (!m_vizTimer) return;
        const bool shouldRun = (m_vizMode != 0 && m_audioMode && m_isPlaying);
        if (shouldRun && !m_vizTimer->isActive()) {
            m_vizTimer->start();
        } else if (!shouldRun && m_vizTimer->isActive()) {
            m_vizTimer->stop();
        }
    }

    void drawVisualization(QPainter& p, const QRect& area, bool isLight) {
        if (area.width() < 40 || area.height() < 12) return;
        QColor baseCol = m_accent.isValid() ? m_accent : QColor(240, 180, 20);
        QColor barCol = baseCol;
        barCol.setAlpha(isLight ? 210 : 220);

        const int count = static_cast<int>(m_bars.size());
        if (m_vizMode == 2) {
            // Smooth oscilloscope waveform
            QPainterPath wavePath;
            const qreal midY = area.center().y();
            for (int i = 0; i < count; ++i) {
                qreal x = area.left() + (area.width() * static_cast<qreal>(i)) / std::max(1, count - 1);
                qreal amp = (m_isPlaying ? m_bars[i] : 0.08) * (area.height() * 0.45);
                qreal signedVal = std::sin(m_phase * 2.2 + i * 0.65) * amp;
                if (i == 0) wavePath.moveTo(x, midY + signedVal);
                else wavePath.lineTo(x, midY + signedVal);
            }
            p.setPen(QPen(barCol, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);
            p.drawPath(wavePath);
            return;
        }

        // Mode 1 (Spectrum Bars) and Mode 3 (Floating Peak Bars)
        const qreal slotW = static_cast<qreal>(area.width()) / count;
        const qreal barW = std::max<qreal>(2.0, slotW * 0.68);
        for (int i = 0; i < count; ++i) {
            qreal norm = m_isPlaying ? m_bars[i] : 0.06;
            qreal bh = std::max<qreal>(2.0, norm * area.height());
            qreal x = area.left() + i * slotW + (slotW - barW) * 0.5;
            qreal y = area.bottom() - bh;
            p.setPen(Qt::NoPen);
            p.setBrush(barCol);
            p.drawRoundedRect(QRectF(x, y, barW, bh), 1.5, 1.5);

            if (m_vizMode == 3) {
                qreal ph = std::max<qreal>(bh, (m_isPlaying ? m_peaks[i] : 0.06) * area.height());
                qreal py = std::max<qreal>(area.top(), area.bottom() - ph - 3.0);
                QColor peakCol = isLight ? QColor(45, 55, 70, 230) : QColor(255, 255, 255, 230);
                p.setBrush(peakCol);
                p.drawRect(QRectF(x, py, barW, 2.0));
            }
        }
    }

    QColor m_bg{QColor(18, 18, 22)};
    QColor m_fg{QColor(82, 82, 92)};
    QColor m_accent{QColor(240, 180, 20)};
    QColor m_customBgColor;
    bool m_showEmblem = true;
    bool m_classicStyle = false;
    bool m_showOnLoad = true;
    bool m_randomOnLoad = false;
    int m_randomVariant = 0;
    bool m_isLoading = false;
    bool m_isPlaying = false;
    bool m_audioMode = false;
    int m_vizMode = 0;
    double m_phase = 0.0;
    std::array<double, 32> m_bars{};
    std::array<double, 32> m_peaks{};
    QTimer* m_vizTimer = nullptr;
    QImage m_coverArt;
    QString m_trackTitle;
    QString m_customLogoPath;
    QImage m_customLogo;
    std::function<double()> m_audioLevelProvider;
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
    if (m_sleepTimer) m_sleepTimer->stop();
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
    static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)->setAudioLevelProvider([this]() {
        return m_engine ? m_engine->getAudioLevelNormalized() : 0.0;
    });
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
    connect(m_titleBar, &TitleBarWidget::minimizeClicked, this, [this]() {
        const int tb = SettingsManager::instance().getInt("General", "TrayBehavior", 0);
        if ((tb == 1 || tb == 2) && QSystemTrayIcon::isSystemTrayAvailable()) {
            minimizeToTray();
        } else {
            showMinimized();
        }
    });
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
            if (SettingsManager::instance().getBool("OSD", "ShowPlaybackTime", true)) {
                int cur = std::max(0, static_cast<int>(targetTime));
                int dur = std::max(0, static_cast<int>(duration));
                QString msg = QString("Seek: %1:%2 / %3:%4")
                                  .arg(cur / 60, 2, 10, QChar('0')).arg(cur % 60, 2, 10, QChar('0'))
                                  .arg(dur / 60, 2, 10, QChar('0')).arg(dur % 60, 2, 10, QChar('0'));
                m_engine->showOsdMessage(msg.toStdString(), 900);
            }
        }
    });
    connect(m_controlBar, &BottomControlBar::volumeMoved, this, [this](int vol) {
        m_engine->setVolume(vol);
        syncControlBox();
    });
    connect(m_controlBar, &BottomControlBar::seekStepRequested, this, [this](int deltaSec) {
        if (m_engine) {
            bool keyframe = SettingsManager::instance().getBool("Playback", "JumpKeyframe", true);
            m_engine->seekRelativeWithMode(static_cast<double>(deltaSec), keyframe);
            std::string msg = QString("Seek %1%2s").arg(deltaSec >= 0 ? "+" : "").arg(deltaSec).toStdString();
            if (SettingsManager::instance().getBool("OSD", "ShowPlaybackTime", true) && m_engine->getDuration() > 0.0) {
                int cur = std::max(0, static_cast<int>(m_engine->getCurrentTime()));
                int dur = std::max(0, static_cast<int>(m_engine->getDuration()));
                msg += QString(" (%1:%2 / %3:%4)")
                           .arg(cur / 60, 2, 10, QChar('0')).arg(cur % 60, 2, 10, QChar('0'))
                           .arg(dur / 60, 2, 10, QChar('0')).arg(dur % 60, 2, 10, QChar('0')).toStdString();
            }
            m_engine->showOsdMessage(msg);
        }
    });
    connect(m_controlBar, &BottomControlBar::volumeStepRequested, this, [this](int deltaPercent) {
        if (m_engine) {
            int vol = std::clamp(m_engine->getVolume() + deltaPercent, 0, 200);
            m_engine->setVolume(vol);
            if (m_controlBar) m_controlBar->setVolume(vol);
            syncControlBox();
            m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
        }
    });
    connect(m_controlBar, &BottomControlBar::muteToggled, this, [this]() {
        m_engine->setMute(!m_engine->isMute());
        m_controlBar->setMuted(m_engine->isMute());
        syncControlBox();
    });

    connect(m_controlBar, &BottomControlBar::prevClicked, this, [this]() {
        if (m_playlistController) m_playlistController->playPrevious();
    });
    connect(m_controlBar, &BottomControlBar::nextClicked, this, [this]() {
        if (m_playlistController) m_playlistController->playNext(true);
    });
    connect(m_controlBar, &BottomControlBar::playlistClicked, this, &MainWindow::togglePlaylist);

    connect(m_playlistController.get(), &PlaylistController::playbackOrderChanged, this, [this](PlaybackOrder) {
        syncControlBox();
    });

    connect(m_playlistController.get(), &PlaylistController::currentItemChanged, this,
            [this](int, const PlaylistItem* item) {
                if (item) {
                    m_currentMediaPath = QString::fromStdString(item->filePath);
                    m_lastExternalSubPath.clear();
                    m_cueBoundaryAdvancing = false;
                    m_cueSettledForIndex = false;
                    m_abDelayActive = false;
                    m_lastAbWasActive = false;
                    m_lastAbObservedSec = -1.0;
                    m_abSections = BookmarkManager::loadRepeatSections(m_currentMediaPath);
                    if (m_engine && SettingsManager::instance().getBool("Video", "AutoDetect3D", true)) {
                        const QString fnLow = QFileInfo(m_currentMediaPath).completeBaseName().toLower();
                        if (fnLow.contains("-sbs") || fnLow.contains("_sbs") || fnLow.contains("hsbs") ||
                            fnLow.contains("-lr") || fnLow.contains("_lr") || fnLow.contains(".3d.")) {
                            m_engine->setStereo3DMode("SBS -> Anaglyph");
                        } else if (fnLow.contains("-tab") || fnLow.contains("_tab") || fnLow.contains("htab") ||
                                   fnLow.contains("-ab") || fnLow.contains("_ab")) {
                            m_engine->setStereo3DMode("TAB -> Anaglyph");
                        } else if (m_engine->getStereo3DMode() != "Off") {
                            m_engine->setStereo3DMode("Off");
                        }
                    }
                    m_skippedIntroForPath.clear();
                    m_skippedOutroForPath.clear();
                    if (m_subtitleManager && !UrlValidator::isValidMediaUrl(m_currentMediaPath) &&
                        QFileInfo(m_currentMediaPath).isFile()) {
                        m_subtitleManager->autoLoadMatchingSubtitles(m_currentMediaPath.toStdString());
                        QStringList matched = m_subtitleManager->findMatchingSubtitles(m_currentMediaPath.toStdString());
                        if (!matched.isEmpty()) m_lastExternalSubPath = matched.last();
                    }
                    if (m_controlBar) {
                        m_controlBar->setThumbnailMediaPath(m_currentMediaPath);
                    }
                    QString title = QString::fromStdString(item->title);
                    if (title.isEmpty()) {
                        title = QFileInfo(m_currentMediaPath).fileName();
                    }
                    if (m_titleBar) {
                        m_titleBar->setTitleText(title + " - JonakiPlayer");
                    }
                    if (m_trayIcon) {
                        m_trayIcon->setToolTip(title + " - JonakiPlayer");
                    }
                    static const QStringList audioExts = {
                        "mp3", "flac", "wav", "aac", "ogg", "m4a", "opus",
                        "wma", "ape", "ac3", "dts", "alac", "aiff", "mka"
                    };
                    m_audioOnlyMode = audioExts.contains(QFileInfo(m_currentMediaPath).suffix().toLower());
                    if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
                        idleLogo->setLoading(true);
                        if (m_audioOnlyMode) {
                            idleLogo->setCoverArt(ThumbnailExtractor::extractCoverArt(m_currentMediaPath), title);
                        } else {
                            idleLogo->setCoverArt(QImage(), QString());
                        }
                    }
                    if (m_engine) {
                        int vz = SettingsManager::instance().getInt("Audio", "VisualizationMode", 0);
                        m_engine->setAudioMeteringEnabled(m_audioOnlyMode && vz != 0);
                    }
                    refreshBookmarkMarkers();
                    if (m_mpris) m_mpris->notifyMetadataChanged();
                }
            });

    m_mpris = std::make_unique<MprisController>(m_engine.get(), m_playlistController.get(), this, this);

    connect(m_playlistController.get(), &PlaylistController::playbackFinished, this, [this]() {
        if (m_finishAction == 1) {
            closePlayback();
        } else if (m_finishAction == 2) {
            m_explicitExitRequested = true;
            close();
        }
    });

    connect(m_playlistDrawer, &PlaylistDrawer::openUrlRequested, this, &MainWindow::openUrlDialog);
    connect(m_playlistDrawer, &PlaylistDrawer::drawerHoveredLeave, this, [this]() {
        if (m_playlistDrawer && m_playlistDrawer->isAutoHideEnabled() && m_playlistDrawer->isVisible()) {
            m_playlistDrawer->setVisible(false);
            if (m_controlBar) m_controlBar->setPlaylistOpen(false);
        }
    });
    connect(m_playlistDrawer, &PlaylistDrawer::closeRequested, this, [this]() {
        if (m_playlistDrawer && m_playlistDrawer->isVisible()) {
            const bool keepInner = m_playlistDrawer->isAutoHideEnabled();
            m_playlistDrawer->setVisible(false);
            if (m_controlBar) m_controlBar->setPlaylistOpen(false);
            if (!keepInner && !isMaximized() && !isFullScreen() && !m_compactAudioMode) {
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
    connect(m_videoWidget, &VideoOpenGLWidget::windowDragged, this, [this]() {
        if (SettingsManager::instance().getBool("General", "SnapToEdge", true)) {
            PlatformWindowHelper::snapToScreenEdges(this, 12);
        }
    });
    connect(m_videoWidget, &VideoOpenGLWidget::wheelScrolled, this, [this](int deltaY) {
        std::string wheelAction = SettingsManager::instance().getString("Mouse", "WheelAction", "Volume");
        int steps = (deltaY > 0) ? 1 : -1;
        if (wheelAction == "Volume") {
            int vol = std::clamp(m_engine->getVolume() + steps * 5, 0, 200);
            m_engine->setVolume(vol);
            if (m_controlBar) m_controlBar->setVolume(vol);
            syncControlBox();
            m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
        } else if (wheelAction == "Seek (5 sec)") {
            int jump = SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5);
            bool keyframe = SettingsManager::instance().getBool("Playback", "JumpKeyframe", true);
            m_engine->seekRelativeWithMode(static_cast<double>(steps * jump), keyframe);
            if (SettingsManager::instance().getBool("OSD", "ShowPlaybackTime", true) && m_engine->getDuration() > 0.0) {
                int cur = std::max(0, static_cast<int>(m_engine->getCurrentTime()));
                int dur = std::max(0, static_cast<int>(m_engine->getDuration()));
                std::string msg = QString("Seek %1%2s (%3:%4 / %5:%6)")
                                      .arg(steps >= 0 ? "+" : "").arg(steps * jump)
                                      .arg(cur / 60, 2, 10, QChar('0')).arg(cur % 60, 2, 10, QChar('0'))
                                      .arg(dur / 60, 2, 10, QChar('0')).arg(dur % 60, 2, 10, QChar('0')).toStdString();
                m_engine->showOsdMessage(msg);
            }
        } else if (wheelAction == "Zoom") {
            adjustZoom(steps > 0 ? 0.1 : -0.1);
        } else if (wheelAction == "Playback Speed") {
            double nextSpd = std::clamp(m_engine->getSpeed() + steps * 0.1, 0.2, 4.0);
            m_engine->setSpeed(nextSpd);
            syncControlBox();
            m_engine->showOsdMessage(QString("Speed: %1x").arg(nextSpd, 0, 'f', 1).toStdString());
        }
    });
    connect(m_videoWidget, &VideoOpenGLWidget::mouseMoved, this, [this]() {
        if (m_videoWidget) m_videoWidget->unsetCursor();
        if (m_playlistDrawer && m_playlistDrawer->isAutoHideEnabled() && !m_playlistDrawer->isVisible() && m_videoWidget) {
            QPoint localPos = m_videoWidget->mapFromGlobal(QCursor::pos());
            if (localPos.x() >= m_videoWidget->width() - 14 && localPos.x() <= m_videoWidget->width() + 4) {
                togglePlaylist();
            }
        }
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
            int vw = 0, vh = 0;
            const bool hasVideo = m_engine && m_engine->getVideoDimensions(vw, vh) && vw > 0 && vh > 0;
            if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
                idleLogo->setLoading(false);
                if (state == PlaybackState::Stopped && SettingsManager::instance().getBool("Logo", "RandomOnLoad", false)) {
                    idleLogo->setRandomOnLoad(true);
                }
                idleLogo->setPlaybackVisualizationState(state == PlaybackState::Playing, m_audioOnlyMode && !hasVideo);
                idleLogo->setVisible(state == PlaybackState::Stopped || (m_audioOnlyMode && !hasVideo));
            }
            if (state == PlaybackState::Playing && m_fitToVideoOnLoad && hasVideo) {
                m_fitToVideoOnLoad = false;
                snapWindowToScale(1.0);
            }
            updateEffectiveAlwaysOnTop();
            if (m_mpris) m_mpris->notifyPlaybackStateChanged();
        }, Qt::QueuedConnection);
    });

    m_engine->addOnTimeChanged([this](double cur, double dur) {
        double buf = m_engine ? m_engine->getBufferedDuration() : 0.0;
        QMetaObject::invokeMethod(this, [this, cur, dur, buf]() {
            m_controlBar->setPosition(cur, dur);
            m_controlBar->setBufferedDuration(buf);
            if (m_playlistController && !m_cueBoundaryAdvancing) {
                const PlaylistItem* curItem = m_playlistController->model()->getItem(m_playlistController->currentIndex());
                if (curItem && curItem->durationMs > 0) {
                    const double startSec = curItem->startPosMs / 1000.0;
                    const double endBoundarySec = (curItem->startPosMs + curItem->durationMs) / 1000.0;
                    const bool isCueSubSegment = (curItem->startPosMs > 0) ||
                                                 (dur > (curItem->durationMs / 1000.0) + 2.5);
                    if (isCueSubSegment) {
                        if (!m_cueSettledForIndex) {
                            if (cur >= startSec - 0.5 && cur < endBoundarySec) {
                                m_cueSettledForIndex = true;
                            }
                        } else if (cur >= endBoundarySec) {
                            m_cueBoundaryAdvancing = true;
                            if (!m_playlistController->playNext()) {
                                closePlayback();
                            }
                            return;
                        }
                    }
                }
            }
            if (m_engine) {
                const bool abActive = m_engine->isLoopActive();
                const double aSec = m_engine->getLoopPointA();
                const double bSec = m_engine->getLoopPointB();
                const int maxCnt = m_engine->getLoopRepeatCount();
                const int compCnt = m_engine->getLoopCompletedCount();
                if (abActive && !m_abSections.empty() && aSec >= 0.0 && bSec > aSec) {
                    auto matches = [&](int i) {
                        return i >= 0 && i < static_cast<int>(m_abSections.size()) &&
                               std::abs((m_abSections[i].startMs / 1000.0) - aSec) < 0.15 &&
                               std::abs((m_abSections[i].endMs / 1000.0) - bSec) < 0.15;
                    };
                    if (!matches(m_abSectionIdx)) {
                        m_abSectionIdx = -1;
                        for (int i = 0; i < static_cast<int>(m_abSections.size()); ++i) {
                            if (matches(i)) { m_abSectionIdx = i; break; }
                        }
                    }
                    if (m_abSectionIdx >= 0) {
                        const int delayMs = m_abSections[m_abSectionIdx].delayMs;
                        if (delayMs > 0 && !m_abDelayActive && m_lastAbObservedSec >= bSec - 0.8 &&
                            cur < m_lastAbObservedSec && cur <= aSec + 0.8 &&
                            (maxCnt == 0 || compCnt < maxCnt)) {
                            m_abDelayActive = true;
                            m_engine->pause();
                            QTimer::singleShot(std::clamp(delayMs, 50, 30000), this, [this]() {
                                m_abDelayActive = false;
                                if (m_engine && m_engine->isLoopActive()) m_engine->play();
                            });
                        }
                    }
                } else if (m_lastAbWasActive && !abActive && m_abSectionIdx >= 0 &&
                           m_abSectionIdx + 1 < static_cast<int>(m_abSections.size())) {
                    ++m_abSectionIdx;
                    const auto& nxt = m_abSections[m_abSectionIdx];
                    m_engine->setLoopRange(nxt.startMs / 1000.0, nxt.endMs / 1000.0, nxt.loopCount);
                    m_engine->seek(nxt.startMs / 1000.0, true);
                    if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), dur);
                    m_engine->showOsdMessage("A-B Section " + std::to_string(m_abSectionIdx + 1) + "/" + std::to_string(m_abSections.size()));
                }
                m_lastAbObservedSec = cur;
                m_lastAbWasActive = abActive;
            }
            auto& sm = SettingsManager::instance();
            if (m_engine && !m_currentMediaPath.isEmpty() && sm.getBool("Playback", "SkipEnabled", false)) {
                const int introSec = sm.getInt("Playback", "SkipIntroSec", 0);
                if (m_skippedIntroForPath != m_currentMediaPath && cur < 4.0) {
                    if (introSec > 0 && (dur <= 0.0 || dur > introSec + 5.0)) {
                        m_skippedIntroForPath = m_currentMediaPath;
                        m_engine->seek(static_cast<double>(introSec));
                        m_engine->showOsdMessage("Skipped Intro (" + std::to_string(introSec) + "s)");
                    } else if (sm.getBool("Playback", "SkipChapters", false)) {
                        auto chapters = m_engine->getChapters();
                        if (chapters.size() >= 2 && chapters[0].timeSec < 10.0) {
                            QString t0 = QString::fromStdString(chapters[0].title).toLower();
                            if (t0.contains("intro") || t0 == "op" || t0.contains("opening")) {
                                m_skippedIntroForPath = m_currentMediaPath;
                                m_engine->seek(chapters[1].timeSec);
                                m_engine->showOsdMessage("Skipped Intro Chapter");
                            }
                        }
                    }
                }
                const int outroSec = sm.getInt("Playback", "SkipOutroSec", 0);
                if (m_skippedOutroForPath != m_currentMediaPath && dur > 20.0) {
                    bool skipNow = (outroSec > 0 && dur > outroSec + 10.0 && cur >= dur - outroSec);
                    if (!skipNow && sm.getBool("Playback", "SkipChapters", false)) {
                        auto chapters = m_engine->getChapters();
                        for (const auto& ch : chapters) {
                            if (ch.timeSec > dur * 0.65 && cur >= ch.timeSec) {
                                QString ct = QString::fromStdString(ch.title).toLower();
                                if (ct.contains("outro") || ct == "ed" || ct.contains("ending") || ct.contains("credits")) {
                                    skipNow = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (skipNow) {
                        m_skippedOutroForPath = m_currentMediaPath;
                        m_engine->showOsdMessage("Skipped Outro");
                        if (m_playlistController && !m_playlistController->playNext()) {
                            closePlayback();
                        }
                    }
                }
            }
        }, Qt::QueuedConnection);
    });

    m_engine->setOnTrackListChanged([this](const std::vector<TrackInfo>&) {
        QMetaObject::invokeMethod(this, [this]() {
            applyEffectiveSubBottomMargin();
            applyAutoRotateForMedia();
            syncControlBox();
        }, Qt::QueuedConnection);
    });

    m_engine->setOnChaptersChanged([this](const std::vector<ChapterInfo>& chapters) {
        std::vector<std::pair<double, QString>> entries;
        entries.reserve(chapters.size());
        for (const auto& ch : chapters) {
            entries.emplace_back(ch.timeSec, QString::fromStdString(ch.title));
        }
        QMetaObject::invokeMethod(this, [this, entries = std::move(entries)]() {
            if (m_controlBar) m_controlBar->setChapterEntries(entries);
        }, Qt::QueuedConnection);
    });

    m_engine->setOnError([this](PlaybackError err, const std::string& msg) {
        (void)err;
        QMetaObject::invokeMethod(this, [this, msg]() {
            if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
                idleLogo->setLoading(false);
            }
            QMessageBox::warning(this, "Playback Error", QString::fromStdString(msg));
        }, Qt::QueuedConnection);
    });

    // Theme changes
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this](const QString& themeId, const SkinThemeModel& model) {
        Q_UNUSED(themeId);
        if (m_titleBar) m_titleBar->applyTheme(model);
        if (m_controlBar) {
            if (m_compactAudioMode && model.hasAudioSkin && model.audioBarBackground.isValid()) {
                SkinThemeModel audioModel = model;
                audioModel.palette.bottomBarBackground = model.audioBarBackground;
                m_controlBar->applyTheme(audioModel);
            } else {
                m_controlBar->applyTheme(model);
            }
        }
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
    auto seekWithOsd = [this](int sec) {
        if (!m_engine) return;
        bool keyframe = SettingsManager::instance().getBool("Playback", "JumpKeyframe", true);
        m_engine->seekRelativeWithMode(static_cast<double>(sec), keyframe);
        std::string msg = QString("Seek %1%2s").arg(sec >= 0 ? "+" : "").arg(sec).toStdString();
        if (SettingsManager::instance().getBool("OSD", "ShowPlaybackTime", true) && m_engine->getDuration() > 0.0) {
            int cur = std::max(0, static_cast<int>(m_engine->getCurrentTime()));
            int dur = std::max(0, static_cast<int>(m_engine->getDuration()));
            msg += QString(" (%1:%2 / %3:%4)")
                       .arg(cur / 60, 2, 10, QChar('0')).arg(cur % 60, 2, 10, QChar('0'))
                       .arg(dur / 60, 2, 10, QChar('0')).arg(dur % 60, 2, 10, QChar('0')).toStdString();
        }
        m_engine->showOsdMessage(msg);
    };

    switch (act) {
        case PlayerAction::Play: if (m_engine) m_engine->play(); break;
        case PlayerAction::Pause: if (m_engine) m_engine->pause(); break;
        case PlayerAction::TogglePlayPause: togglePlayPauseWithOverlay(); break;
        case PlayerAction::Stop: if (m_engine) m_engine->stop(); break;
        case PlayerAction::ClosePlayback: closePlayback(); break;
        case PlayerAction::ReopenLast: reopenLastItem(); break;
        case PlayerAction::JumpToBeginning:
            if (m_engine) {
                m_engine->seek(0.0, true);
                m_engine->showOsdMessage("Jump to Beginning (00:00:00)");
            }
            break;
        case PlayerAction::JumpToTime: openJumpToTimeDialog(); break;
        case PlayerAction::SeekForwardSmall:
            seekWithOsd(SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5));
            break;
        case PlayerAction::SeekBackwardSmall:
            seekWithOsd(-SettingsManager::instance().getInt("Playback", "ShortJumpSec", 5));
            break;
        case PlayerAction::SeekForwardMedium:
            seekWithOsd(SettingsManager::instance().getInt("Playback", "MediumJumpSec", 30));
            break;
        case PlayerAction::SeekBackwardMedium:
            seekWithOsd(-SettingsManager::instance().getInt("Playback", "MediumJumpSec", 30));
            break;
        case PlayerAction::SeekForwardLarge:
            seekWithOsd(SettingsManager::instance().getInt("Playback", "LongJumpSec", 60));
            break;
        case PlayerAction::SeekBackwardLarge:
            seekWithOsd(-SettingsManager::instance().getInt("Playback", "LongJumpSec", 60));
            break;
        case PlayerAction::StepFrameForward: if (m_engine) m_engine->stepFrame(1); break;
        case PlayerAction::StepFrameBackward: if (m_engine) m_engine->stepFrame(-1); break;
        case PlayerAction::VolumeUp:
            if (m_engine) {
                int vol = std::min(200, m_engine->getVolume() + 5);
                m_engine->setVolume(vol);
                if (m_controlBar) m_controlBar->setVolume(vol);
                syncControlBox();
                m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
            }
            break;
        case PlayerAction::VolumeDown:
            if (m_engine) {
                int vol = std::max(0, m_engine->getVolume() - 5);
                m_engine->setVolume(vol);
                if (m_controlBar) m_controlBar->setVolume(vol);
                syncControlBox();
                m_engine->showOsdMessage("Volume: " + std::to_string(vol) + "%");
            }
            break;
        case PlayerAction::ToggleMute:
            if (m_engine) {
                bool m = !m_engine->isMute();
                m_engine->setMute(m);
                if (m_controlBar) m_controlBar->setMuted(m);
                syncControlBox();
                m_engine->showOsdMessage(m ? "Audio: Muted" : "Audio: Unmuted");
            }
            break;
        case PlayerAction::SpeedUp:
            if (m_engine) {
                double step = std::clamp(SettingsManager::instance().getDouble("Playback", "SpeedStep", 0.1), 0.05, 0.5);
                double s = std::min(4.0, m_engine->getSpeed() + step);
                m_engine->setSpeed(s);
                syncControlBox();
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(2) << "Speed: " << s << "x";
                m_engine->showOsdMessage(ss.str());
            }
            break;
        case PlayerAction::SpeedDown:
            if (m_engine) {
                double step = std::clamp(SettingsManager::instance().getDouble("Playback", "SpeedStep", 0.1), 0.05, 0.5);
                double s = std::max(0.2, m_engine->getSpeed() - step);
                m_engine->setSpeed(s);
                syncControlBox();
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(2) << "Speed: " << s << "x";
                m_engine->showOsdMessage(ss.str());
            }
            break;
        case PlayerAction::SpeedReset:
            if (m_engine) {
                m_engine->setSpeed(1.0);
                syncControlBox();
                m_engine->showOsdMessage("Speed: 1.0x");
            }
            break;
        case PlayerAction::NextTrack: if (m_playlistController) m_playlistController->playNext(true); break;
        case PlayerAction::PreviousTrack: if (m_playlistController) m_playlistController->playPrevious(); break;
        case PlayerAction::ToggleFullscreen:
            if (isFullScreen()) showNormal(); else showFullScreen();
            break;
        case PlayerAction::ToggleFillMode:
            if (m_engine) {
                bool nextFill = !m_engine->isVideoFillMode();
                m_engine->setVideoFillMode(nextFill);
                m_engine->showOsdMessage(nextFill ? "Aspect Mode: Stretch / Fill" : "Aspect Mode: Fit Inside");
            }
            break;
        case PlayerAction::ToggleAlwaysOnTop: toggleAlwaysOnTop(); break;
        case PlayerAction::ToggleDesktopMode: toggleDesktopMode(); break;
        case PlayerAction::TogglePlaylist: togglePlaylist(); break;
        case PlayerAction::ToggleControlBox: openControlBox(); break;
        case PlayerAction::OpenPreferences: openPreferencesDialog(); break;
        case PlayerAction::OpenMediaInfo: openMediaInfoDialog(); break;
        case PlayerAction::ManageFilters: openFilterManagerDialog(); break;
        case PlayerAction::CreateThumbnailSheet: createThumbnailSheet(); break;
        case PlayerAction::ShowPlaybackInfoOsd: showPlaybackInfoOsd(); break;
        case PlayerAction::ShowShortInfoOsd: showShortInfoOsd(); break;
        case PlayerAction::ShowAbout:
            QMessageBox::about(this, "About JonakiPlayer",
                               "JonakiPlayer v" + QString::fromUtf8(APP_VERSION.data()) +
                               "\nClean-Room PotPlayer Reimplementation\nC++20, Qt 6, libmpv");
            break;
        case PlayerAction::OpenFile: openFileDialog(); break;
        case PlayerAction::OpenFolder: {
            QString dir = QFileDialog::getExistingDirectory(this, "Open Media Folder");
            if (!dir.isEmpty() && m_playlistController) {
                int before = m_playlistController->model()->rowCount();
                m_playlistController->addPath(dir);
                int after = m_playlistController->model()->rowCount();
                if (after > before) m_playlistController->playIndex(before);
            }
            break;
        }
        case PlayerAction::OpenUrl: openUrlDialog(); break;
        case PlayerAction::LoadSubtitle: {
            QString file = QFileDialog::getOpenFileName(this, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi *.lrc *.rt)");
            if (!file.isEmpty() && m_engine) {
                m_lastExternalSubPath = file;
                m_engine->loadExternalSubtitle(file.toStdString());
                applyEffectiveSubBottomMargin();
                m_engine->showOsdMessage("Subtitle loaded: " + QFileInfo(file).fileName().toStdString());
            }
            break;
        }
        case PlayerAction::AddSubtitle: {
            QString file = QFileDialog::getOpenFileName(this, "Add Subtitle File (Keep Existing)", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi *.lrc *.rt)");
            if (!file.isEmpty() && m_engine) {
                m_engine->addExternalSubtitle(file.toStdString());
                applyEffectiveSubBottomMargin();
                m_engine->showOsdMessage("Subtitle added: " + QFileInfo(file).fileName().toStdString());
            }
            break;
        }
        case PlayerAction::ReloadSubtitles:
            if (m_engine) { m_engine->reloadSubtitles(); m_engine->showOsdMessage("Subtitles: Reloaded"); }
            break;
        case PlayerAction::SubtitleBrowser: openSubtitleBrowser(); break;
        case PlayerAction::CycleAudioTrack: cycleAudioTrack(); break;
        case PlayerAction::CycleSubtitleTrack: cycleSubtitleTrack(); break;
        case PlayerAction::CycleSecondarySubtitle: cycleSecondarySubtitleTrack(); break;
        case PlayerAction::ToggleSubtitles:
            if (m_subtitleManager) m_subtitleManager->toggleVisibility();
            applyEffectiveSubBottomMargin();
            syncControlBox();
            break;
        case PlayerAction::SubDelaySlower:
            if (m_subtitleManager) m_subtitleManager->adjustDelay(-SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5));
            syncControlBox();
            break;
        case PlayerAction::SubDelayFaster:
            if (m_subtitleManager) m_subtitleManager->adjustDelay(SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5));
            syncControlBox();
            break;
        case PlayerAction::SubDelayReset:
            if (m_subtitleManager) m_subtitleManager->resetDelay();
            syncControlBox();
            break;
        case PlayerAction::AdjustSubtitleSync:
            if (m_engine) {
                bool ok = false;
                const int curMs = static_cast<int>(std::llround(m_engine->getSubtitleDelay() * 1000.0));
                const int valMs = QInputDialog::getInt(this, "Adjust Subtitle Sync", "Sync value (ms):", curMs, -3600000, 3600000, 100, &ok);
                if (ok) {
                    const double sec = valMs / 1000.0;
                    m_engine->setSubtitleDelay(sec);
                    syncControlBox();
                    m_engine->showOsdMessage("Subtitle Sync: " + std::to_string(valMs) + " ms");
                }
            }
            break;
        case PlayerAction::SubPosUp:
        case PlayerAction::SubPosDown:
        case PlayerAction::SubPosReset:
        case PlayerAction::SubSpacingVInc:
        case PlayerAction::SubSpacingVDec: {
            int pos = SettingsManager::instance().getInt("Subtitles", "VerticalMargin", 90);
            if (act == PlayerAction::SubPosUp || act == PlayerAction::SubSpacingVInc) pos = std::max(0, pos - 2);
            else if (act == PlayerAction::SubPosDown || act == PlayerAction::SubSpacingVDec) pos = std::min(100, pos + 2);
            else pos = 90;
            SettingsManager::instance().setInt("Subtitles", "VerticalMargin", pos);
            if (m_engine) {
                m_engine->setSubtitleMargin(pos);
                m_engine->showOsdMessage("Subtitle Vertical Pos: " + std::to_string(pos) + "%");
            }
            syncControlBox();
            break;
        }
        case PlayerAction::SubSpacingHInc:
        case PlayerAction::SubSpacingHDec:
            if (m_engine) {
                int sp = std::clamp(m_engine->getSubtitleSpacing() + (act == PlayerAction::SubSpacingHInc ? 1 : -1), -20, 40);
                SettingsManager::instance().setInt("Subtitles", "Spacing", sp);
                m_engine->setSubtitleSpacing(sp);
                m_engine->showOsdMessage("Subtitle Horizontal Spacing: " + std::to_string(sp));
            }
            break;
        case PlayerAction::SubFontSizeUp:
        case PlayerAction::SubFontSizeDown: {
            auto& sm = SettingsManager::instance();
            int sz = std::clamp(sm.getInt("Subtitles", "FontSize", 24) + (act == PlayerAction::SubFontSizeUp ? 2 : -2), 10, 96);
            sm.setInt("Subtitles", "FontSize", sz);
            if (m_engine) {
                m_engine->setSubtitleStyle(
                    sm.getString("Subtitles", "FontName", "sans-serif"),
                    sz,
                    sm.getString("Subtitles", "FontColor", "#FFFFFFFF"),
                    sm.getInt("Subtitles", "BorderSize", 2));
                m_engine->showOsdMessage("Subtitle Size: " + std::to_string(sz) + " pt");
            }
            syncControlBox();
            break;
        }
        case PlayerAction::SubBoldToggle: {
            auto& sm = SettingsManager::instance();
            bool bold = !sm.getBool("Subtitles", "Bold", false);
            sm.setBool("Subtitles", "Bold", bold);
            if (m_engine) {
                m_engine->setSubtitleStyleExtended(
                    bold,
                    sm.getBool("Subtitles", "Italic", false),
                    sm.getBool("Subtitles", "OpaqueBox", false),
                    sm.getInt("Subtitles", "ShadowOffset", 1),
                    sm.getBool("Subtitles", "RenderInMargins", true));
                m_engine->showOsdMessage(bold ? "Subtitle Bold: On" : "Subtitle Bold: Off");
            }
            syncControlBox();
            break;
        }
        case PlayerAction::ToggleSubBottomMargin:
            if (m_engine) {
                static const double kMargins[] = {0.0, 0.05, 0.10, 0.15, 0.20, 0.25, 0.30};
                double cur = m_engine->getSubtitleBottomMarginRatio();
                int nextIdx = 1;
                for (int i = 0; i < 7; ++i) {
                    if (std::abs(cur - kMargins[i]) < 0.025) {
                        nextIdx = (i + 1) % 7;
                        break;
                    }
                }
                double next = kMargins[nextIdx];
                SettingsManager::instance().setDouble("Subtitles", "BottomMarginRatio", next);
                applyEffectiveSubBottomMargin();
                int pct = static_cast<int>(std::llround(next * 100.0));
                m_engine->showOsdMessage(pct > 0 ? ("Subtitle Bottom Margin: " + std::to_string(pct) + "%") : "Subtitle Bottom Margin: Off");
            }
            syncControlBox();
            break;
        case PlayerAction::CycleExtendCrop:
            if (m_engine) {
                static const std::vector<std::string> presets = {
                    "Off", "4:3 Crop", "16:10 Crop", "16:9 Crop", "1.85:1 Crop", "2.35:1 Cinema Crop",
                    "16:9 Expand", "16:10 Expand", "4:3 Expand", "1.85:1 Expand", "2.35:1 Expand"
                };
                std::string cur = m_engine->getExtendCropPreset();
                size_t nextIdx = 0;
                for (size_t i = 0; i < presets.size(); ++i) {
                    if (presets[i] == cur) { nextIdx = (i + 1) % presets.size(); break; }
                }
                m_engine->setExtendCropPreset(presets[nextIdx]);
                m_engine->showOsdMessage("Extend / Crop: " + presets[nextIdx]);
            }
            syncControlBox();
            break;
        case PlayerAction::Cycle3DMode:
            if (m_engine) {
                static const std::vector<std::string> modes = {
                    "Off", "SBS -> 2D Left", "TAB -> 2D Top", "SBS -> Anaglyph", "TAB -> Anaglyph"
                };
                std::string cur = m_engine->getStereo3DMode();
                size_t nextIdx = 0;
                for (size_t i = 0; i < modes.size(); ++i) {
                    if (modes[i] == cur) { nextIdx = (i + 1) % modes.size(); break; }
                }
                m_engine->setStereo3DMode(modes[nextIdx]);
                m_engine->showOsdMessage("3D Mode: " + modes[nextIdx]);
            }
            syncControlBox();
            break;
        case PlayerAction::VideoStretchHorizInc:
        case PlayerAction::VideoStretchHorizDec:
        case PlayerAction::VideoStretchVertInc:
        case PlayerAction::VideoStretchVertDec:
            if (m_engine) {
                double sx = m_engine->getVideoScaleX();
                double sy = m_engine->getVideoScaleY();
                if (act == PlayerAction::VideoStretchHorizInc) sx += 0.1;
                else if (act == PlayerAction::VideoStretchHorizDec) sx -= 0.1;
                else if (act == PlayerAction::VideoStretchVertInc) sy += 0.1;
                else if (act == PlayerAction::VideoStretchVertDec) sy -= 0.1;
                m_engine->setVideoStretch(sx, sy);
                m_engine->showOsdMessage(QString::asprintf("Video Scale: %.1fx / %.1fx",
                    m_engine->getVideoScaleX(), m_engine->getVideoScaleY()).toStdString());
            }
            syncControlBox();
            break;
        case PlayerAction::AudioDelaySlower:
            if (m_engine) {
                double d = m_engine->getAudioDelay() - 0.05;
                m_engine->setAudioDelay(d);
                syncControlBox();
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(2) << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
                m_engine->showOsdMessage(ss.str());
            }
            break;
        case PlayerAction::AudioDelayFaster:
            if (m_engine) {
                double d = m_engine->getAudioDelay() + 0.05;
                m_engine->setAudioDelay(d);
                syncControlBox();
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(2) << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
                m_engine->showOsdMessage(ss.str());
            }
            break;
        case PlayerAction::AudioDelayReset:
            if (m_engine) {
                m_engine->setAudioDelay(0.0);
                syncControlBox();
                m_engine->showOsdMessage("Audio Sync: 0.00 s (Default)");
            }
            break;
        case PlayerAction::ToggleEqualizer:
            if (m_engine) {
                bool eq = !m_engine->isEqualizerEnabled();
                m_engine->setEqualizerEnabled(eq);
                syncControlBox();
                m_engine->showOsdMessage(eq ? "Equalizer: Enabled" : "Equalizer: Disabled");
            }
            break;
        case PlayerAction::ToggleNormalizer:
            if (m_engine) {
                bool norm = !m_engine->isAudioNormalizationEnabled();
                m_engine->setAudioNormalization(norm);
                syncControlBox();
                m_engine->showOsdMessage(norm ? "Normalizer: Enabled" : "Normalizer: Disabled");
            }
            break;
        case PlayerAction::CycleAspectRatio:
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
                        nextIdx = static_cast<int>((i + 1) % ratios.size());
                        break;
                    }
                }
                m_engine->setAspectRatio(ratios[nextIdx].first);
                SettingsManager::instance().setString("Video", "AspectRatio", ratios[nextIdx].first == "default" ? "Default" : ratios[nextIdx].first);
                syncControlBox();
                m_engine->showOsdMessage("Aspect Ratio: " + ratios[nextIdx].second);
            }
            break;
        case PlayerAction::CycleDeinterlacing:
            if (m_engine) {
                std::string cur = m_engine->getDeinterlacing();
                std::string next = (cur == "off" || cur.empty()) ? "auto" : (cur == "auto" ? "on" : "off");
                m_engine->setDeinterlacing(next);
                SettingsManager::instance().setString("Video", "DeinterlaceMode", next);
                syncControlBox();
                std::string label = (next == "off" ? "Off" : (next == "auto" ? "Auto" : "On"));
                m_engine->showOsdMessage("Deinterlacing: " + label);
            }
            break;
        case PlayerAction::FlipHorizontal:
            if (m_engine) {
                bool fh = !m_engine->isVideoFlipHorizontal();
                m_engine->setVideoFlip(fh, m_engine->isVideoFlipVertical());
                syncControlBox();
                m_engine->showOsdMessage(fh ? "Video Flip Horizontal: On" : "Video Flip Horizontal: Off");
            }
            break;
        case PlayerAction::FlipVertical:
            if (m_engine) {
                bool fv = !m_engine->isVideoFlipVertical();
                m_engine->setVideoFlip(m_engine->isVideoFlipHorizontal(), fv);
                syncControlBox();
                m_engine->showOsdMessage(fv ? "Video Flip Vertical: On" : "Video Flip Vertical: Off");
            }
            break;
        case PlayerAction::CycleRotation:
            if (m_engine) {
                int nextRot = (m_engine->getVideoRotation() + 90) % 360;
                m_engine->setVideoRotation(nextRot);
                syncControlBox();
                m_engine->showOsdMessage("Rotation: " + std::to_string(nextRot) + "°");
            }
            break;
        case PlayerAction::CycleShader: cyclePixelShader(); break;
        case PlayerAction::CaptureSourceFrame: FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Video, this); break;
        case PlayerAction::CaptureScreenFrame: FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Subtitles, this); break;
        case PlayerAction::CopySourceFrame: FrameCaptureHelper::captureToClipboard(m_engine.get(), CaptureMode::Video, this); break;
        case PlayerAction::CopyScreenFrame: FrameCaptureHelper::captureToClipboard(m_engine.get(), CaptureMode::Subtitles, this); break;
        case PlayerAction::ToggleSequentialCapture: FrameCaptureHelper::toggleSequentialCapture(m_engine.get(), this); break;
        case PlayerAction::ConfigureSeqCapture: FrameCaptureHelper::configureSequentialCapture(m_engine.get(), this); break;
        case PlayerAction::ToggleRecording: FrameCaptureHelper::toggleRecording(m_engine.get()); break;
        case PlayerAction::RecordAudioOnly: FrameCaptureHelper::toggleAudioRecording(m_engine.get()); break;
        case PlayerAction::LoopSetA:
            if (m_engine) {
                m_engine->setLoopPointA(m_engine->getCurrentTime());
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::LoopSetB:
            if (m_engine) {
                m_engine->setLoopPointB(m_engine->getCurrentTime());
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::LoopClearA:
            if (m_engine) {
                m_engine->clearLoopPointA();
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::LoopClearB:
            if (m_engine) {
                m_engine->clearLoopPointB();
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::LoopToggle:
            if (m_engine) {
                m_engine->toggleLoop();
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::LoopShiftABack01s:
        case PlayerAction::LoopShiftAFwd01s:
            if (m_engine) {
                double a = m_engine->getLoopPointA();
                if (a >= 0.0) {
                    m_engine->setLoopPointA(std::max(0.0, a + (act == PlayerAction::LoopShiftAFwd01s ? 0.1 : -0.1)));
                    if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
                }
            }
            break;
        case PlayerAction::LoopShiftBBack01s:
        case PlayerAction::LoopShiftBFwd01s:
            if (m_engine) {
                double b = m_engine->getLoopPointB();
                if (b >= 0.0) {
                    m_engine->setLoopPointB(std::max(0.0, b + (act == PlayerAction::LoopShiftBFwd01s ? 0.1 : -0.1)));
                    if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
                }
            }
            break;
        case PlayerAction::RepeatMarkedSection:
            if (m_engine) {
                if (m_abSections.empty() && !m_currentMediaPath.isEmpty()) {
                    m_abSections = BookmarkManager::loadRepeatSections(m_currentMediaPath);
                }
                if (!m_abSections.empty()) {
                    const int nextIdx = (m_abSectionIdx + 1) % static_cast<int>(m_abSections.size());
                    m_abSectionIdx = nextIdx;
                    const auto& sec = m_abSections[nextIdx];
                    m_engine->setLoopRange(sec.startMs / 1000.0, sec.endMs / 1000.0, sec.loopCount);
                    m_engine->seek(sec.startMs / 1000.0, true);
                    if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
                    m_engine->showOsdMessage("Repeat Section " + std::to_string(nextIdx + 1) + "/" + std::to_string(m_abSections.size()));
                } else if (m_engine->getLoopPointA() >= 0.0 && m_engine->getLoopPointB() > m_engine->getLoopPointA()) {
                    m_engine->toggleLoop();
                    if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
                } else {
                    m_engine->showOsdMessage("No marked A-B sections saved for current media");
                }
            }
            break;
        case PlayerAction::AddBookmark: addBookmarkAtCurrentPos(); break;
        case PlayerAction::ZoomIn: adjustZoom(0.1); break;
        case PlayerAction::ZoomOut: adjustZoom(-0.1); break;
        case PlayerAction::ZoomReset: resetZoomAndPan(); break;
        case PlayerAction::VideoPanUp:
            if (m_engine) m_engine->setVideoPan(m_engine->getVideoPanX(), m_engine->getVideoPanY() - 0.05);
            break;
        case PlayerAction::VideoPanDown:
            if (m_engine) m_engine->setVideoPan(m_engine->getVideoPanX(), m_engine->getVideoPanY() + 0.05);
            break;
        case PlayerAction::VideoPanLeft:
            if (m_engine) m_engine->setVideoPan(m_engine->getVideoPanX() - 0.05, m_engine->getVideoPanY());
            break;
        case PlayerAction::VideoPanRight:
            if (m_engine) m_engine->setVideoPan(m_engine->getVideoPanX() + 0.05, m_engine->getVideoPanY());
            break;
        case PlayerAction::VideoPanReset: resetZoomAndPan(); break;
        case PlayerAction::VideoColorReset: adjustVideoColor(0, 0, 0, 0, true); break;
        case PlayerAction::VideoBrightnessDown: adjustVideoColor(-5, 0, 0, 0); break;
        case PlayerAction::VideoBrightnessUp: adjustVideoColor(+5, 0, 0, 0); break;
        case PlayerAction::VideoContrastDown: adjustVideoColor(0, -5, 0, 0); break;
        case PlayerAction::VideoContrastUp: adjustVideoColor(0, +5, 0, 0); break;
        case PlayerAction::VideoSaturationDown: adjustVideoColor(0, 0, -5, 0); break;
        case PlayerAction::VideoSaturationUp: adjustVideoColor(0, 0, +5, 0); break;
        case PlayerAction::VideoHueDown: adjustVideoColor(0, 0, 0, -5); break;
        case PlayerAction::VideoHueUp: adjustVideoColor(0, 0, 0, +5); break;
        case PlayerAction::WindowScale05x: snapWindowToScale(0.5); break;
        case PlayerAction::WindowScale10x: snapWindowToScale(1.0); break;
        case PlayerAction::WindowScale15x: snapWindowToScale(1.5); break;
        case PlayerAction::WindowScale20x: snapWindowToScale(2.0); break;
        case PlayerAction::WindowMinSize:
            if (isFullScreen() || isMaximized()) showNormal();
            resize(480, 270);
            if (m_engine) m_engine->showOsdMessage("Window Size: Minimum (480x270)");
            break;
        case PlayerAction::WindowMaxSize: {
            if (isFullScreen() || isMaximized()) showNormal();
            if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
                QRect avail = scr->availableGeometry();
                int vw = 16, vh = 9;
                if (m_engine) m_engine->getVideoDisplayDimensions(vw, vh);
                if (vw <= 0 || vh <= 0) { vw = 16; vh = 9; }
                int ch = (m_titleBar && m_titleBar->isVisible() ? m_titleBar->height() : 0) +
                         (m_controlBar && m_controlBar->isVisible() ? m_controlBar->height() : 0) + 2;
                int maxW = avail.width();
                int maxVideoH = std::max(100, avail.height() - ch);
                int fitW = maxW;
                int fitH = static_cast<int>(std::llround(static_cast<double>(fitW) * vh / vw));
                if (fitH > maxVideoH) {
                    fitH = maxVideoH;
                    fitW = static_cast<int>(std::llround(static_cast<double>(fitH) * vw / vh));
                }
                resize(std::min(avail.width(), fitW), std::min(avail.height(), fitH + ch));
                move(avail.left() + (avail.width() - width()) / 2, avail.top() + (avail.height() - height()) / 2);
                if (m_engine) m_engine->showOsdMessage("Window Size: Maximum Fit");
            }
            break;
        }
        case PlayerAction::WindowDesktopMax:
            if (isFullScreen()) showNormal();
            if (isMaximized()) showNormal();
            else showMaximized();
            break;
        case PlayerAction::WindowFitAspect: {
            int vw = 16, vh = 9;
            if (m_engine) m_engine->getVideoDisplayDimensions(vw, vh);
            if (vw > 0 && vh > 0 && !isFullScreen() && !isMaximized()) {
                int ch = (m_titleBar && m_titleBar->isVisible() ? m_titleBar->height() : 0) +
                         (m_controlBar && m_controlBar->isVisible() ? m_controlBar->height() : 0) + 2;
                int w = width() - dockedPlaylistWidth();
                int targetH = std::clamp(static_cast<int>(std::llround(static_cast<double>(w) * vh / vw)) + ch, 180, 2160);
                resize(width(), targetH);
                if (m_engine) m_engine->showOsdMessage("Window Fitted to Video Aspect");
            }
            break;
        }
        case PlayerAction::WindowRecallCustomSize: {
            if (isFullScreen() || isMaximized()) showNormal();
            auto& sm = SettingsManager::instance();
            int w = std::clamp(sm.getInt("Window", "CustomWidth", 960), 300, 3840);
            int h = std::clamp(sm.getInt("Window", "CustomHeight", 540), 160, 2160);
            if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
                QRect avail = scr->availableGeometry();
                w = std::min(w, avail.width());
                h = std::min(h, avail.height());
                resize(w, h);
                move(avail.left() + (avail.width() - w) / 2, avail.top() + (avail.height() - h) / 2);
            } else {
                resize(w, h);
            }
            if (m_engine) {
                m_engine->showOsdMessage("Custom Window Size: " + std::to_string(w) + "x" + std::to_string(h));
            }
            break;
        }
        case PlayerAction::CustomWindowSize: openCustomWindowSizeDialog(); break;
        case PlayerAction::WindowCenter:
            if (!isFullScreen() && !isMaximized()) {
                if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
                    QRect avail = scr->availableGeometry();
                    move(avail.left() + (avail.width() - width()) / 2,
                         avail.top() + (avail.height() - height()) / 2);
                    if (m_engine) m_engine->showOsdMessage("Window Centered on Screen");
                }
            }
            break;
        case PlayerAction::WindowSizeGrow:
            if (!isFullScreen() && !isMaximized()) {
                int newW = static_cast<int>(std::llround(width() * 1.1));
                int newH = static_cast<int>(std::llround(height() * 1.1));
                if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
                    QRect avail = scr->availableGeometry();
                    newW = std::min(newW, avail.width());
                    newH = std::min(newH, avail.height());
                }
                QPoint center = geometry().center();
                resize(newW, newH);
                move(center.x() - newW / 2, center.y() - newH / 2);
            }
            break;
        case PlayerAction::WindowSizeShrink:
            if (!isFullScreen() && !isMaximized()) {
                int newW = std::max(320, static_cast<int>(std::llround(width() / 1.1)));
                int newH = std::max(180, static_cast<int>(std::llround(height() / 1.1)));
                QPoint center = geometry().center();
                resize(newW, newH);
                move(center.x() - newW / 2, center.y() - newH / 2);
            }
            break;
        case PlayerAction::CompactAudioMode: toggleCompactAudioMode(); break;
        case PlayerAction::CopyCurrentSubtitle: copyCurrentSubtitle(); break;
        case PlayerAction::SubtitleSave:
            if (SubtitleBrowserDialog::saveSubtitleQuick(m_engine.get(), activeExternalSubtitlePath(), false, this)) {
                syncControlBox();
            }
            break;
        case PlayerAction::SubtitleSaveAs:
            if (SubtitleBrowserDialog::saveSubtitleQuick(m_engine.get(), activeExternalSubtitlePath(), false, this, true)) {
                syncControlBox();
            }
            break;
        case PlayerAction::SubtitleSaveAsVideoName:
            if (SubtitleBrowserDialog::saveSubtitleQuick(m_engine.get(), activeExternalSubtitlePath(), true, this)) {
                syncControlBox();
            }
            break;
        case PlayerAction::SubtitleConvertFps:
            if (SubtitleBrowserDialog::convertSubtitleFpsDialog(m_engine.get(), activeExternalSubtitlePath(), this)) {
                syncControlBox();
            }
            break;
        case PlayerAction::CopyMediaPath:
            if (!m_currentMediaPath.isEmpty()) {
                QGuiApplication::clipboard()->setText(QDir::toNativeSeparators(m_currentMediaPath));
                if (m_engine) m_engine->showOsdMessage("Copied Media Path");
            }
            break;
        case PlayerAction::CopyMediaName:
            if (!m_currentMediaPath.isEmpty()) {
                const QString name = QFileInfo(m_currentMediaPath).fileName();
                QGuiApplication::clipboard()->setText(name.isEmpty() ? m_currentMediaPath : name);
                if (m_engine) m_engine->showOsdMessage("Copied Media Name");
            }
            break;
        case PlayerAction::CopyMediaPathAndName:
            if (!m_currentMediaPath.isEmpty()) {
                const QString full = QDir::toNativeSeparators(QFileInfo(m_currentMediaPath).absoluteFilePath());
                QGuiApplication::clipboard()->setText(full.isEmpty() ? m_currentMediaPath : full);
                if (m_engine) m_engine->showOsdMessage("Copied Media Path & Name");
            }
            break;
        case PlayerAction::AddToPlaybackQueue:
            if (m_playlistController && m_playlistController->currentIndex() >= 0) {
                m_playlistController->enqueueIndex(m_playlistController->currentIndex());
                if (m_engine) m_engine->showOsdMessage("Added current item to Playback Queue");
            }
            break;
        case PlayerAction::ClearPlaybackQueue:
            if (m_playlistController) {
                m_playlistController->clearQueue();
                if (m_engine) m_engine->showOsdMessage("Playback Queue: Cleared");
            }
            break;
        case PlayerAction::PlaybackFinishedSettings: openPlaybackFinishedDialog(); break;
        case PlayerAction::ToggleSkipIntroOutro: {
            bool en = !SettingsManager::instance().getBool("Playback", "SkipEnabled", false);
            SettingsManager::instance().setBool("Playback", "SkipEnabled", en);
            SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
            if (m_engine) {
                m_engine->showOsdMessage(en ? "Auto-Skip Intro/Outro: Enabled" : "Auto-Skip Intro/Outro: Disabled");
            }
            break;
        }
        case PlayerAction::SkipSetup: openSkipIntroOutroDialog(); break;
        case PlayerAction::AudioFxCrystal:
        case PlayerAction::AudioFxDenoise:
        case PlayerAction::AudioFxEcho:
        case PlayerAction::AudioFxVoiceRemoval:
        case PlayerAction::AudioFxVoiceEmphasis:
        case PlayerAction::AudioFxSwapStereo:
        case PlayerAction::CycleAudioChannelMode:
            if (m_engine) {
                AudioEffects fx = m_engine->getAudioEffects();
                std::string label;
                switch (act) {
                    case PlayerAction::AudioFxCrystal:
                        fx.crystal = !fx.crystal;
                        label = std::string("Audio Crystal: ") + (fx.crystal ? "On" : "Off");
                        break;
                    case PlayerAction::AudioFxDenoise:
                        fx.noiseReduction = !fx.noiseReduction;
                        label = std::string("Audio Noise Reduction: ") + (fx.noiseReduction ? "On" : "Off");
                        break;
                    case PlayerAction::AudioFxEcho:
                        fx.echo = !fx.echo;
                        label = std::string("Audio Echo: ") + (fx.echo ? "On" : "Off");
                        break;
                    case PlayerAction::AudioFxVoiceRemoval:
                        fx.voiceRemoval = !fx.voiceRemoval;
                        label = std::string("Audio Voice Removal: ") + (fx.voiceRemoval ? "On" : "Off");
                        break;
                    case PlayerAction::AudioFxVoiceEmphasis:
                        fx.voiceEmphasis = !fx.voiceEmphasis;
                        label = std::string("Audio Voice Emphasis: ") + (fx.voiceEmphasis ? "On" : "Off");
                        break;
                    case PlayerAction::AudioFxSwapStereo:
                        fx.swapStereo = !fx.swapStereo;
                        label = std::string("Audio Swap Stereo: ") + (fx.swapStereo ? "On" : "Off");
                        break;
                    case PlayerAction::CycleAudioChannelMode: {
                        fx.channelMode = (fx.channelMode + 1) % 3;
                        const char* names[3] = {"Stereo (Both)", "Left Channel Only", "Right Channel Only"};
                        label = std::string("Audio Channel: ") + names[fx.channelMode];
                        break;
                    }
                    default: break;
                }
                m_engine->setAudioEffects(fx);
                syncControlBox();
                if (!label.empty()) m_engine->showOsdMessage(label);
            }
            break;
        case PlayerAction::PreAmpUp:
        case PlayerAction::PreAmpDown:
            if (m_engine) {
                double next = std::clamp(m_engine->getAudioPreampDb() + (act == PlayerAction::PreAmpUp ? 1.0 : -1.0), -12.0, 12.0);
                m_engine->setAudioPreampDb(next);
                syncControlBox();
                m_engine->showOsdMessage(QString::asprintf("Audio PreAmp: %+.0f dB", next).toStdString());
            }
            break;
        case PlayerAction::VideoFxSharpen:
        case PlayerAction::VideoFxSoften:
        case PlayerAction::VideoFxDeblock:
        case PlayerAction::VideoFxDenoise:
        case PlayerAction::VideoFxGradualDenoise:
        case PlayerAction::VideoFxDeband:
        case PlayerAction::VideoFxMotionBlur:
        case PlayerAction::VideoFxLevels:
            if (m_engine) {
                VideoEffects vfx = m_engine->getVideoEffects();
                std::string label;
                if (act == PlayerAction::VideoFxSharpen) {
                    vfx.sharpen = !vfx.sharpen;
                    label = std::string("Video Sharpen: ") + (vfx.sharpen ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxSoften) {
                    vfx.soften = !vfx.soften;
                    label = std::string("Video Soften: ") + (vfx.soften ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxDeblock) {
                    vfx.deblock = !vfx.deblock;
                    label = std::string("Video Deblock: ") + (vfx.deblock ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxDenoise) {
                    vfx.denoise3d = !vfx.denoise3d;
                    label = std::string("Video 3D Denoise: ") + (vfx.denoise3d ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxGradualDenoise) {
                    vfx.gradualDenoise = !vfx.gradualDenoise;
                    label = std::string("Video Gradual Denoise: ") + (vfx.gradualDenoise ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxDeband) {
                    vfx.deband = !vfx.deband;
                    label = std::string("Video Deband: ") + (vfx.deband ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxMotionBlur) {
                    vfx.motionBlur = !vfx.motionBlur;
                    label = std::string("Video Motion Blur: ") + (vfx.motionBlur ? "On" : "Off");
                } else if (act == PlayerAction::VideoFxLevels) {
                    vfx.autoLevels = !vfx.autoLevels;
                    label = std::string("Video Auto Levels: ") + (vfx.autoLevels ? "On" : "Off");
                }
                m_engine->setVideoEffects(vfx);
                m_engine->showOsdMessage(label);
            }
            break;
        case PlayerAction::ChapterPrevious:
        case PlayerAction::ChapterNext:
            if (m_engine) {
                auto chaps = m_engine->getChapters();
                if (chaps.empty()) {
                    m_engine->showOsdMessage("No chapters in current media");
                } else {
                    int cur = m_engine->getCurrentChapter();
                    int target = (act == PlayerAction::ChapterPrevious)
                                     ? std::max(0, cur - 1)
                                     : std::min(static_cast<int>(chaps.size()) - 1, cur + 1);
                    m_engine->jumpToChapter(target);
                    m_engine->showOsdMessage("Chapter " + std::to_string(target + 1) + ": " + chaps[target].title);
                }
            }
            break;
        case PlayerAction::JumpMiddlePoint:
            if (m_engine && m_engine->getDuration() > 0.0) {
                double mid = m_engine->getDuration() * 0.5;
                m_engine->seek(mid, true);
                m_engine->showOsdMessage("Jump to Middle (50%)");
            }
            break;
        case PlayerAction::Jump30sBeforeEnd:
            if (m_engine && m_engine->getDuration() > 30.0) {
                double pos = std::max(0.0, m_engine->getDuration() - 30.0);
                m_engine->seek(pos, true);
                m_engine->showOsdMessage("Jump to 30s Before End");
            }
            break;
        case PlayerAction::SubJumpPrevCue:
        case PlayerAction::SubJumpNextCue:
        case PlayerAction::SubJumpCurrentCue:
            if (m_engine) {
                std::vector<SubtitleCue> cues;
                if (!m_lastExternalSubPath.isEmpty()) {
                    cues = SubtitleBrowserDialog::parseSubtitleFile(m_lastExternalSubPath);
                }
                if (cues.empty() && !m_currentMediaPath.isEmpty() && QFileInfo::exists(m_currentMediaPath)) {
                    cues = SubtitleBrowserDialog::parseEmbeddedSubtitles(m_currentMediaPath, activeEmbeddedSubtitleOrder());
                }
                if (cues.empty()) {
                    m_engine->showOsdMessage("No navigable subtitle cues loaded");
                    break;
                }
                const double delay = m_engine->getSubtitleDelay();
                const double cur = m_engine->getCurrentTime() - delay;
                double targetStart = -1.0;
                if (act == PlayerAction::SubJumpPrevCue) {
                    for (int i = static_cast<int>(cues.size()) - 1; i >= 0; --i) {
                        if (cues[i].startSec < cur - 0.35) {
                            targetStart = cues[i].startSec;
                            break;
                        }
                    }
                    if (targetStart < 0.0) targetStart = cues.front().startSec;
                } else if (act == PlayerAction::SubJumpNextCue) {
                    for (const auto& c : cues) {
                        if (c.startSec > cur + 0.15) {
                            targetStart = c.startSec;
                            break;
                        }
                    }
                    if (targetStart < 0.0) targetStart = cues.back().startSec;
                } else {
                    targetStart = cues.front().startSec;
                    for (const auto& c : cues) {
                        if (c.startSec <= cur + 0.1) targetStart = c.startSec;
                        else break;
                    }
                }
                m_engine->seek(std::max(0.0, targetStart + delay), true);
            }
            break;
        case PlayerAction::SubPosLeft:
            if (m_engine) {
                SettingsManager::instance().setString("Subtitles", "Alignment", "left");
                m_engine->setSubtitleAlignment("left");
                m_engine->showOsdMessage("Subtitle Alignment: Left");
            }
            break;
        case PlayerAction::SubPosCenter:
            if (m_engine) {
                SettingsManager::instance().setString("Subtitles", "Alignment", "center");
                m_engine->setSubtitleAlignment("center");
                m_engine->showOsdMessage("Subtitle Alignment: Center");
            }
            break;
        case PlayerAction::SubPosRight:
            if (m_engine) {
                SettingsManager::instance().setString("Subtitles", "Alignment", "right");
                m_engine->setSubtitleAlignment("right");
                m_engine->showOsdMessage("Subtitle Alignment: Right");
            }
            break;
        case PlayerAction::BossKey:
            triggerBossKey();
            break;
        case PlayerAction::AddToFavorites:
            if (!m_currentMediaPath.isEmpty()) {
                addFavoriteItem(m_currentMediaPath);
                if (m_engine) {
                    m_engine->showOsdMessage("Added to Favorites: " + QFileInfo(m_currentMediaPath).fileName().toStdString());
                }
            }
            break;
        case PlayerAction::AddFolderToFavorites:
            if (!m_currentMediaPath.isEmpty() && !UrlValidator::isValidMediaUrl(m_currentMediaPath)) {
                QString dir = QFileInfo(m_currentMediaPath).absolutePath();
                if (!dir.isEmpty()) {
                    addFavoriteItem(dir);
                    if (m_engine) {
                        m_engine->showOsdMessage("Folder Added to Favorites: " + QDir(dir).dirName().toStdString());
                    }
                }
            }
            break;
        case PlayerAction::PasteClipboard: {
            if (const auto* mime = QGuiApplication::clipboard()->mimeData()) {
                if (mime->hasUrls()) {
                    QStringList paths;
                    for (const QUrl& u : mime->urls()) {
                        if (u.isLocalFile()) paths.append(u.toLocalFile());
                        else if (UrlValidator::isOpenableStreamUrl(u.toString())) paths.append(u.toString());
                    }
                    if (!paths.isEmpty() && m_playlistController) {
                        int firstIdx = m_playlistController->model()->rowCount();
                        m_playlistController->addPaths(paths);
                        if (firstIdx < m_playlistController->model()->rowCount()) {
                            m_playlistController->playIndex(firstIdx);
                        }
                        break;
                    }
                }
            }
            const QString clipText = QGuiApplication::clipboard()->text().trimmed();
            QFileInfo fi(clipText);
            if (!clipText.isEmpty() && ((fi.exists() && (fi.isFile() || fi.isDir())) || UrlValidator::isOpenableStreamUrl(clipText))) {
                if (m_playlistController) {
                    int firstIdx = m_playlistController->model()->rowCount();
                    m_playlistController->addPath(clipText);
                    if (firstIdx < m_playlistController->model()->rowCount()) {
                        m_playlistController->playIndex(firstIdx);
                    }
                }
            } else if (m_engine) {
                m_engine->showOsdMessage("Clipboard has no valid media path or URL");
            }
            break;
        }
        case PlayerAction::ManageFavorites:
            openEditFavoritesDialog();
            break;
        case PlayerAction::ChapterBookmarkManager:
            openChapterBookmarkDialog();
            break;
        case PlayerAction::SceneBrowserTime:
            openSceneBrowserDialog(0);
            break;
        case PlayerAction::SceneBrowserChapters:
            openSceneBrowserDialog(1);
            break;
        case PlayerAction::AbRepeatList:
            openAbRepeatListDialog();
            break;
        case PlayerAction::RepeatCurrentSubtitle:
            if (m_engine) {
                double nowSec = m_engine->getCurrentTime() - m_engine->getSubtitleDelay();
                const QString extSub = activeExternalSubtitlePath();
                auto cues = !extSub.isEmpty()
                                ? SubtitleBrowserDialog::parseSubtitleFile(extSub)
                                : SubtitleBrowserDialog::parseEmbeddedSubtitles(m_currentMediaPath, activeEmbeddedSubtitleOrder());
                bool found = false;
                for (const auto& c : cues) {
                    if (nowSec >= c.startSec - 0.15 && nowSec <= c.endSec + 0.15) {
                        m_engine->setLoopRange(c.startSec + m_engine->getSubtitleDelay(),
                                               c.endSec + m_engine->getSubtitleDelay(), 0);
                        if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
                        m_engine->showOsdMessage("Repeating Subtitle Cue");
                        found = true;
                        break;
                    }
                }
                if (!found) m_engine->showOsdMessage("No active subtitle cue at current position");
            }
            break;
        case PlayerAction::ShiftAbLoopLeft:
            if (m_engine) {
                m_engine->shiftLoopRange(-1.0);
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::ShiftAbLoopRight:
            if (m_engine) {
                m_engine->shiftLoopRange(+1.0);
                if (m_controlBar) m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
            }
            break;
        case PlayerAction::ShaderPreResizeStack:
            openShaderStackDialog(0);
            break;
        case PlayerAction::ShaderPostResizeStack:
            openShaderStackDialog(1);
            break;
        case PlayerAction::ExtendCropSettings:
            openExtendCropDialog();
            break;
        case PlayerAction::FileNavigator:
            openFileNavigatorDialog();
            break;
        case PlayerAction::ToggleVr360:
            if (m_engine) {
                bool next = !m_engine->isVr360Enabled();
                m_engine->setVr360Enabled(next);
                m_engine->showOsdMessage(next ? "360° VR Projection: On (Drag to Look, Wheel to Zoom)" : "360° VR Projection: Off");
            }
            break;
        case PlayerAction::AudioStretchToggle:
            if (m_engine) {
                bool next = !m_engine->isAudioPitchCorrectionEnabled();
                m_engine->setAudioPitchCorrection(next);
                SettingsManager::instance().setBool("Audio", "PitchCorrection", next);
                syncControlBox();
                m_engine->showOsdMessage(next ? "Audio Time Stretch (Pitch Lock): On" : "Audio Time Stretch: Off");
            }
            break;
        case PlayerAction::SeekPreviousKeyframe:
            if (m_engine) {
                m_engine->seekRelativeWithMode(-2.0, true);
                m_engine->showOsdMessage("Previous Keyframe");
            }
            break;
        case PlayerAction::SeekNextKeyframe:
            if (m_engine) {
                m_engine->seekRelativeWithMode(+2.0, true);
                m_engine->showOsdMessage("Next Keyframe");
            }
            break;
        case PlayerAction::VideoZoomInNumpad:
            adjustZoom(0.1);
            break;
        case PlayerAction::VideoZoomOutNumpad:
            adjustZoom(-0.1);
            break;
        case PlayerAction::WindowMaximizeToggle:
            if (isFullScreen()) showNormal();
            else if (isMaximized()) showNormal();
            else showMaximized();
            break;
        case PlayerAction::FullscreenKeepRatio:
            if (m_engine) {
                m_engine->setVideoFillMode(false);
                m_engine->showOsdMessage("Fullscreen: Keep Aspect Ratio");
            }
            if (!isFullScreen()) showFullScreen();
            break;
        case PlayerAction::FullscreenStretch:
            if (m_engine) {
                m_engine->setVideoFillMode(true);
                m_engine->showOsdMessage("Fullscreen: Stretch to Screen");
            }
            if (!isFullScreen()) showFullScreen();
            break;
        case PlayerAction::FullscreenNextMonitor: {
            const auto screens = QGuiApplication::screens();
            if (screens.size() > 1) {
                QScreen* cur = QGuiApplication::screenAt(frameGeometry().center());
                int idx = screens.indexOf(cur);
                QScreen* nxt = screens[(idx + 1) % screens.size()];
                if (isFullScreen()) showNormal();
                if (windowHandle()) windowHandle()->setScreen(nxt);
                setGeometry(nxt->availableGeometry());
                showFullScreen();
            } else if (!isFullScreen()) {
                showFullScreen();
            }
            break;
        }
        case PlayerAction::WindowSnapTopLeft:
        case PlayerAction::WindowSnapTop:
        case PlayerAction::WindowSnapTopRight:
        case PlayerAction::WindowSnapLeft:
        case PlayerAction::WindowSnapRight:
        case PlayerAction::WindowSnapBottomLeft:
        case PlayerAction::WindowSnapBottom:
        case PlayerAction::WindowSnapBottomRight: {
            if (isFullScreen() || isMaximized()) showNormal();
            if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
                QRect a = scr->availableGeometry();
                const int w = std::min(width(), a.width());
                const int h = std::min(height(), a.height());
                int nx = a.left() + (a.width() - w) / 2;
                int ny = a.top() + (a.height() - h) / 2;
                if (act == PlayerAction::WindowSnapTopLeft || act == PlayerAction::WindowSnapLeft || act == PlayerAction::WindowSnapBottomLeft) nx = a.left();
                if (act == PlayerAction::WindowSnapTopRight || act == PlayerAction::WindowSnapRight || act == PlayerAction::WindowSnapBottomRight) nx = a.right() - w + 1;
                if (act == PlayerAction::WindowSnapTopLeft || act == PlayerAction::WindowSnapTop || act == PlayerAction::WindowSnapTopRight) ny = a.top();
                if (act == PlayerAction::WindowSnapBottomLeft || act == PlayerAction::WindowSnapBottom || act == PlayerAction::WindowSnapBottomRight) ny = a.bottom() - h + 1;
                move(nx, ny);
            }
            break;
        }
        case PlayerAction::DeleteCurrentMedia: {
            if (m_currentMediaPath.isEmpty() || UrlValidator::isValidMediaUrl(m_currentMediaPath) || !QFileInfo::exists(m_currentMediaPath)) {
                break;
            }
            if (QMessageBox::question(this, "Delete Media File",
                                      QString("Move current file to Trash / Recycle Bin?\n\n%1").arg(m_currentMediaPath),
                                      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
                QString victim = m_currentMediaPath;
                int curIdx = m_playlistController ? m_playlistController->currentIndex() : -1;
                if (m_engine) m_engine->stop();
                deleteMediaFileWithRetry(victim, curIdx, 0);
            }
            break;
        }
        case PlayerAction::ExitApplication:
            requestExplicitExit();
            break;
        default: break;
    }
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
    // 1. Respect active text/numeric input widgets before matching player hotkeys
    if (QWidget* focused = focusWidget()) {
        if (qobject_cast<QLineEdit*>(focused) ||
            qobject_cast<QTextEdit*>(focused) ||
            qobject_cast<QPlainTextEdit*>(focused) ||
            qobject_cast<QAbstractSpinBox*>(focused) ||
            qobject_cast<QKeySequenceEdit*>(focused)) {
            QMainWindow::keyPressEvent(event);
            return;
        }
    }

    // 2. Escape exits fullscreen cleanly; when windowed, let ActionManager match custom Escape bindings first
    if (event->key() == Qt::Key_Escape) {
        if (isFullScreen()) {
            showNormal();
            return;
        }
    }

    // 3. Multimedia hardware keys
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
                if (m_playlistController) m_playlistController->playNext(true);
                return;
            case Qt::Key_MediaPrevious:
                if (m_playlistController) m_playlistController->playPrevious();
                return;
            default:
                break;
        }
    }

    // 4. Unified ActionManager dispatch (authoritative for all bindings and cleared hotkeys)
    PlayerAction matchedAction{};
    if (ActionManager::instance().matchAction(event, matchedAction, false)) {
        dispatchPlayerAction(matchedAction);
        return;
    }

    QMainWindow::keyPressEvent(event);
}

void MainWindow::contextMenuEvent(QContextMenuEvent* event) {
    auto menu = ContextMenuBuilder::buildMenu(this);
    menu->exec(event->globalPos());
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    } else if (event->mimeData()->hasText() &&
               UrlValidator::isOpenableStreamUrl(event->mimeData()->text().trimmed())) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    static const QStringList subExts = {"srt", "ass", "ssa", "vtt", "sub", "idx", "smi", "lrc", "rt"};
    const auto urls = event->mimeData()->urls();
    QStringList mediaPaths;
    for (const auto& u : urls) {
        if (u.isLocalFile()) {
            QString lp = u.toLocalFile();
            if (lp.isEmpty()) continue;
            if (subExts.contains(QFileInfo(lp).suffix().toLower()) && m_engine) {
                m_engine->loadExternalSubtitle(lp.toStdString());
                m_lastExternalSubPath = lp;
                m_engine->showOsdMessage("Subtitle loaded: " + QFileInfo(lp).fileName().toStdString());
                continue;
            }
            mediaPaths.append(lp);
        } else if (UrlValidator::isOpenableStreamUrl(u.toString())) {
            mediaPaths.append(u.toString());
        }
    }
    if (mediaPaths.isEmpty() && event->mimeData()->hasText()) {
        const QString textUrl = event->mimeData()->text().trimmed();
        if (UrlValidator::isOpenableStreamUrl(textUrl)) {
            mediaPaths.append(textUrl);
        }
    }
    if (!mediaPaths.isEmpty() && m_playlistController) {
        const int startRow = m_playlistController->model()->rowCount();
        m_playlistController->addPaths(mediaPaths);
        const bool enqueueOnly = event->modifiers().testFlag(Qt::ShiftModifier);
        if (!enqueueOnly && startRow < m_playlistController->model()->rowCount()) {
            m_playlistController->playIndex(startRow);
        } else if (m_playlistController->currentIndex() == -1 && m_playlistController->model()->rowCount() > 0) {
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
                if (!dlg.userAgent().isEmpty() || !dlg.referer().isEmpty() || !dlg.extraHeaders().isEmpty()) {
                    m_engine->setHttpOptions(
                        dlg.userAgent().toStdString(),
                        dlg.referer().toStdString(),
                        dlg.extraHeaders().toStdString());
                }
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
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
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
    QStringList files = QFileDialog::getOpenFileNames(
        this,
        "Open Media or Playlist",
        "",
        "Media & Playlists (*.mp4 *.m4v *.mkv *.avi *.mov *.wmv *.flv *.webm *.ts *.m2ts *.mts *.mpg *.mpeg *.vob *.ogv *.3gp *.rmvb *.mp3 *.flac *.wav *.aac *.ogg *.m4a *.opus *.wma *.ape *.ac3 *.dts *.alac *.aiff *.mka *.dpl *.m3u *.m3u8 *.pls *.asx *.wax *.wpl *.cue *.xspf);;All Files (*.*)");
    if (files.isEmpty()) return;
    if (files.size() == 1) {
        openMediaPath(files.first());
        return;
    }
    if (m_playlistController) {
        int startRow = m_playlistController->model()->rowCount();
        m_playlistController->addPaths(files);
        if (startRow < m_playlistController->model()->rowCount()) {
            m_playlistController->playIndex(startRow);
        }
    } else {
        openMediaPath(files.first());
    }
}

void MainWindow::openMediaPath(const QString& pathOrUrl) {
    if (pathOrUrl.isEmpty()) return;
    if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
        idleLogo->setLoading(true);
    }

    QString ext = QFileInfo(pathOrUrl).suffix().toLower();
    if ((ext == "dpl" || ext == "m3u" || ext == "m3u8" || ext == "pls" || ext == "asx" || ext == "wax" || ext == "wpl" || ext == "zpl" || ext == "cue" || ext == "xspf") && m_playlistController) {
        m_playlistController->addPath(pathOrUrl);
        if (m_playlistController->model()->rowCount() > 0) {
            recordRecentFile(pathOrUrl);
            m_playlistController->playIndex(0);
        } else if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
            idleLogo->setLoading(false);
        }
        return;
    }

    bool playedFromPlaylist = false;
    if (m_playlistController) {
        int beforeCount = m_playlistController->model()->rowCount();
        m_playlistController->addPath(pathOrUrl);
        int afterCount = m_playlistController->model()->rowCount();
        if (afterCount > beforeCount) {
            m_playlistController->playIndex(beforeCount);
            playedFromPlaylist = true;
            const int openAddMode = SettingsManager::instance().getBool("Playback", "AutoAddSimilarFiles", true)
                                        ? std::clamp(SettingsManager::instance().getInt("Playback", "FileOpenAddMode", 1), 1, 2)
                                        : 0;
            if (!UrlValidator::isValidMediaUrl(pathOrUrl) && QFileInfo(pathOrUrl).isFile() && openAddMode != 0) {
                QFileInfo fi(pathOrUrl);
                static const QStringList audioExts = {
                    "mp3", "flac", "wav", "aac", "ogg", "m4a", "opus",
                    "wma", "ape", "ac3", "dts", "alac", "aiff", "mka"
                };
                const bool srcIsAudio = audioExts.contains(fi.suffix().toLower());
                QStringList existing;
                for (const auto& it : m_playlistController->model()->items()) {
                    existing.append(QFileInfo(QString::fromStdString(it.filePath)).absoluteFilePath());
                }
                QStringList entries = fi.dir().entryList(QDir::Files | QDir::NoSymLinks, QDir::Name);
                QStringList siblings;
                for (const QString& entry : entries) {
                    QString cand = fi.dir().filePath(entry);
                    if (!PlaylistController::isSupportedMediaFile(cand)) continue;
                    if (openAddMode == 1 && audioExts.contains(QFileInfo(cand).suffix().toLower()) != srcIsAudio) {
                        continue;
                    }
                    QString absCand = QFileInfo(cand).absoluteFilePath();
                    if (!existing.contains(absCand)) {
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

    if (!playedFromPlaylist) {
        m_lastExternalSubPath.clear();
        m_currentMediaPath = pathOrUrl;
        if (m_subtitleManager && !UrlValidator::isValidMediaUrl(pathOrUrl) && QFileInfo(pathOrUrl).isFile()) {
            m_subtitleManager->autoLoadMatchingSubtitles(pathOrUrl.toStdString());
            QStringList matched = m_subtitleManager->findMatchingSubtitles(pathOrUrl.toStdString());
            if (!matched.isEmpty()) m_lastExternalSubPath = matched.last();
        }
    }
    const QString effectivePath = m_currentMediaPath.isEmpty() ? pathOrUrl : m_currentMediaPath;
    if (m_titleBar) {
        QString label = UrlValidator::isValidMediaUrl(effectivePath)
                            ? UrlValidator::sanitizeForLogging(effectivePath)
                            : QFileInfo(effectivePath).fileName();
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

bool MainWindow::isAudioStretchEnabled() const {
    if (m_engine) return m_engine->isAudioPitchCorrectionEnabled();
    return SettingsManager::instance().getBool("Audio", "PitchCorrection", true);
}

int MainWindow::activeEmbeddedSubtitleOrder() const {
    if (!m_engine) return 0;
    const auto tracks = m_engine->getTracks();
    int order = 0;
    for (const auto& tr : tracks) {
        if (tr.type == "sub" && !tr.external) {
            if (tr.selected) return order;
            ++order;
        }
    }
    return 0;
}

void MainWindow::reloadAbRepeatSections() {
    m_abSections = BookmarkManager::loadRepeatSections(m_currentMediaPath);
    m_abSectionIdx = -1;
}

void MainWindow::deleteMediaFileWithRetry(const QString& victim, int playlistRow, int attempt) {
    if (QFile::moveToTrash(victim)) {
        const QString pbf = BookmarkManager::pbfPathForMedia(victim);
        if (!pbf.isEmpty() && QFileInfo::exists(pbf)) {
            QFile::remove(pbf);
        }
        if (m_playlistController && playlistRow >= 0 && playlistRow < m_playlistController->model()->rowCount()) {
            m_playlistController->model()->removeRow(playlistRow);
            if (m_playlistController->model()->rowCount() > 0) {
                m_playlistController->playIndex(std::min(playlistRow, m_playlistController->model()->rowCount() - 1));
            } else {
                closePlayback();
            }
        }
        return;
    }
    if (attempt < 3) {
        QTimer::singleShot(120, this, [this, victim, playlistRow, attempt]() {
            deleteMediaFileWithRetry(victim, playlistRow, attempt + 1);
        });
    } else if (m_engine) {
        m_engine->showOsdMessage("Could not move file to Trash: " + QFileInfo(victim).fileName().toStdString(), 2500);
    }
}

void MainWindow::openChapterBookmarkDialog() {
    ChapterBookmarkDialog dlg(m_engine.get(), m_currentMediaPath, this);
    connect(&dlg, &ChapterBookmarkDialog::bookmarksModified, this, &MainWindow::refreshBookmarkMarkers);
    connect(&dlg, &ChapterBookmarkDialog::openUrlRequested, this, &MainWindow::openMediaPath);
    dlg.exec();
}

void MainWindow::openSceneBrowserDialog(int initialMode) {
    const double subDelay = m_engine ? m_engine->getSubtitleDelay() : 0.0;
    SceneBrowserDialog dlg(m_engine.get(), m_currentMediaPath, activeExternalSubtitlePath(),
                           initialMode, this, subDelay, activeEmbeddedSubtitleOrder());
    dlg.exec();
}

void MainWindow::openAbRepeatListDialog() {
    AbRepeatListDialog dlg(m_engine.get(), m_currentMediaPath, this);
    connect(&dlg, &AbRepeatListDialog::sectionsModified, this, &MainWindow::reloadAbRepeatSections);
    dlg.exec();
    reloadAbRepeatSections();
    if (m_controlBar && m_engine) {
        m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
    }
}

void MainWindow::openShaderStackDialog(int initialTab) {
    QString dir = resolveShaderDir();
    if (dir.isEmpty()) dir = AppPaths::appDataDir() + "/shaders";
    ShaderStackDialog dlg(m_engine.get(), dir, availableShaders(), initialTab, this);
    connect(&dlg, &ShaderStackDialog::shaderStacksApplied, this,
            [this](const QStringList& preList, const QStringList& postList) {
                auto toNames = [](const QStringList& list) {
                    QStringList names;
                    for (const QString& p : list) names.append(QFileInfo(p).fileName());
                    return names;
                };
                QStringList preNames = toNames(preList);
                QStringList postNames = toNames(postList);
                m_activeShaders = preNames + postNames;
                SettingsManager::instance().setString("Video", "PreResizeShaders", preNames.join(";;").toStdString());
                SettingsManager::instance().setString("Video", "PostResizeShaders", postNames.join(";;").toStdString());
            });
    dlg.exec();
}

void MainWindow::openExtendCropDialog() {
    ExtendCropDialog dlg(m_engine.get(), this);
    dlg.exec();
    syncControlBox();
}

void MainWindow::openFileNavigatorDialog() {
    QString initDir;
    if (!m_currentMediaPath.isEmpty() && !UrlValidator::isValidMediaUrl(m_currentMediaPath)) {
        initDir = QFileInfo(m_currentMediaPath).absolutePath();
    }
    FileNavigatorDialog dlg(favoriteItems(), recentFiles(), initDir, this);
    connect(&dlg, &FileNavigatorDialog::playPathRequested, this, &MainWindow::openMediaPath);
    connect(&dlg, &FileNavigatorDialog::enqueuePathRequested, this, [this](const QString& path) {
        if (m_playlistController) m_playlistController->addPath(path);
    });
    dlg.exec();
}

void MainWindow::openSubtitleBrowser() {
    SubtitleBrowserDialog dlg(m_engine.get(), m_subtitleManager.get(), activeExternalSubtitlePath(), this);
    dlg.exec();
}

void MainWindow::openFilterManagerDialog() {
    FilterManagerDialog dlg(m_engine.get(), m_activeShaders, this);
    connect(&dlg, &FilterManagerDialog::clearShadersRequested, this, &MainWindow::clearPixelShaders);
    connect(&dlg, &FilterManagerDialog::clearAudioFiltersRequested, this, [this]() {
        if (!m_engine) return;
        m_engine->setEqualizerEnabled(false);
        m_engine->setAudioNormalization(false);
        m_engine->setAudioEffects(AudioEffects{});
        syncControlBox();
    });
    connect(&dlg, &FilterManagerDialog::clearVideoFiltersRequested, this, [this]() {
        if (!m_engine) return;
        m_engine->setVideoFlip(false, false);
        m_engine->setVideoEffects(VideoEffects{});
        m_engine->setDeinterlacing("off");
        syncControlBox();
    });
    dlg.exec();
}

void MainWindow::createThumbnailSheet() {
    if (!m_engine || m_currentMediaPath.isEmpty() || !QFileInfo::exists(m_currentMediaPath)) {
        if (m_engine) m_engine->showOsdMessage("Thumbnail sheet requires an active local media file");
        return;
    }
    double dur = m_engine->getDuration();
    if (dur <= 0.5) {
        m_engine->showOsdMessage("Media duration unavailable for thumbnail sheet");
        return;
    }

    constexpr int cols = 4;
    constexpr int rows = 4;
    constexpr int cellW = 320;
    constexpr int cellH = 180;
    constexpr int pad = 12;
    constexpr int headerH = 56;
    const int sheetW = cols * cellW + (cols + 1) * pad;
    const int sheetH = headerH + rows * cellH + (rows + 1) * pad;

    const QString mediaPath = m_currentMediaPath;
    QFileInfo fi(mediaPath);
    const QString fileName = fi.fileName();
    const QString baseName = fi.completeBaseName();
    const qint64 fileSizeBytes = fi.size();
    int vw = 0, vh = 0;
    m_engine->getVideoDimensions(vw, vh);

    std::vector<double> times;
    times.reserve(cols * rows);
    for (int i = 0; i < cols * rows; ++i) {
        times.push_back(dur * (i + 0.5) / (cols * rows));
    }

    auto* progress = new QProgressDialog("Generating thumbnail contact sheet...", "Cancel", 0, cols * rows, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setAttribute(Qt::WA_DeleteOnClose, true);
    progress->setMinimumDuration(0);
    progress->setValue(0);

    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    connect(progress, &QProgressDialog::canceled, this, [cancelFlag]() {
        cancelFlag->store(true, std::memory_order_release);
    });

    QPointer<MainWindow> safeWin(this);
    QPointer<QProgressDialog> safeProg(progress);

    std::thread([safeWin, safeProg, cancelFlag, mediaPath, times, dur, vw, vh, fileName, baseName, fileSizeBytes]() {
        auto frames = ThumbnailExtractor::extractFramesBatch(
            mediaPath, times, QSize(cellW, cellH), cancelFlag.get(),
            [safeProg, cancelFlag](int done, int) {
                if (cancelFlag->load(std::memory_order_acquire)) return;
                QMetaObject::invokeMethod(qApp, [safeProg, done]() {
                    if (safeProg) safeProg->setValue(done);
                }, Qt::QueuedConnection);
            });

        if (cancelFlag->load(std::memory_order_acquire)) {
            QMetaObject::invokeMethod(qApp, [safeWin, safeProg]() {
                if (safeProg) safeProg->close();
                if (safeWin && safeWin->engine()) {
                    safeWin->engine()->showOsdMessage("Thumbnail sheet canceled");
                }
            }, Qt::QueuedConnection);
            return;
        }

        QImage sheet(sheetW, sheetH, QImage::Format_ARGB32);
        sheet.fill(QColor(20, 22, 26));
        QPainter p(&sheet);
        p.setRenderHint(QPainter::Antialiasing, true);

        p.setPen(QColor(235, 238, 244));
        p.setFont(QFont("Segoe UI", 12, QFont::Bold));
        p.drawText(QRect(pad, 8, sheetW - 2 * pad, 24), Qt::AlignLeft | Qt::AlignVCenter, fileName);

        int totalSec = static_cast<int>(dur);
        QString meta = QString("Duration: %1:%2:%3  |  Resolution: %4x%5  |  Size: %6 MB")
                           .arg(totalSec / 3600, 2, 10, QChar('0'))
                           .arg((totalSec % 3600) / 60, 2, 10, QChar('0'))
                           .arg(totalSec % 60, 2, 10, QChar('0'))
                           .arg(vw).arg(vh)
                           .arg(fileSizeBytes / (1024.0 * 1024.0), 0, 'f', 1);
        p.setPen(QColor(165, 170, 180));
        p.setFont(QFont("Segoe UI", 9));
        p.drawText(QRect(pad, 30, sheetW - 2 * pad, 20), Qt::AlignLeft | Qt::AlignVCenter, meta);

        int extracted = 0;
        for (int i = 0; i < static_cast<int>(times.size()); ++i) {
            const QImage& thumb = frames[i];
            int r = i / cols;
            int c = i % cols;
            int x = pad + c * (cellW + pad);
            int y = headerH + pad + r * (cellH + pad);
            p.fillRect(QRect(x, y, cellW, cellH), QColor(12, 12, 16));
            if (!thumb.isNull()) {
                ++extracted;
                int tx = x + (cellW - thumb.width()) / 2;
                int ty = y + (cellH - thumb.height()) / 2;
                p.drawImage(tx, ty, thumb);
            }
            int ts = static_cast<int>(times[i]);
            QString tsStr = QString::asprintf("%02d:%02d:%02d", ts / 3600, (ts % 3600) / 60, ts % 60);
            p.fillRect(QRect(x + cellW - 64, y + cellH - 22, 60, 18), QColor(0, 0, 0, 175));
            p.setPen(Qt::white);
            p.setFont(QFont("Segoe UI", 8, QFont::Bold));
            p.drawText(QRect(x + cellW - 64, y + cellH - 22, 60, 18), Qt::AlignCenter, tsStr);
        }
        p.end();

        QString outPath = FrameCaptureHelper::generateUniqueFilePath(
            FrameCaptureHelper::getCaptureDirectory(), baseName + "_sheet", "png");
        bool ok = (extracted > 0 && sheet.save(outPath, "PNG"));

        QMetaObject::invokeMethod(qApp, [safeWin, safeProg, ok, outPath]() {
            if (safeProg) safeProg->close();
            if (safeWin && safeWin->engine()) {
                if (ok) {
                    safeWin->engine()->showOsdMessage(
                        "Thumbnail sheet saved: " + QFileInfo(outPath).fileName().toStdString(), 2500);
                } else {
                    safeWin->engine()->showOsdMessage("Failed to create thumbnail contact sheet");
                }
            }
        }, Qt::QueuedConnection);
    }).detach();
}

void MainWindow::addBookmarkAtCurrentPos() {
    if (!m_engine || m_currentMediaPath.isEmpty()) return;
    int64_t ms = static_cast<int64_t>(std::max(0.0, m_engine->getCurrentTime()) * 1000.0);
    if (BookmarkManager::addBookmark(m_currentMediaPath, ms)) {
        refreshBookmarkMarkers();
        int sec = static_cast<int>(ms / 1000);
        m_engine->showOsdMessage(
            QString::asprintf("Bookmark Added (%02d:%02d:%02d)", sec / 3600, (sec % 3600) / 60, sec % 60).toStdString());
    }
}

void MainWindow::refreshBookmarkMarkers() {
    if (!m_controlBar) return;
    std::vector<double> times;
    if (!m_currentMediaPath.isEmpty()) {
        for (const auto& bm : BookmarkManager::loadBookmarks(m_currentMediaPath)) {
            times.push_back(bm.timeMs / 1000.0);
        }
    }
    m_controlBar->setBookmarks(times);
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
        updateEffectiveAlwaysOnTop();
        if (m_titleBar) m_titleBar->setVisible(true);
        if (m_controlBar) m_controlBar->setVisible(true);
        showNormal();
        if (m_engine) m_engine->showOsdMessage("Desktop Mode: Disabled");
    }
}

QString MainWindow::activeExternalSubtitlePath() const {
    if (m_engine) {
        for (const auto& t : m_engine->getTracks()) {
            if (t.type == "sub" && t.selected && !t.external) {
                return {};
            }
        }
    }
    return m_lastExternalSubPath;
}

int MainWindow::dockedPlaylistWidth() const {
    if (m_playlistDrawer && m_playlistDrawer->isVisible() && !m_playlistDrawer->isAutoHideEnabled()) {
        return m_playlistDrawer->width();
    }
    return 0;
}

void MainWindow::applyEffectiveSubBottomMargin() {
    if (!m_engine) return;
    auto& sm = SettingsManager::instance();
    double target = sm.getDouble("Subtitles", "BottomMarginRatio", 0.0);
    if (sm.getBool("Subtitles", "MarginOnlyWhenSubExists", false)) {
        bool hasVisibleSub = false;
        if (m_engine->isSubtitleVisible()) {
            for (const auto& t : m_engine->getTracks()) {
                if (t.type == "sub" && t.selected) {
                    hasVisibleSub = true;
                    break;
                }
            }
        }
        if (!hasVisibleSub) target = 0.0;
    }
    m_engine->setSubtitleBottomMarginRatio(target);
}

void MainWindow::applyAutoRotateForMedia() {
    if (!m_engine) return;
    const int mode = SettingsManager::instance().getInt("Video", "AutoRotateMode", 0);
    if (mode == 0) {
        m_engine->setAutoRotate(SettingsManager::instance().getBool("General", "AutoRotate", true));
        return;
    }
    int vw = 0, vh = 0;
    if (!m_engine->getVideoDimensions(vw, vh) || vw <= 0 || vh <= 0) return;
    const bool videoPortrait = (vh > vw);
    const int deg = (mode == 1) ? (videoPortrait ? 90 : 0) : (videoPortrait ? 270 : 180);
    m_engine->setVideoRotation(deg);
}

void MainWindow::ensureTrayIcon() {
    if (m_trayIcon) return;
    m_trayIcon = new QSystemTrayIcon(QIcon(":/icons/app_icon.png"), this);
    QString tipTitle = !m_currentMediaPath.isEmpty() ? (QFileInfo(m_currentMediaPath).fileName() + " - JonakiPlayer") : QStringLiteral("JonakiPlayer");
    m_trayIcon->setToolTip(tipTitle);
    auto* trayMenu = new QMenu(this);
    trayMenu->addAction("Show / Restore", this, &MainWindow::restoreFromTray);
    trayMenu->addAction("Play / Pause", this, [this]() {
        m_bossPaused = false;
        togglePlayPauseWithOverlay();
    });
    trayMenu->addAction("Stop", this, [this]() {
        m_bossPaused = false;
        if (m_engine) m_engine->stop();
    });
    trayMenu->addAction("Previous Track", this, [this]() { if (m_playlistController) m_playlistController->playPrevious(); });
    trayMenu->addAction("Next Track", this, [this]() { if (m_playlistController) m_playlistController->playNext(true); });
    trayMenu->addAction("Mute / Unmute", this, [this]() {
        m_bossMuted = false;
        dispatchPlayerAction(PlayerAction::ToggleMute);
    });
    trayMenu->addSeparator();
    trayMenu->addAction("Exit", this, &MainWindow::requestExplicitExit);
    m_trayIcon->setContextMenu(trayMenu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::DoubleClick || reason == QSystemTrayIcon::Trigger) {
            restoreFromTray();
        }
    });
}

void MainWindow::restoreFromTray() {
    if (m_wasFullScreenBeforeTray) {
        showFullScreen();
    } else if (m_wasMaximizedBeforeTray) {
        showMaximized();
    } else {
        showNormal();
    }
    m_wasFullScreenBeforeTray = false;
    m_wasMaximizedBeforeTray = false;
    raise();
    activateWindow();
    if (m_wasControlBoxVisible && m_controlBox) {
        m_controlBox->show();
        m_controlBox->raise();
    }
    m_wasControlBoxVisible = false;
    const int tb = SettingsManager::instance().getInt("General", "TrayBehavior", 0);
    if (m_trayIcon && tb == 0) {
        m_trayIcon->hide();
    }
    if (m_engine) {
        if (m_bossMuted) {
            m_engine->setMute(false);
            if (m_controlBar) m_controlBar->setMuted(false);
            m_bossMuted = false;
        }
        if (m_bossPaused && m_engine->getState() == PlaybackState::Paused) {
            m_engine->play();
        }
        m_bossPaused = false;
        syncControlBox();
    }
}

void MainWindow::triggerBossKey() {
    if (m_engine) {
        if (m_engine->getState() == PlaybackState::Playing) {
            m_bossPaused = true;
            m_engine->pause();
        }
        if (!m_engine->isMute()) {
            m_bossMuted = true;
            m_engine->setMute(true);
            if (m_controlBar) m_controlBar->setMuted(true);
        }
    }
    minimizeToTray();
}

QStringList MainWindow::favoriteItems() const {
    QString raw = QString::fromStdString(SettingsManager::instance().getString("Favorites", "Items", ""));
    return raw.split(";;", Qt::SkipEmptyParts);
}

void MainWindow::addFavoriteItem(const QString& path) {
    if (path.isEmpty()) return;
    QStringList items = favoriteItems();
    items.removeAll(path);
    items.prepend(path);
    while (items.size() > 30) items.removeLast();
    SettingsManager::instance().setString("Favorites", "Items", items.join(";;").toStdString());
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
}

void MainWindow::clearFavorites() {
    SettingsManager::instance().setString("Favorites", "Items", "");
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
}

void MainWindow::openEditFavoritesDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle("Edit Favorites");
    dlg.resize(480, 340);
    auto* lay = new QVBoxLayout(&dlg);
    auto* lst = new QListWidget(&dlg);
    for (const QString& fav : favoriteItems()) {
        QFileInfo fi(fav);
        QString label = UrlValidator::isValidMediaUrl(fav) ? UrlValidator::sanitizeForLogging(fav)
                        : (fi.isDir() ? QString("[Folder] %1 (%2)").arg(fi.fileName(), fav)
                                      : QString("%1 (%2)").arg(fi.fileName(), fav));
        auto* it = new QListWidgetItem(label);
        it->setData(Qt::UserRole, fav);
        lst->addItem(it);
    }
    lay->addWidget(lst, 1);
    auto* row = new QHBoxLayout();
    auto* btnUp = new QPushButton("Up", &dlg);
    auto* btnDown = new QPushButton("Down", &dlg);
    auto* btnDel = new QPushButton("Remove", &dlg);
    auto* btnPlay = new QPushButton("Open / Play", &dlg);
    auto* btnOk = new QPushButton("Save", &dlg);
    auto* btnCancel = new QPushButton("Cancel", &dlg);
    row->addWidget(btnUp); row->addWidget(btnDown); row->addWidget(btnDel); row->addWidget(btnPlay);
    row->addStretch(); row->addWidget(btnOk); row->addWidget(btnCancel);
    lay->addLayout(row);

    connect(btnUp, &QPushButton::clicked, &dlg, [lst]() {
        int r = lst->currentRow();
        if (r > 0) { lst->insertItem(r - 1, lst->takeItem(r)); lst->setCurrentRow(r - 1); }
    });
    connect(btnDown, &QPushButton::clicked, &dlg, [lst]() {
        int r = lst->currentRow();
        if (r >= 0 && r + 1 < lst->count()) { lst->insertItem(r + 1, lst->takeItem(r)); lst->setCurrentRow(r + 1); }
    });
    connect(btnDel, &QPushButton::clicked, &dlg, [lst]() {
        int r = lst->currentRow();
        if (r >= 0) delete lst->takeItem(r);
    });
    connect(btnPlay, &QPushButton::clicked, &dlg, [this, lst, &dlg]() {
        if (auto* it = lst->currentItem()) {
            openMediaPath(it->data(Qt::UserRole).toString());
            dlg.accept();
        }
    });
    connect(btnOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(btnCancel, &QPushButton::clicked, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        QStringList next;
        for (int i = 0; i < lst->count(); ++i) {
            next.append(lst->item(i)->data(Qt::UserRole).toString());
        }
        SettingsManager::instance().setString("Favorites", "Items", next.join(";;").toStdString());
        SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
    }
}

void MainWindow::setFinishAction(int action) {
    m_finishAction = std::clamp(action, 0, 2);
    SettingsManager::instance().setInt("Playback", "FinishAction", m_finishAction);
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
}

void MainWindow::requestExplicitExit() {
    m_explicitExitRequested = true;
    close();
}

void MainWindow::minimizeToTray() {
    m_wasFullScreenBeforeTray = isFullScreen();
    m_wasMaximizedBeforeTray = isMaximized();
    m_wasControlBoxVisible = (m_controlBox && m_controlBox->isVisible());
    if (m_wasControlBoxVisible) m_controlBox->hide();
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
    SettingsManager::instance().setInt("Window", "Opacity", p);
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

QStringList MainWindow::availableShaders() const {
    QStringList out;
    auto collectFrom = [&out](const QString& d) {
        if (d.isEmpty() || !QDir(d).exists()) return;
        for (const QString& f : QDir(d).entryList({"*.glsl"}, QDir::Files, QDir::Name)) {
            if (!out.contains(f)) out.append(f);
        }
    };
    collectFrom(resolveShaderDir());
    collectFrom(AppPaths::appDataDir() + "/shaders");
    return out;
}

static QString findShaderFullPath(const QString& builtInDir, const QString& shaderFile) {
    QString userFile = QDir(AppPaths::appDataDir() + "/shaders").filePath(shaderFile);
    if (QFileInfo::exists(userFile)) return userFile;
    if (!builtInDir.isEmpty()) {
        QString builtIn = QDir(builtInDir).filePath(shaderFile);
        if (QFileInfo::exists(builtIn)) return builtIn;
    }
    return {};
}

void MainWindow::clearPixelShaders() {
    if (!m_engine) return;
    m_activeShaders.clear();
    m_engine->setGlslShaderStacks({}, {});
    SettingsManager::instance().setString("Video", "PreResizeShaders", "");
    SettingsManager::instance().setString("Video", "PostResizeShaders", "");
    m_engine->showOsdMessage("Pixel Shaders: Cleared");
}

void MainWindow::applyPixelShader(const QString& shaderFile) {
    if (!m_engine) return;
    if (shaderFile.isEmpty()) {
        clearPixelShaders();
        return;
    }
    const QString dir = resolveShaderDir();
    QString full = findShaderFullPath(dir, shaderFile);
    if (!full.isEmpty()) {
        std::vector<std::string> preVec;
        QStringList preNames;
        const QString preRaw = QString::fromStdString(SettingsManager::instance().getString("Video", "PreResizeShaders", ""));
        for (const QString& fn : preRaw.split(";;", Qt::SkipEmptyParts)) {
            QString p = findShaderFullPath(dir, fn);
            if (!p.isEmpty()) {
                preVec.push_back(p.toStdString());
                preNames.append(fn);
            }
        }
        m_activeShaders = preNames + QStringList{shaderFile};
        m_engine->setGlslShaderStacks(preVec, {full.toStdString()});
        SettingsManager::instance().setString("Video", "PostResizeShaders", shaderFile.toStdString());
        m_engine->showOsdMessage("Pixel Shader: " + QFileInfo(shaderFile).completeBaseName().toStdString());
    }
}

void MainWindow::togglePixelShader(const QString& shaderFile) {
    if (!m_engine || shaderFile.isEmpty()) return;
    const QString dir = resolveShaderDir();
    std::vector<std::string> preVec;
    QStringList preNames;
    const QString preRaw = QString::fromStdString(SettingsManager::instance().getString("Video", "PreResizeShaders", ""));
    for (const QString& fn : preRaw.split(";;", Qt::SkipEmptyParts)) {
        QString p = findShaderFullPath(dir, fn);
        if (!p.isEmpty()) {
            preVec.push_back(p.toStdString());
            preNames.append(fn);
        }
    }
    QStringList postNames = QString::fromStdString(
        SettingsManager::instance().getString("Video", "PostResizeShaders", "")).split(";;", Qt::SkipEmptyParts);
    if (postNames.contains(shaderFile)) {
        postNames.removeAll(shaderFile);
    } else if (!preNames.contains(shaderFile)) {
        postNames.append(shaderFile);
    } else {
        preNames.removeAll(shaderFile);
        preVec.clear();
        for (const QString& fn : preNames) {
            QString p = findShaderFullPath(dir, fn);
            if (!p.isEmpty()) preVec.push_back(p.toStdString());
        }
        SettingsManager::instance().setString("Video", "PreResizeShaders", preNames.join(";;").toStdString());
    }
    std::vector<std::string> postVec;
    for (const QString& s : postNames) {
        QString full = findShaderFullPath(dir, s);
        if (!full.isEmpty()) postVec.push_back(full.toStdString());
    }
    m_activeShaders = preNames + postNames;
    m_engine->setGlslShaderStacks(preVec, postVec);
    SettingsManager::instance().setString("Video", "PostResizeShaders", postNames.join(";;").toStdString());
    if (m_activeShaders.isEmpty()) {
        m_engine->showOsdMessage("Pixel Shaders: Off");
    } else {
        m_engine->showOsdMessage(QString("Shaders (%1): %2")
                                     .arg(m_activeShaders.size())
                                     .arg(m_activeShaders.join(", ")).toStdString());
    }
}

void MainWindow::cyclePixelShader() {
    QStringList shaders = {""};
    shaders.append(availableShaders());
    QString cur = m_activeShaders.isEmpty() ? QString() : m_activeShaders.first();
    int idx = shaders.indexOf(cur);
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
        connect(m_controlBox, &ControlBoxDialog::subtitleLoadRequested, this, [this]() {
            dispatchPlayerAction(PlayerAction::LoadSubtitle);
        });
        connect(m_controlBox, &ControlBoxDialog::extendCropCustomRequested, this, &MainWindow::openExtendCropDialog);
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

void MainWindow::closePlayback() {
    if (m_playlistController) {
        m_playlistController->saveCurrentResumePosition();
    }
    m_audioOnlyMode = false;
    m_cueBoundaryAdvancing = false;
    if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
        idleLogo->setLoading(false);
        idleLogo->setCoverArt(QImage(), QString());
    }
    if (m_engine) {
        m_engine->setAudioMeteringEnabled(false);
        m_engine->stop();
        m_engine->showOsdMessage("Playback Closed");
    }
    updateEffectiveAlwaysOnTop();
    if (m_controlBar) {
        m_controlBar->setPosition(0.0, 0.0);
        m_controlBar->setBufferedDuration(0.0);
        m_controlBar->setChapters({});
        m_controlBar->setBookmarks({});
    }
    if (m_titleBar) {
        m_titleBar->setTitleText("JonakiPlayer");
    }
}

void MainWindow::copyCurrentSubtitle() {
    if (!m_engine) return;
    std::string sub = m_engine->getCurrentSubtitleText();
    if (sub.empty()) {
        m_engine->showOsdMessage("No active subtitle text");
        return;
    }
    QGuiApplication::clipboard()->setText(QString::fromStdString(sub));
    m_engine->showOsdMessage("Subtitle copied to clipboard");
}

void MainWindow::openPlaybackFinishedDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle("When Playback Finished / Sleep Timer (Ctrl+Alt+A)");
    dlg.setFixedWidth(360);
    auto* form = new QFormLayout(&dlg);

    auto* cmbAction = new QComboBox(&dlg);
    cmbAction->addItems({"Do Nothing", "Close Playback", "Exit JonakiPlayer"});
    cmbAction->setCurrentIndex(std::clamp(m_finishAction, 0, 2));

    auto* chkTimer = new QCheckBox("Enable Sleep Timer countdown", &dlg);
    chkTimer->setChecked(m_sleepTimer && m_sleepTimer->isActive());
    auto* spnMinutes = new QSpinBox(&dlg);
    spnMinutes->setRange(1, 720);
    spnMinutes->setValue(30);
    spnMinutes->setSuffix(" min");

    form->addRow("After Playback Ends:", cmbAction);
    form->addRow("", chkTimer);
    form->addRow("Sleep Timer Duration:", spnMinutes);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);

    if (dlg.exec() == QDialog::Accepted) {
        m_finishAction = cmbAction->currentIndex();
        SettingsManager::instance().setInt("Playback", "FinishAction", m_finishAction);
        if (chkTimer->isChecked()) {
            if (!m_sleepTimer) {
                m_sleepTimer = new QTimer(this);
                m_sleepTimer->setSingleShot(true);
                connect(m_sleepTimer, &QTimer::timeout, this, [this]() {
                    if (m_finishAction == 1) closePlayback();
                    else requestExplicitExit();
                });
            }
            m_sleepTimer->start(spnMinutes->value() * 60 * 1000);
            if (m_engine) {
                m_engine->showOsdMessage(QString("Sleep Timer set: %1 min").arg(spnMinutes->value()).toStdString());
            }
        } else if (m_sleepTimer) {
            m_sleepTimer->stop();
        }
    }
}

void MainWindow::openSkipIntroOutroDialog() {
    auto& sm = SettingsManager::instance();
    QDialog dlg(this);
    dlg.setWindowTitle("Skip Intro / Outro Settings (')");
    dlg.setFixedWidth(360);
    auto* form = new QFormLayout(&dlg);

    auto* chkEn = new QCheckBox("Enable Auto-Skip Intro / Outro", &dlg);
    chkEn->setChecked(sm.getBool("Playback", "SkipEnabled", false));
    auto* spnIntro = new QSpinBox(&dlg);
    spnIntro->setRange(0, 600);
    spnIntro->setSuffix(" sec");
    spnIntro->setValue(sm.getInt("Playback", "SkipIntroSec", 0));
    auto* spnOutro = new QSpinBox(&dlg);
    spnOutro->setRange(0, 600);
    spnOutro->setSuffix(" sec before end");
    spnOutro->setValue(sm.getInt("Playback", "SkipOutroSec", 0));
    auto* chkChap = new QCheckBox("Auto-skip chapters titled Intro / OP / ED / Credits", &dlg);
    chkChap->setChecked(sm.getBool("Playback", "SkipChapters", false));

    form->addRow("", chkEn);
    form->addRow("Skip Opening / Intro:", spnIntro);
    form->addRow("Skip Ending / Outro:", spnOutro);
    form->addRow("", chkChap);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);

    if (dlg.exec() == QDialog::Accepted) {
        sm.setBool("Playback", "SkipEnabled", chkEn->isChecked());
        sm.setInt("Playback", "SkipIntroSec", spnIntro->value());
        sm.setInt("Playback", "SkipOutroSec", spnOutro->value());
        sm.setBool("Playback", "SkipChapters", chkChap->isChecked());
        sm.saveToFile(AppPaths::configFilePath().toStdString());
        if (m_engine) {
            m_engine->showOsdMessage(chkEn->isChecked() ? "Skip Intro/Outro: Active" : "Skip Intro/Outro: Off");
        }
    }
}

void MainWindow::setAudioVisualizationMode(int mode) {
    SettingsManager::instance().setInt("Audio", "VisualizationMode", std::clamp(mode, 0, 3));
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
    if (m_engine) {
        m_engine->setAudioMeteringEnabled(m_audioOnlyMode && mode != 0);
    }
    if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
        idleLogo->setVisualizationMode(mode);
    }
}

void MainWindow::toggleCompactAudioMode() {
    m_compactAudioMode = !m_compactAudioMode;
    if (m_compactAudioMode) {
        if (isFullScreen() || isMaximized()) showNormal();
        m_preCompactSize = size();
        if (const int dockW = dockedPlaylistWidth(); dockW > 0) {
            m_preCompactSize.setWidth(std::max(300, m_preCompactSize.width() - dockW));
        }
        if (m_playlistDrawer && m_playlistDrawer->isVisible()) {
            m_playlistDrawer->setVisible(false);
            if (m_controlBar) m_controlBar->setPlaylistOpen(false);
        }
        QSize targetSize(420, 95);
        if (auto active = ThemeManager::instance().activeModel(); active && active->hasAudioSkin) {
            targetSize = active->audioWindowSize;
            if (m_controlBar && active->audioBarBackground.isValid()) {
                SkinThemeModel audioModel = *active;
                audioModel.palette.bottomBarBackground = active->audioBarBackground;
                m_controlBar->applyTheme(audioModel);
            }
        }
        if (m_videoWidget) m_videoWidget->setVisible(false);
        setMinimumHeight(std::min(93, targetSize.height()));
        resize(targetSize.width(), std::max(93, targetSize.height()));
        if (m_engine) m_engine->showOsdMessage("Compact Audio Mode: On (Alt+M to Restore)");
    } else {
        setMinimumHeight(160);
        if (m_videoWidget) m_videoWidget->setVisible(true);
        if (auto active = ThemeManager::instance().activeModel(); active && m_controlBar) {
            m_controlBar->applyTheme(*active);
        }
        resize(std::max(300, m_preCompactSize.width()), std::max(160, m_preCompactSize.height()));
        if (m_engine) m_engine->showOsdMessage("Compact Audio Mode: Off");
    }
}

void MainWindow::reopenLastItem() {
    QString target = m_currentMediaPath;
    if (target.isEmpty()) {
        QStringList recents = recentFiles();
        if (!recents.isEmpty()) target = recents.first();
    }
    if (!target.isEmpty()) {
        openMediaPath(target);
    } else if (m_engine) {
        m_engine->showOsdMessage("No recent item to reopen");
    }
}

void MainWindow::openCustomWindowSizeDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle("Custom Window Size (0)");
    dlg.setFixedWidth(280);
    auto* form = new QFormLayout(&dlg);
    auto* spnW = new QSpinBox(&dlg);
    spnW->setRange(300, 3840);
    spnW->setValue(width());
    auto* spnH = new QSpinBox(&dlg);
    spnH->setRange(160, 2160);
    spnH->setValue(height());
    form->addRow("Width (px):", spnW);
    form->addRow("Height (px):", spnH);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);

    if (dlg.exec() == QDialog::Accepted) {
        if (isFullScreen() || isMaximized()) showNormal();
        int w = spnW->value();
        int h = spnH->value();
        SettingsManager::instance().setInt("Window", "CustomWidth", w);
        SettingsManager::instance().setInt("Window", "CustomHeight", h);
        if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
            QRect avail = scr->availableGeometry();
            w = std::min(w, avail.width());
            h = std::min(h, avail.height());
            resize(w, h);
            move(avail.left() + (avail.width() - w) / 2, avail.top() + (avail.height() - h) / 2);
        } else {
            resize(w, h);
        }
    }
}

void MainWindow::snapWindowToScale(double scale) {
    if (isFullScreen()) showNormal();
    if (isMaximized()) showNormal();

    int vw = 720;
    int vh = 405;
    if (m_engine) {
        int dw = 0, dh = 0;
        if (m_engine->getVideoDisplayDimensions(dw, dh) && dw > 0 && dh > 0) {
            vw = dw;
            vh = dh;
        }
    }

    int chromeW = dockedPlaylistWidth();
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

QStringList MainWindow::recentFolders() const {
    QStringList folders;
    for (const QString& entry : recentFiles()) {
        if (UrlValidator::isValidMediaUrl(entry)) continue;
        QFileInfo fi(entry);
        QString dir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
        if (!dir.isEmpty() && QFileInfo::exists(dir) && !folders.contains(dir, Qt::CaseInsensitive)) {
            folders.append(dir);
            if (folders.size() >= 10) break;
        }
    }
    return folders;
}

void MainWindow::setTouchMode(bool enabled) {
    SettingsManager::instance().setBool("Skin", "TouchMode", enabled);
    if (m_controlBar) {
        m_controlBar->setTouchMode(enabled);
        if (auto active = ThemeManager::instance().activeModel()) {
            m_controlBar->applyTheme(*active);
        }
    }
    if (m_engine) {
        m_engine->showOsdMessage(enabled ? "Touch Enlarged Toolbar: On" : "Touch Enlarged Toolbar: Off");
    }
}

bool MainWindow::isTouchMode() const {
    return SettingsManager::instance().getBool("Skin", "TouchMode", false);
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
    m_fitToVideoOnLoad = (sizePref.rfind("Fit to Video", 0) == 0);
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

void MainWindow::syncControlBox() {
    if (m_controlBox && m_controlBox->isVisible()) {
        m_controlBox->syncFromEngine();
    }
}

void MainWindow::applyPersistedSettings() {
    auto& sm = SettingsManager::instance();
    bool showTooltips = sm.getBool("General", "ShowTooltips", true);
    if (m_titleBar) m_titleBar->setTooltipsEnabled(showTooltips);
    if (m_controlBar) {
        m_controlBar->setTooltipsEnabled(showTooltips);
        m_controlBar->setSeekStepSeconds(sm.getInt("Playback", "ShortJumpSec", 5));
        m_controlBar->setSeekbarOptions(
            sm.getBool("Seekbar", "ShowThumbnails", true),
            sm.getBool("Seekbar", "ShowChapters", true),
            sm.getBool("Seekbar", "ShowBookmarks", true),
            sm.getBool("Seekbar", "ShowTimeTooltip", true));
    }
    const int hideDelayMs = std::clamp(sm.getInt("OSD", "HideDelayMs", 2500), 500, 10000);
    if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->setInterval(hideDelayMs);
    if (m_cursorIdleTimer) m_cursorIdleTimer->setInterval(hideDelayMs);
    PlatformWindowHelper::setGlobalMediaHotkeys(this, sm.getBool("Keyboard", "GlobalMediaKeys", true));
    const int trayBehavior = std::clamp(sm.getInt("General", "TrayBehavior", 0), 0, 3);
    if (trayBehavior == 3 && QSystemTrayIcon::isSystemTrayAvailable()) {
        ensureTrayIcon();
        m_trayIcon->show();
    } else if (m_trayIcon && isVisible() && trayBehavior == 0) {
        m_trayIcon->hide();
    }
    if (m_playlistDrawer) {
        m_playlistDrawer->setTooltipsEnabled(showTooltips);
        m_playlistDrawer->setAutoHideEnabled(sm.getBool("Playlist", "AutoHide", false));
    }
    if (m_controlBox) m_controlBox->setTooltipsEnabled(showTooltips);

    if (m_engine) {
        m_engine->setDefaultOsdDurationMs(sm.getInt("OSD", "DurationMs", 1500));
        m_engine->setAspectRatio(sm.getString("Video", "AspectRatio", "Default"));
        m_engine->setDeinterlaceMethod(sm.getString("Video", "DeinterlaceMethod", "Auto (Default)"));
        m_engine->setDeinterlacing(sm.getString("Video", "DeinterlaceMode", "off"));
        std::string hwProfile = sm.getString("Video", "HwDec", "auto-safe");
        std::string decPri = sm.getString("Filter", "VideoDecoderPriority", "");
        if (decPri.find("Auto Fallback") == std::string::npos) {
            if (decPri.find("Software") != std::string::npos) {
                hwProfile = "no";
            } else if (decPri.find("Direct3D 11") != std::string::npos) {
                hwProfile = "d3d11va";
            } else if (decPri.find("DXVA2") != std::string::npos) {
                hwProfile = "dxva2";
            } else if (decPri.find("VA-API") != std::string::npos) {
                hwProfile = "vaapi";
            } else if (decPri.find("NVDEC") != std::string::npos) {
                hwProfile = "nvdec";
            }
        }
        m_engine->setHwdecProfile(hwProfile);
        m_engine->setColorRange(sm.getString("Video", "ColorRange", "Auto"));
        m_engine->setOutputColorSpace(sm.getString("Video", "OutputColorSpace", "Auto"));
        m_engine->setVideoScaler(sm.getString("Video", "Scaler", "Auto (Spline36)"));
        m_engine->setHdrToneMapping(
            sm.getString("Video", "ToneMapping", "auto"),
            sm.getInt("Video", "TargetPeak", 0),
            sm.getBool("Video", "IccProfileAuto", false));
        m_engine->setVideoResizeMethod(sm.getString("Video", "ResizeMethod", "Original"));
        std::string audioDecEngine = sm.getString("Filter", "AudioDecoderEngine", "Built-in FFmpeg (Auto)");
        m_engine->setDemuxer(sm.getString("Filter", "Demuxer", "Auto (Built-in libmpv / FFmpeg)"));
        m_engine->setAudioDecoderProfile(audioDecEngine);
        m_engine->setAutoRotate(sm.getBool("General", "AutoRotate", true));
        applyAutoRotateForMedia();
        m_engine->setStereo3DSwapLeftRight(sm.getBool("Video", "Swap3DLeftRight", false));
        m_engine->setAudioBalance(sm.getDouble("Audio", "Balance", 0.0));
        m_engine->setSubtitleSpacing(sm.getInt("Subtitles", "Spacing", 0));
        m_engine->setSubtitleAlignment(sm.getString("Subtitles", "Alignment", "center"));
        applyEffectiveSubBottomMargin();
        const bool keepAudioSync = sm.getBool("Playback", "KeepAudioSync", false);
        const bool keepSubSync = sm.getBool("Playback", "KeepSubSync", false);
        m_engine->setKeepSyncAcrossFiles(keepAudioSync, keepSubSync);
        m_engine->setPreventScreenSaver(sm.getBool("Playback", "PreventScreenSaver", true));
        m_engine->setNetworkCacheKb(sm.getInt("Filter", "NetworkCacheKb", 8192));
        m_engine->setDecoderThreads(sm.getBool("Filter", "MultiThreadDecoding", true) ? 0 : 1);
        m_engine->setNormalizerParams(
            sm.getDouble("Audio", "NormTargetPeak", 0.95),
            sm.getInt("Audio", "NormMaxGain", 10));
        m_engine->setAudioNormalizationMethod(sm.getString("Audio", "NormMethod", "dynaudnorm"));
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
        m_engine->setAudioPitchCorrection(sm.getBool("Audio", "PitchCorrection", true));
        m_engine->setAudioDelay(sm.getDouble("Audio", "AudioDelay", 0.0));
        if (keepSubSync) {
            m_engine->setSubtitleDelay(sm.getDouble("Subtitles", "Delay", 0.0));
        }
        m_engine->setAudioDevice(sm.getString("Audio", "OutputDevice", "auto"));
        m_engine->setSpeakerChannels(
            sm.getString("Audio", "SpeakerChannels", "Stereo (2.0 channels)"),
            sm.getBool("Audio", "ExpandStereo", false));
        const bool spdifSelected = (audioDecEngine.find("S/PDIF") != std::string::npos ||
                                    audioDecEngine.find("Pass-through") != std::string::npos);
        m_engine->setAudioPassthrough(sm.getBool("Audio", "PassThrough", false) || spdifSelected);

        auto resolveShaderList = [this](const std::string& rawKey) {
            std::vector<std::string> full;
            QStringList names;
            QString raw = QString::fromStdString(rawKey);
            const QString dir = resolveShaderDir();
            for (const QString& fn : raw.split(";;", Qt::SkipEmptyParts)) {
                QString p = findShaderFullPath(dir, fn);
                if (!p.isEmpty()) {
                    full.push_back(p.toStdString());
                    names.append(fn);
                }
            }
            return std::make_pair(full, names);
        };
        auto [preVec, preNames] = resolveShaderList(sm.getString("Video", "PreResizeShaders", ""));
        auto [postVec, postNames] = resolveShaderList(sm.getString("Video", "PostResizeShaders", ""));
        if (!preVec.empty() || !postVec.empty()) {
            m_activeShaders = preNames + postNames;
            m_engine->setGlslShaderStacks(preVec, postVec);
        }

        int brightness = sm.getInt("Video", "Brightness", 0);
        int contrast = sm.getInt("Video", "Contrast", 0);
        int satRaw = sm.getInt("Video", "Saturation", 66);
        int saturation = rawSaturationToEngine(satRaw);
        int hue = sm.getInt("Video", "Hue", 0);
        m_engine->setVideoColor(brightness, contrast, saturation, hue);
        m_engine->setCustomExtendCrop(
            sm.getInt("Video", "CropTop", 0),
            sm.getInt("Video", "CropBottom", 0),
            sm.getInt("Video", "CropLeft", 0),
            sm.getInt("Video", "CropRight", 0),
            sm.getBool("Video", "CropExtendMode", false));
        const std::string extPreset = sm.getString("Video", "ExtendCropPreset", "Off");
        if (extPreset != "Custom") {
            m_engine->setExtendCropPreset(extPreset);
        }

        int defVol = std::clamp(sm.getInt("Startup", "DefaultVolume", sm.getInt("Playback", "Volume", 100)), 0, 200);
        if (m_engine->getState() == PlaybackState::Stopped) {
            m_engine->setVolume(defVol);
            if (m_controlBar) m_controlBar->setVolume(defVol);
        }

        m_engine->setSubtitleLanguagePriority(sm.getString("Subtitles", "LanguagePriority", "eng, ben"));
        m_engine->setSubtitleCodepage(sm.getString("Subtitles", "Codepage", "auto"));
        m_engine->setSubtitleAssOverride(sm.getString("Subtitles", "AssOverride", "no"));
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
        m_engine->setSecondarySubtitlePos(sm.getInt("Subtitles", "SecondaryPos", 0));
        m_engine->configureOsdStyle(
            sm.getString("OSD", "FontName", "Segoe UI"),
            sm.getInt("OSD", "FontSize", 20));
    }
    m_finishAction = std::clamp(sm.getInt("Playback", "FinishAction", 0), 0, 2);
    setWindowOpacity(std::clamp(sm.getInt("Window", "Opacity", 100), 25, 100) / 100.0);
    m_onTopMode = std::clamp(sm.getInt("Window", "OnTop", 0), 0, 3);
    updateEffectiveAlwaysOnTop();
    if (auto* idleLogo = static_cast<IdleLogoOverlay*>(m_idleLogoOverlay)) {
        std::string logoType = sm.getString("Logo", "Type", "Jonaki Default");
        idleLogo->setShowEmblem(logoType != "Blank");
        idleLogo->setClassicStyle(logoType == "PotPlayer Classic Skinned");
        idleLogo->setCustomLogoPath(logoType == "Custom Image"
                                        ? QString::fromStdString(sm.getString("Logo", "CustomImagePath", ""))
                                        : QString());
        idleLogo->setShowOnLoad(sm.getBool("Logo", "ShowOnLoad", true));
        idleLogo->setRandomOnLoad(sm.getBool("Logo", "RandomOnLoad", false));
        const QString bgHex = QString::fromStdString(sm.getString("Logo", "CustomBgColor", "")).trimmed();
        idleLogo->setCustomBgColor((!bgHex.isEmpty() && QColor(bgHex).isValid()) ? QColor(bgHex) : QColor());
        idleLogo->setVisualizationMode(sm.getInt("Audio", "VisualizationMode", 0));
    }
    if (m_controlBar) {
        m_controlBar->setTouchMode(sm.getBool("Skin", "TouchMode", false));
    }
    if (m_subtitleManager) {
        m_subtitleManager->setVisibility(sm.getBool("Subtitles", "ShowSubtitles", true));
    }
    if (m_playlistController) {
        int rep = sm.getInt("Playback", "RepeatMode", 0);
        if (rep == 1) m_playlistController->setPlaybackOrder(PlaybackOrder::RepeatOne);
        else if (rep == 2) m_playlistController->setPlaybackOrder(PlaybackOrder::RepeatAll);
        else if (rep == 3) m_playlistController->setPlaybackOrder(PlaybackOrder::Shuffle);
        else m_playlistController->setPlaybackOrder(PlaybackOrder::Sequential);
    }
    // Sync portable INI presence when not locked by portable.flag
    if (!QFileInfo::exists(QCoreApplication::applicationDirPath() + "/portable.flag")) {
        const QString localIni = QCoreApplication::applicationDirPath() + "/JonakiPlayer.ini";
        const bool storeLocal = sm.getBool("General", "StoreIniFile", AppPaths::isPortableMode());
        if (storeLocal) {
            if (QFileInfo(QCoreApplication::applicationDirPath()).isWritable()) {
                sm.saveToFile(localIni.toStdString());
            }
        } else if (QFileInfo::exists(localIni)) {
            QFile::remove(localIni);
        }
    }

    syncControlBox();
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
    } else if (actionName == "Mute" && m_engine) {
        m_engine->setMute(!m_engine->isMute());
        if (m_controlBar) m_controlBar->setMuted(m_engine->isMute());
        m_engine->showOsdMessage(m_engine->isMute() ? "Mute: On" : "Mute: Off");
        syncControlBox();
    } else if (actionName == "Toggle Playlist") {
        togglePlaylist();
    } else if (actionName == "Control Box") {
        openControlBox();
    } else if (actionName == "Boss Key") {
        triggerBossKey();
    } else if (actionName == "Capture Frame" && m_engine) {
        FrameCaptureHelper::captureToFile(m_engine.get(), CaptureMode::Subtitles, this);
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
        updateEffectiveAlwaysOnTop();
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
                const int tb = SettingsManager::instance().getInt("General", "TrayBehavior", 0);
                if ((tb == 1 || tb == 2) && QSystemTrayIcon::isSystemTrayAvailable()) {
                    QTimer::singleShot(0, this, &MainWindow::minimizeToTray);
                }
            } else {
                if (m_pausedByMinimize) {
                    m_pausedByMinimize = false;
                    if (m_engine->getState() == PlaybackState::Paused) {
                        m_engine->play();
                    }
                }
                if (m_bossPaused || m_bossMuted) {
                    restoreFromTray();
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

void MainWindow::updateEffectiveAlwaysOnTop() {
    bool playing = (m_engine && m_engine->getState() == PlaybackState::Playing);
    bool shouldBeOnTop = false;
    if (m_onTopMode == 1) {
        shouldBeOnTop = true;
    } else if (m_onTopMode == 2) {
        shouldBeOnTop = playing;
    } else if (m_onTopMode == 3) {
        shouldBeOnTop = playing && isFullScreen();
    }

    if (shouldBeOnTop != m_alwaysOnTop && !m_desktopMode) {
        m_alwaysOnTop = shouldBeOnTop;
        PlatformWindowHelper::setAlwaysOnTop(this, m_alwaysOnTop);
    } else {
        m_alwaysOnTop = shouldBeOnTop;
    }

    if (m_titleBar) {
        m_titleBar->setPinned(m_onTopMode != 0);
    }
}

void MainWindow::setOnTopMode(int mode) {
    m_onTopMode = std::clamp(mode, 0, 3);
    SettingsManager::instance().setInt("Window", "OnTop", m_onTopMode);
    updateEffectiveAlwaysOnTop();
    if (m_engine) {
        static const char* labels[] = {
            "Stay on Top: Never",
            "Stay on Top: Always",
            "Stay on Top: While Playing",
            "Stay on Top: While Playing in Fullscreen"
        };
        m_engine->showOsdMessage(labels[m_onTopMode]);
    }
}

void MainWindow::toggleAlwaysOnTop() {
    setOnTopMode(m_onTopMode == 0 ? 1 : 0);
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
    syncControlBox();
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
    syncControlBox();
    std::string label = !next.title.empty() ? next.title : (!next.language.empty() ? next.language : ("Track " + std::to_string(next.id)));
    m_engine->showOsdMessage("Subtitle Track: " + label);
}

void MainWindow::cycleSecondarySubtitleTrack() {
    if (!m_engine) return;
    auto tracks = m_engine->getTracks();
    std::vector<TrackInfo> subTracks;
    for (const auto& t : tracks) {
        if (t.type == "sub") subTracks.push_back(t);
    }
    if (subTracks.empty()) {
        m_engine->showOsdMessage("Secondary Subtitle: None available");
        return;
    }
    int curSecId = m_engine->getSecondarySubtitleId();
    int curPos = -1;
    for (int i = 0; i < static_cast<int>(subTracks.size()); ++i) {
        if (subTracks[i].id == curSecId) {
            curPos = i;
            break;
        }
    }
    if (curPos + 1 >= static_cast<int>(subTracks.size())) {
        m_engine->selectSecondarySubtitle(-1);
        m_engine->showOsdMessage("Secondary Subtitle: Off");
        return;
    }
    const auto& next = subTracks[curPos + 1];
    m_engine->selectSecondarySubtitle(next.id);
    syncControlBox();
    std::string label = !next.title.empty() ? next.title : (!next.language.empty() ? next.language : ("Track " + std::to_string(next.id)));
    m_engine->showOsdMessage("Secondary Subtitle: " + label);
}

void MainWindow::showPlaybackInfoOsd() {
    if (!m_engine) return;
    PlaybackTelemetry tel = m_engine->getTelemetry();
    QString title = !m_currentMediaPath.isEmpty()
                        ? QFileInfo(m_currentMediaPath).fileName()
                        : (!windowTitle().isEmpty() ? windowTitle() : QStringLiteral("JonakiPlayer"));
    if (m_playlistController) {
        const PlaylistItem* item = m_playlistController->model()->getItem(m_playlistController->currentIndex());
        if (item && !item->title.empty()) {
            title = QString::fromStdString(item->title);
        }
    }
    std::ostringstream ss;
    ss << "File: " << title.toStdString();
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

void MainWindow::showShortInfoOsd() {
    if (!m_engine) return;
    QString title = !m_currentMediaPath.isEmpty()
                        ? QFileInfo(m_currentMediaPath).fileName()
                        : QStringLiteral("JonakiPlayer");
    if (m_playlistController) {
        const PlaylistItem* item = m_playlistController->model()->getItem(m_playlistController->currentIndex());
        if (item && !item->title.empty()) title = QString::fromStdString(item->title);
    }
    auto fmtSec = [](double sec) {
        int t = std::max(0, static_cast<int>(sec));
        return QString::asprintf("%02d:%02d:%02d", t / 3600, (t % 3600) / 60, t % 60);
    };
    QString line = QString("%1 | %2 / %3 | Vol %4% | %5x")
                       .arg(title)
                       .arg(fmtSec(m_engine->getCurrentTime()))
                       .arg(fmtSec(m_engine->getDuration()))
                       .arg(m_engine->getVolume())
                       .arg(m_engine->getSpeed(), 0, 'f', 1);
    m_engine->showOsdMessage(line.toStdString(), 2000);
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
        if (!isMaximized() && !isFullScreen() && !m_compactAudioMode && !m_playlistDrawer->isAutoHideEnabled()) {
            const int dw = m_playlistDrawer->width();
            if (vis) {
                int nextW = width() + dw;
                if (QScreen* scr = QGuiApplication::screenAt(frameGeometry().center())) {
                    const QRect avail = scr->availableGeometry();
                    nextW = std::min(nextW, avail.width());
                    if (x() + nextW > avail.right() + 1) {
                        move(std::max(avail.left(), avail.right() + 1 - nextW), y());
                    }
                }
                resize(nextW, height());
            } else {
                resize(std::max(723, width() - dw), height());
            }
        }
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!m_explicitExitRequested &&
        SettingsManager::instance().getInt("General", "TrayBehavior", 0) == 2 &&
        QSystemTrayIcon::isSystemTrayAvailable()) {
        event->ignore();
        minimizeToTray();
        return;
    }
    PlatformWindowHelper::setGlobalMediaHotkeys(this, false);
    if (m_playlistController) {
        m_playlistController->saveCurrentResumePosition();
    }
    if (m_playlistDrawer) {
        m_playlistDrawer->saveActiveAlbum();
    }
    auto& sm = SettingsManager::instance();
    sm.setInt("Playback", "FinishAction", m_finishAction);
    if (m_engine) {
        if (sm.getBool("Playback", "KeepAudioSync", false)) {
            sm.setDouble("Audio", "AudioDelay", m_engine->getAudioDelay());
        }
        if (sm.getBool("Playback", "KeepSubSync", false)) {
            sm.setDouble("Subtitles", "Delay", m_engine->getSubtitleDelay());
        }
    }
    if (!isMaximized() && !isFullScreen() && !m_compactAudioMode) {
        int saveW = std::max(300, width() - dockedPlaylistWidth());
        sm.setInt("Window", "Width", saveW);
        sm.setInt("Window", "Height", height());
        sm.setInt("Window", "PosX", x());
        sm.setInt("Window", "PosY", y());
    }
    sm.setInt("Window", "LastWindowState", isMaximized() ? 1 : (isMinimized() ? 2 : 0));
    sm.saveToFile(AppPaths::configFilePath().toStdString());
    if (m_fullscreenIdleTimer) m_fullscreenIdleTimer->stop();
    if (m_singleClickTimer) m_singleClickTimer->stop();
    if (m_cursorIdleTimer) m_cursorIdleTimer->stop();
    if (m_sleepTimer) m_sleepTimer->stop();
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
