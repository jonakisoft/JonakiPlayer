#include "BottomControlBar.h"
#include "NinePatchRenderer.h"
#include "../video/ThumbnailExtractor.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPixmap>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QToolTip>
#include <QStyle>
#include <algorithm>
#include <cmath>

namespace Jonaki {

static QString formatTime(double seconds) {
    if (seconds < 0) seconds = 0;
    int totalSec = static_cast<int>(seconds);
    int h = totalSec / 3600;
    int m = (totalSec % 3600) / 60;
    int s = totalSec % 60;
    return QString::asprintf("%02d:%02d:%02d", h, m, s);
}

static int sliderValueForX(const QSlider* slider, int xPos) {
    const int margin = 6;
    const int span = std::max(1, slider->width() - margin * 2);
    const double ratio = std::clamp(static_cast<double>(xPos - margin) / static_cast<double>(span), 0.0, 1.0);
    return slider->minimum() + static_cast<int>(std::round(ratio * (slider->maximum() - slider->minimum())));
}

BottomControlBar::BottomControlBar(QWidget* parent)
    : QWidget(parent) {
    setFixedHeight(62); // 22px seek row + 40px buttons row

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    setupSeekRow();
    setupButtonRow();

    mainLayout->addWidget(m_seekRow);
    mainLayout->addWidget(m_buttonRow);
}

BottomControlBar::~BottomControlBar() {
    if (m_thumbPopup) {
        m_thumbPopup->hide();
        delete m_thumbPopup;
        m_thumbPopup = nullptr;
    }
}

void BottomControlBar::hideEvent(QHideEvent* event) {
    m_seekHovered = false;
    if (m_thumbPopup) {
        m_thumbPopup->hide();
    }
    QWidget::hideEvent(event);
}

void BottomControlBar::setupSeekRow() {
    m_seekRow = new QWidget(this);
    m_seekRow->setFixedHeight(22);

    auto* layout = new QHBoxLayout(m_seekRow);
    layout->setContentsMargins(10, 0, 10, 0);
    layout->setSpacing(8);

    // Custom vector-painted timeline seekbar
    m_seekSlider = new QSlider(Qt::Horizontal, m_seekRow);
    m_seekSlider->setRange(0, 1000);
    m_seekSlider->setFixedHeight(18);
    m_seekSlider->setCursor(Qt::PointingHandCursor);
    m_seekSlider->setFocusPolicy(Qt::NoFocus);
    m_seekSlider->setMouseTracking(true);
    m_seekSlider->setAttribute(Qt::WA_Hover, true);
    m_seekSlider->installEventFilter(this);
    layout->addWidget(m_seekSlider, 1);

    // Monochrome Vector Mute Toggle
    m_btnMute = new SkinButton("🔊", m_seekRow);
    m_btnMute->setCommandMapping("CMD_MUTE", {"ID_AUDIO_MUTE", "CMD_AUDIO_MUTE"});
    m_btnMute->setFixedSize(22, 18);
    m_btnMute->setCheckable(true);
    m_btnMute->setFocusPolicy(Qt::NoFocus);
    m_btnMute->setToolTip("Mute / Unmute (M)");
    connect(m_btnMute, &QPushButton::clicked, this, &BottomControlBar::muteToggled);
    layout->addWidget(m_btnMute);

    // Custom vector-painted Volume Slider (0-200%)
    m_volumeSlider = new QSlider(Qt::Horizontal, m_seekRow);
    m_volumeSlider->setRange(0, 200);
    m_volumeSlider->setValue(100);
    m_volumeSlider->setFixedSize(74, 18);
    m_volumeSlider->setCursor(Qt::PointingHandCursor);
    m_volumeSlider->setFocusPolicy(Qt::NoFocus);
    m_volumeSlider->setAttribute(Qt::WA_Hover, true);
    m_volumeSlider->setToolTip("Volume (0-200%)");
    m_volumeSlider->installEventFilter(this);
    layout->addWidget(m_volumeSlider);
}

void BottomControlBar::setupButtonRow() {
    m_buttonRow = new QWidget(this);
    m_buttonRow->setFixedHeight(40);
    m_buttonRow->installEventFilter(this);

    auto* layout = new QHBoxLayout(m_buttonRow);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto makeBtn = [](const QString& text, const std::string& cmd, const std::vector<std::string>& aliases, const QString& tip, int w = 41, int h = 40) {
        auto* btn = new SkinButton(text);
        btn->setCommandMapping(cmd, aliases);
        btn->setFixedSize(w, h);
        btn->setSharpHoverRect(true);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setToolTip(tip);
        btn->setCursor(Qt::PointingHandCursor);
        return btn;
    };

    m_btnPlay = makeBtn("▶", "CMD_PLAY", {"CMD_MEDIA_PLAY"}, "Play (Space)");
    connect(m_btnPlay, &QPushButton::clicked, this, &BottomControlBar::playClicked);
    layout->addWidget(m_btnPlay);

    m_btnPause = makeBtn("❚❚", "CMD_PAUSE", {"CMD_MEDIA_PAUSE"}, "Pause (Space)");
    m_btnPause->setVisible(false);
    connect(m_btnPause, &QPushButton::clicked, this, &BottomControlBar::pauseClicked);
    layout->addWidget(m_btnPause);

    m_btnStop = makeBtn("■", "CMD_STOP", {"CMD_MEDIA_STOP", "CMD_MEDIA_CLOSE"}, "Stop (Ctrl+Space)");
    connect(m_btnStop, &QPushButton::clicked, this, &BottomControlBar::stopClicked);
    layout->addWidget(m_btnStop);

    m_btnPrev = makeBtn("⏮", "CMD_PREV", {"ID_PROCESS_PREV", "ID_PLAYBACK_5SEC_BACK"}, "Previous Track (PgUp)");
    connect(m_btnPrev, &QPushButton::clicked, this, &BottomControlBar::prevClicked);
    layout->addWidget(m_btnPrev);

    m_btnNext = makeBtn("⏭", "CMD_NEXT", {"ID_PROCESS_NEXT", "ID_PLAYBACK_5SEC_FORW"}, "Next Track (PgDn)");
    connect(m_btnNext, &QPushButton::clicked, this, &BottomControlBar::nextClicked);
    layout->addWidget(m_btnNext);

    m_btnOpen = makeBtn("⏏", "CMD_OPEN", {"ID_BASE_OPEN", "ID_OPEN_FILE"}, "Open File(s) (Ctrl+O)");
    connect(m_btnOpen, &QPushButton::clicked, this, &BottomControlBar::openFileClicked);
    layout->addWidget(m_btnOpen);

    // Time Indicators (click current time to toggle elapsed vs remaining, PotPlayer-style)
    layout->addSpacing(12);
    m_lblCurrentTime = new QLabel("00:00:00", m_buttonRow);
    m_lblCurrentTime->setCursor(Qt::PointingHandCursor);
    m_lblCurrentTime->setToolTip("Click to toggle Remaining / Elapsed Time");
    m_lblCurrentTime->setStyleSheet("color: #e2e2e6; font-family: 'Segoe UI', sans-serif; font-size: 9pt; background: transparent;");
    m_lblCurrentTime->installEventFilter(this);
    layout->addWidget(m_lblCurrentTime);

    auto* sep = new QLabel("/", m_buttonRow);
    sep->setStyleSheet("color: #6c6c72; font-family: 'Segoe UI', sans-serif; font-size: 9pt; padding: 0 3px; background: transparent;");
    layout->addWidget(sep);

    m_lblTotalTime = new QLabel("00:00:00", m_buttonRow);
    m_lblTotalTime->setStyleSheet("color: #8c8c92; font-family: 'Segoe UI', sans-serif; font-size: 9pt; background: transparent;");
    layout->addWidget(m_lblTotalTime);

    layout->addStretch(1);

    // Right drawers: Control Box (Gear) & Playlist (Hamburger)
    m_btnControlBox = makeBtn("⚙", "CMD_CONTROL_BOX", {"CMD_CONTROL_PANEL", "CMD_PREFERENCES"}, "Control Box (F7)", 40, 40);
    connect(m_btnControlBox, &QPushButton::clicked, this, &BottomControlBar::controlBoxClicked);
    layout->addWidget(m_btnControlBox);

    m_btnPlaylist = makeBtn("☰", "CMD_PLAYLIST", {"CMD_PLAYLIST_TAB_SELECT", "CMD_ATTACH_PLAYLIST"}, "Playlist Drawer (F8)", 40, 40);
    m_btnPlaylist->setCheckable(true);
    connect(m_btnPlaylist, &QPushButton::clicked, this, &BottomControlBar::playlistClicked);
    layout->addWidget(m_btnPlaylist);

    const QList<QWidget*> tipWidgets = {m_btnMute, m_btnPlay, m_btnPause, m_btnStop, m_btnPrev, m_btnNext, m_btnOpen, m_lblCurrentTime, m_btnControlBox, m_btnPlaylist};
    for (QWidget* w : tipWidgets) {
        if (w) w->installEventFilter(this);
    }

    m_thumbExtractor = new ThumbnailExtractor(this);
    m_thumbPopup = new QWidget(nullptr, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    m_thumbPopup->setAttribute(Qt::WA_ShowWithoutActivating, true);
    m_thumbPopup->setStyleSheet("background: #141418; border: 1px solid #3a3a44; border-radius: 3px;");
    auto* popLay = new QVBoxLayout(m_thumbPopup);
    popLay->setContentsMargins(3, 3, 3, 3);
    popLay->setSpacing(2);
    m_thumbImageLbl = new QLabel(m_thumbPopup);
    m_thumbImageLbl->setAlignment(Qt::AlignCenter);
    m_thumbImageLbl->setVisible(false);
    m_thumbTimeLbl = new QLabel("00:00:00", m_thumbPopup);
    m_thumbTimeLbl->setAlignment(Qt::AlignCenter);
    m_thumbTimeLbl->setStyleSheet("color: #ececf2; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; padding: 1px 4px; border: none;");
    popLay->addWidget(m_thumbImageLbl);
    popLay->addWidget(m_thumbTimeLbl);

    connect(m_thumbExtractor, &ThumbnailExtractor::thumbnailReady, this, [this](double sec, const QImage& img) {
        if (!m_seekHovered || !m_thumbPopup || !m_thumbImageLbl || img.isNull()) return;
        if (std::abs(sec - m_lastHoverSec) > 3.0) return;
        m_thumbImageLbl->setPixmap(QPixmap::fromImage(img));
        m_thumbImageLbl->setFixedSize(img.size());
        m_thumbImageLbl->setVisible(true);
        m_thumbPopup->adjustSize();
    });
}

void BottomControlBar::setTooltipsEnabled(bool enabled) {
    m_tooltipsEnabled = enabled;
    if (!enabled) QToolTip::hideText();
}

void BottomControlBar::setSeekbarOptions(bool showThumbnails, bool showChapters, bool showBookmarks, bool showTimeTooltip) {
    m_showSeekThumbnails = showThumbnails;
    m_showSeekChapters = showChapters;
    m_showSeekBookmarks = showBookmarks;
    m_showSeekTimeTooltip = showTimeTooltip;
    if (m_thumbImageLbl && !showThumbnails) {
        m_thumbImageLbl->clear();
        m_thumbImageLbl->setVisible(false);
    }
    if (m_thumbPopup && !showTimeTooltip && !showThumbnails) {
        m_thumbPopup->hide();
    }
    if (m_seekSlider) m_seekSlider->update();
}

void BottomControlBar::setPlaying(bool playing) {
    m_btnPlay->setVisible(!playing);
    m_btnPause->setVisible(playing);
}

void BottomControlBar::updateTimeLabelDisplay(double currentSec, double totalSec) {
    m_lastCurrentSec = currentSec;
    if (!m_lblCurrentTime) return;
    if (m_showRemainingTime && totalSec > 0.0) {
        double rem = std::max(0.0, totalSec - currentSec);
        m_lblCurrentTime->setText("-" + formatTime(rem));
    } else {
        m_lblCurrentTime->setText(formatTime(currentSec));
    }
}

void BottomControlBar::setPosition(double currentSec, double totalSec) {
    m_totalDurationSec = totalSec;
    updateTimeLabelDisplay(currentSec, totalSec);
    if (m_lblTotalTime) m_lblTotalTime->setText(formatTime(totalSec));

    if (!m_userSeeking && m_seekSlider && totalSec > 0.0) {
        int pos = std::clamp(static_cast<int>(std::round((currentSec / totalSec) * m_seekSlider->maximum())),
                             m_seekSlider->minimum(), m_seekSlider->maximum());
        m_seekSlider->blockSignals(true);
        m_seekSlider->setValue(pos);
        m_seekSlider->blockSignals(false);
        m_seekSlider->update();
    }
}

void BottomControlBar::setVolume(int vol) {
    if (m_volumeSlider) {
        m_volumeSlider->blockSignals(true);
        m_volumeSlider->setValue(vol);
        m_volumeSlider->blockSignals(false);
        m_volumeSlider->update();
    }
}

void BottomControlBar::setMuted(bool muted) {
    if (m_btnMute) {
        m_btnMute->setChecked(muted);
        m_btnMute->update();
    }
}

void BottomControlBar::setPlaylistOpen(bool open) {
    if (m_btnPlaylist) {
        m_btnPlaylist->setChecked(open);
        m_btnPlaylist->update();
    }
}

void BottomControlBar::setLoopPoints(double aSec, double bSec, double totalSec) {
    m_loopASec = aSec;
    m_loopBSec = bSec;
    m_totalDurationSec = totalSec;
    update();
    if (m_seekSlider) m_seekSlider->update();
}

void BottomControlBar::setChapters(const std::vector<double>& chapterTimesSec) {
    m_chapterTimesSec = chapterTimesSec;
    m_chapterEntries.clear();
    update();
    if (m_seekSlider) m_seekSlider->update();
}

void BottomControlBar::setChapterEntries(const std::vector<std::pair<double, QString>>& chapters) {
    m_chapterEntries = chapters;
    m_chapterTimesSec.clear();
    m_chapterTimesSec.reserve(chapters.size());
    for (const auto& ch : chapters) {
        m_chapterTimesSec.push_back(ch.first);
    }
    update();
    if (m_seekSlider) m_seekSlider->update();
}

void BottomControlBar::setBookmarks(const std::vector<double>& bookmarkTimesSec) {
    m_bookmarkTimesSec = bookmarkTimesSec;
    if (m_seekSlider) m_seekSlider->update();
}

void BottomControlBar::setBufferedDuration(double bufferedSec) {
    m_bufferedDurationSec = std::max(0.0, bufferedSec);
    if (m_seekSlider) m_seekSlider->update();
}

void BottomControlBar::setSeekStepSeconds(int seconds) {
    m_seekStepSec = std::max(1, seconds);
}

void BottomControlBar::setThumbnailMediaPath(const QString& path) {
    if (m_thumbExtractor) {
        m_thumbExtractor->setMediaPath(path);
    }
    if (m_thumbImageLbl) {
        m_thumbImageLbl->clear();
        m_thumbImageLbl->setVisible(false);
    }
}

void BottomControlBar::setTouchMode(bool enabled) {
    if (m_touchMode == enabled) return;
    m_touchMode = enabled;
    if (m_hasActiveModel) {
        applyTheme(m_activeModel);
    } else {
        SkinThemeModel fallback;
        fallback.palette = m_palette;
        applyTheme(fallback);
    }
}

void BottomControlBar::applyTheme(const SkinThemeModel& model) {
    m_activeModel = model;
    m_hasActiveModel = true;
    m_palette = model.palette;

    const bool touch = m_touchMode;
    const int baseBtnH = touch ? std::max(54, model.hasTouchSkin ? model.touchBarHeight : 54) : 40;
    const int baseBtnW = touch ? 54 : 41;
    const int auxBtnW = touch ? 54 : 40;
    const int totalH = touch ? (22 + baseBtnH) : ((model.windowChrome.bottomControlHeight > 0) ? model.windowChrome.bottomControlHeight : 62);
    if (m_buttonRow) m_buttonRow->setFixedHeight(baseBtnH);
    setFixedHeight(totalH);

    for (auto* b : {m_btnPlay, m_btnPause, m_btnStop, m_btnPrev, m_btnNext, m_btnOpen}) {
        if (b) b->setFixedSize(baseBtnW, baseBtnH);
    }
    for (auto* b : {m_btnControlBox, m_btnPlaylist}) {
        if (b) b->setFixedSize(auxBtnW, baseBtnH);
    }
    if (m_btnMute) m_btnMute->setFixedSize(touch ? 28 : 22, touch ? 20 : 18);
    if (m_volumeSlider) m_volumeSlider->setFixedSize(touch ? 90 : 74, touch ? 20 : 18);

    // Apply model sprite frames & palette to all SkinButtons
    QList<SkinButton*> skinBtns = {m_btnPlay, m_btnPause, m_btnStop, m_btnPrev, m_btnNext, m_btnOpen, m_btnControlBox, m_btnPlaylist, m_btnMute};
    for (auto* b : skinBtns) {
        if (b) b->applyTheme(model);
    }

    // Style Time Labels
    if (m_lblCurrentTime) {
        QString curTextCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#e2e2e6";
        m_lblCurrentTime->setStyleSheet(QString("color: %1; font-family: 'Segoe UI', sans-serif; font-size: 9pt; background: transparent;").arg(curTextCol));
    }
    if (m_lblTotalTime) {
        QString totTextCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#8c8c92";
        m_lblTotalTime->setStyleSheet(QString("color: %1; font-family: 'Segoe UI', sans-serif; font-size: 9pt; background: transparent;").arg(totTextCol));
    }

    m_seekTrackSlice = SpriteSlice();
    m_seekThumbSlice = SpriteSlice();
    m_volTrackSlice = SpriteSlice();
    m_volThumbSlice = SpriteSlice();
    m_seekAtlas = QImage();
    m_volAtlas = QImage();

    auto bindSlider = [&model](const char* cmd1, const char* cmd2, SpriteSlice& bgOut, SpriteSlice& thumbOut, QImage& atlasOut) {
        const auto* ctrl = model.findControlByCommand(cmd1);
        if (!ctrl && cmd2) ctrl = model.findControlByCommand(cmd2);
        if (!ctrl) return;
        std::string asset = ctrl->backgroundSlice.isValid() ? ctrl->backgroundSlice.assetId : ctrl->thumbSlice.assetId;
        if (const QImage* atlas = model.getAtlas(asset)) {
            bgOut = ctrl->backgroundSlice;
            thumbOut = ctrl->thumbSlice;
            atlasOut = *atlas;
        }
    };
    bindSlider("ID_PLAY_TIME_SLIDER", "CMD_TIMEBAR_CTRL", m_seekTrackSlice, m_seekThumbSlice, m_seekAtlas);
    bindSlider("ID_AUDIO_VOLUME_SLIDER", "CMD_VOLUME_CTRL", m_volTrackSlice, m_volThumbSlice, m_volAtlas);

    if (m_seekSlider) m_seekSlider->update();
    if (m_volumeSlider) m_volumeSlider->update();
    update();
}

void BottomControlBar::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter p(this);

    QColor btnRowBg = m_palette.bottomBarBackground.isValid() ? m_palette.bottomBarBackground : QColor(24, 24, 28);
    QColor seekRowBg = btnRowBg.lightness() > 140 ? btnRowBg.darker(104) : btnRowBg.lighter(118);
    QColor borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor : QColor(42, 42, 48);

    p.fillRect(0, 0, width(), 22, seekRowBg);
    p.fillRect(0, 22, width(), height() - 22, btnRowBg);

    p.setPen(borderCol);
    p.drawLine(0, 0, width(), 0);
    p.drawLine(0, 22, width(), 22);

    // PotPlayer signature 1px vertical button cell dividers across the bottom button strip
    if (m_buttonRow && m_buttonRow->isVisible()) {
        const int y0 = m_buttonRow->y();
        const int y1 = height() - 1;
        QColor divCol = borderCol.lighter(108);
        p.setPen(divCol);

        auto drawRightSep = [&](const QWidget* w) {
            if (w && w->isVisible()) {
                int x = w->x() + w->width() - 1;
                p.drawLine(x, y0 + 1, x, y1);
            }
        };
        auto drawLeftSep = [&](const QWidget* w) {
            if (w && w->isVisible()) {
                int x = w->x();
                p.drawLine(x, y0 + 1, x, y1);
            }
        };

        drawRightSep(m_btnPlay);
        drawRightSep(m_btnPause);
        drawRightSep(m_btnStop);
        drawRightSep(m_btnPrev);
        drawRightSep(m_btnNext);
        drawRightSep(m_btnOpen);
        drawLeftSep(m_btnControlBox);
        drawLeftSep(m_btnPlaylist);
    }
}

bool BottomControlBar::eventFilter(QObject* watched, QEvent* event) {
    if (!m_tooltipsEnabled && event->type() == QEvent::ToolTip) {
        return true;
    }
    if (watched == m_lblCurrentTime && event->type() == QEvent::MouseButtonPress) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton) {
            m_showRemainingTime = !m_showRemainingTime;
            setPosition(m_lastCurrentSec, m_totalDurationSec);
            return true;
        }
    }

    if (watched == m_buttonRow && event->type() == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(event);
        int dy = we->angleDelta().y();
        if (dy != 0) {
            emit volumeStepRequested(dy > 0 ? 5 : -5);
            return true;
        }
    }

    if (watched == m_seekSlider || watched == m_volumeSlider) {
        auto* slider = static_cast<QSlider*>(watched);
        const bool isSeek = (slider == m_seekSlider);

        if (event->type() == QEvent::Enter) {
            if (isSeek) m_seekHovered = true;
            else m_volHovered = true;
            slider->update();
        } else if (event->type() == QEvent::Leave) {
            if (isSeek) {
                m_seekHovered = false;
                QToolTip::hideText();
                if (m_thumbPopup) m_thumbPopup->hide();
            } else {
                m_volHovered = false;
            }
            slider->update();
        } else if (event->type() == QEvent::Wheel) {
            auto* we = static_cast<QWheelEvent*>(event);
            int dy = we->angleDelta().y();
            if (dy != 0) {
                if (isSeek) {
                    emit seekStepRequested(dy > 0 ? m_seekStepSec : -m_seekStepSec);
                } else {
                    emit volumeStepRequested(dy > 0 ? 5 : -5);
                }
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                int val = sliderValueForX(slider, me->position().toPoint().x());
                slider->setValue(val);
                if (isSeek) {
                    m_seekDragging = true;
                    m_userSeeking = true;
                    m_lastEmittedSeekVal = val;
                    if (m_totalDurationSec > 0.0) {
                        double previewSec = (static_cast<double>(val) / std::max(1, slider->maximum())) * m_totalDurationSec;
                        updateTimeLabelDisplay(previewSec, m_totalDurationSec);
                    }
                    emit seekMoved(val);
                } else {
                    m_volDragging = true;
                    emit volumeMoved(val);
                }
                slider->update();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            int val = sliderValueForX(slider, me->position().toPoint().x());
            if (isSeek && m_totalDurationSec > 0.0) {
                double hoverSec = (static_cast<double>(val) / std::max(1, slider->maximum())) * m_totalDurationSec;
                m_lastHoverSec = hoverSec;
                QString hoverText = formatTime(hoverSec);
                if (!m_chapterEntries.empty()) {
                    QString activeChap;
                    for (const auto& ch : m_chapterEntries) {
                        if (ch.first <= hoverSec + 0.5) activeChap = ch.second;
                        else break;
                    }
                    if (!activeChap.isEmpty()) {
                        hoverText += " - " + activeChap;
                    }
                }
                if (m_showSeekThumbnails && m_thumbPopup && m_thumbTimeLbl) {
                    m_thumbTimeLbl->setText(hoverText);
                    m_thumbTimeLbl->setVisible(m_showSeekTimeTooltip);
                    if (m_thumbExtractor) {
                        m_thumbExtractor->requestThumbnail(hoverSec, QSize(160, 90));
                    }
                    m_thumbPopup->adjustSize();
                    QPoint gp = me->globalPosition().toPoint();
                    int px = gp.x() - m_thumbPopup->width() / 2;
                    int py = slider->mapToGlobal(QPoint(0, 0)).y() - m_thumbPopup->height() - 6;
                    m_thumbPopup->move(px, std::max(0, py));
                    m_thumbPopup->show();
                } else {
                    if (m_thumbPopup) m_thumbPopup->hide();
                    if (m_showSeekTimeTooltip) {
                        QToolTip::showText(me->globalPosition().toPoint() + QPoint(-22, -32),
                                           hoverText, slider);
                    }
                }
            }
            if ((isSeek && m_seekDragging) || (!isSeek && m_volDragging)) {
                slider->setValue(val);
                if (isSeek) {
                    if (val != m_lastEmittedSeekVal) {
                        m_lastEmittedSeekVal = val;
                        if (m_totalDurationSec > 0.0) {
                            double previewSec = (static_cast<double>(val) / std::max(1, slider->maximum())) * m_totalDurationSec;
                            updateTimeLabelDisplay(previewSec, m_totalDurationSec);
                        }
                        emit seekMoved(val);
                    }
                } else {
                    emit volumeMoved(val);
                }
                slider->update();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                if (isSeek && m_seekDragging) {
                    int val = sliderValueForX(slider, me->position().toPoint().x());
                    slider->setValue(val);
                    m_seekDragging = false;
                    m_userSeeking = false;
                    if (val != m_lastEmittedSeekVal) {
                        m_lastEmittedSeekVal = val;
                        emit seekMoved(val);
                    }
                    slider->update();
                    return true;
                }
                if (!isSeek && m_volDragging) {
                    m_volDragging = false;
                    slider->update();
                    return true;
                }
            }
        } else if (event->type() == QEvent::Paint) {
            QPainter p(slider);
            p.setRenderHint(QPainter::Antialiasing, true);

            const bool hovered = isSeek ? (m_seekHovered || m_seekDragging) : (m_volHovered || m_volDragging);
            const qreal margin = 6.0;
            const qreal span = std::max(1.0, slider->width() - margin * 2.0);
            const qreal cy = slider->height() * 0.5;
            const qreal trackH = hovered ? 4.0 : 3.0;
            const qreal rangeSpan = std::max(1, slider->maximum() - slider->minimum());
            const qreal frac = std::clamp(static_cast<double>(slider->value() - slider->minimum()) / rangeSpan, 0.0, 1.0);
            const qreal knobX = margin + frac * span;

            QColor trackCol = m_palette.seekbarTrack.isValid() ? m_palette.seekbarTrack : QColor(48, 48, 54);
            QColor progCol = m_palette.seekbarProgress.isValid() ? m_palette.seekbarProgress : QColor(240, 180, 20);
            QColor handleCol = m_palette.seekbarHandle.isValid() ? m_palette.seekbarHandle : QColor(240, 240, 244);

            const SpriteSlice& trackSlice = isSeek ? m_seekTrackSlice : m_volTrackSlice;
            const SpriteSlice& thumbSlice = isSeek ? m_seekThumbSlice : m_volThumbSlice;
            const QImage& sliderAtlas = isSeek ? m_seekAtlas : m_volAtlas;

            if (trackSlice.isValid() && !sliderAtlas.isNull()) {
                QImage trackImg = NinePatchRenderer::renderToImage(sliderAtlas, trackSlice, QSize(static_cast<int>(span), static_cast<int>(trackH + 4)));
                if (!trackImg.isNull()) {
                    p.drawImage(QPointF(margin, cy - trackImg.height() * 0.5), trackImg);
                }
            } else {
                // Track background
                p.setPen(Qt::NoPen);
                p.setBrush(trackCol);
                p.drawRoundedRect(QRectF(margin, cy - trackH * 0.5, span, trackH), trackH * 0.5, trackH * 0.5);
            }

            // Buffered range indicator (ahead of current position)
            p.setPen(Qt::NoPen);
            if (isSeek && m_totalDurationSec > 0.0 && m_bufferedDurationSec > 0.0) {
                double bufEnd = std::clamp((m_lastCurrentSec + m_bufferedDurationSec) / m_totalDurationSec, 0.0, 1.0);
                if (bufEnd > frac) {
                    QColor bufCol = trackCol.lighter(155);
                    p.setBrush(bufCol);
                    p.drawRoundedRect(QRectF(knobX, cy - trackH * 0.5, (margin + bufEnd * span) - knobX, trackH),
                                      trackH * 0.5, trackH * 0.5);
                }
            }

            // Progress fill
            if (frac > 0.0) {
                p.setBrush(progCol);
                p.drawRoundedRect(QRectF(margin, cy - trackH * 0.5, knobX - margin, trackH), trackH * 0.5, trackH * 0.5);
            }

            // Chapter markers, .pbf bookmark ticks & A-B repeat ticks on seekbar
            if (isSeek && m_totalDurationSec > 0.0) {
                if (m_showSeekChapters && !m_chapterTimesSec.empty()) {
                    p.setBrush(QColor(210, 210, 224, 195));
                    for (double chSec : m_chapterTimesSec) {
                        if (chSec > 0.0 && chSec < m_totalDurationSec) {
                            qreal cx = margin + (chSec / m_totalDurationSec) * span;
                            p.drawRect(QRectF(cx - 0.8, cy - 4.0, 1.6, 8.0));
                        }
                    }
                }
                if (m_showSeekBookmarks && !m_bookmarkTimesSec.empty()) {
                    p.setBrush(QColor(95, 225, 255, 230));
                    for (double bmSec : m_bookmarkTimesSec) {
                        if (bmSec >= 0.0 && bmSec <= m_totalDurationSec) {
                            qreal bx = margin + (bmSec / m_totalDurationSec) * span;
                            QPolygonF dia;
                            dia << QPointF(bx, cy - 5.5) << QPointF(bx + 3.0, cy - 2.0)
                                << QPointF(bx, cy + 1.5) << QPointF(bx - 3.0, cy - 2.0);
                            p.drawPolygon(dia);
                        }
                    }
                }
                if (m_loopASec >= 0.0 && m_loopASec <= m_totalDurationSec) {
                    qreal ax = margin + (m_loopASec / m_totalDurationSec) * span;
                    p.setBrush(QColor(0, 210, 255));
                    p.drawRoundedRect(QRectF(ax - 1.2, cy - 5.0, 2.4, 10.0), 1.0, 1.0);
                }
                if (m_loopBSec >= 0.0 && m_loopBSec <= m_totalDurationSec) {
                    qreal bx = margin + (m_loopBSec / m_totalDurationSec) * span;
                    p.setBrush(QColor(255, 85, 85));
                    p.drawRoundedRect(QRectF(bx - 1.2, cy - 5.0, 2.4, 10.0), 1.0, 1.0);
                }
            }

            if (thumbSlice.isValid() && !sliderAtlas.isNull()) {
                QImage thumbImg = NinePatchRenderer::renderToImage(sliderAtlas, thumbSlice, thumbSlice.sourceRect.size());
                if (!thumbImg.isNull()) {
                    p.drawImage(QPointF(knobX - thumbImg.width() * 0.5, cy - thumbImg.height() * 0.5), thumbImg);
                    return true;
                }
            }

            // Crisp circular thumb knob
            const qreal r = hovered ? 5.2 : 4.2;
            p.setPen(QPen(QColor(0, 0, 0, 110), 1.0));
            p.setBrush(handleCol);
            p.drawEllipse(QPointF(knobX, cy), r, r);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace Jonaki
