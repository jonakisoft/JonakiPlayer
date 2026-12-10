#include "BottomControlBar.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QMouseEvent>
#include <QStyle>
#include <QStyleOptionSlider>

namespace Jonaki {

static QString formatTime(double seconds) {
    if (seconds < 0) seconds = 0;
    int totalSec = static_cast<int>(seconds);
    int h = totalSec / 3600;
    int m = (totalSec % 3600) / 60;
    int s = totalSec % 60;

    if (h > 0) {
        return QString::asprintf("%02d:%02d:%02d", h, m, s);
    }
    return QString::asprintf("%02d:%02d", m, s);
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

void BottomControlBar::setupSeekRow() {
    m_seekRow = new QWidget(this);
    m_seekRow->setFixedHeight(22);

    auto* layout = new QHBoxLayout(m_seekRow);
    layout->setContentsMargins(8, 0, 8, 0);
    layout->setSpacing(6);

    // Timeline seekbar
    m_seekSlider = new QSlider(Qt::Horizontal, m_seekRow);
    m_seekSlider->setRange(0, 1000);
    m_seekSlider->setStyleSheet(
        "QSlider::groove:horizontal { height: 4px; background: #2d2d30; border-radius: 2px; } "
        "QSlider::sub-page:horizontal { background: #f0b414; border-radius: 2px; } "
        "QSlider::handle:horizontal { background: #d0d0d5; border: 1px solid #646468; width: 10px; margin: -3px 0; border-radius: 3px; } "
        "QSlider::handle:horizontal:hover { background: #ffffff; }"
    );
    m_seekSlider->installEventFilter(this);
    connect(m_seekSlider, &QSlider::sliderMoved, this, [this](int pos) {
        m_userSeeking = true;
        emit seekMoved(pos);
    });
    connect(m_seekSlider, &QSlider::sliderReleased, this, [this]() {
        m_userSeeking = false;
        emit seekMoved(m_seekSlider->value());
    });
    layout->addWidget(m_seekSlider, 1);

    // Mute Button (13x10)
    m_btnMute = new SkinButton("🔊", m_seekRow);
    m_btnMute->setCommandMapping("CMD_MUTE", {"ID_AUDIO_MUTE", "CMD_AUDIO_MUTE"});
    m_btnMute->setFixedSize(18, 16);
    m_btnMute->setStyleSheet(
        "QPushButton { background: transparent; color: #a0a0a0; border: none; font-size: 10px; } "
        "QPushButton:hover { color: #ffffff; }"
    );
    connect(m_btnMute, &QPushButton::clicked, this, &BottomControlBar::muteToggled);
    layout->addWidget(m_btnMute);

    // Volume Slider (70x10, 0-100% normal + up to 200% boost)
    m_volumeSlider = new QSlider(Qt::Horizontal, m_seekRow);
    m_volumeSlider->setRange(0, 200);
    m_volumeSlider->setValue(100);
    m_volumeSlider->setFixedWidth(70);
    m_volumeSlider->setStyleSheet(
        "QSlider::groove:horizontal { height: 4px; background: #2d2d30; border-radius: 2px; } "
        "QSlider::sub-page:horizontal { background: #f0b414; border-radius: 2px; } "
        "QSlider::handle:horizontal { background: #c8c8cd; width: 8px; margin: -2px 0; border-radius: 2px; } "
        "QSlider::handle:horizontal:hover { background: #ffffff; }"
    );
    m_volumeSlider->installEventFilter(this);
    connect(m_volumeSlider, &QSlider::sliderMoved, this, &BottomControlBar::volumeMoved);
    layout->addWidget(m_volumeSlider);
}

void BottomControlBar::setupButtonRow() {
    m_buttonRow = new QWidget(this);
    m_buttonRow->setFixedHeight(40);

    auto* layout = new QHBoxLayout(m_buttonRow);
    layout->setContentsMargins(6, 0, 8, 0);
    layout->setSpacing(4);

    auto makeBtn = [](const QString& text, const std::string& cmd, const std::vector<std::string>& aliases = {}, int w = 41, int h = 36) {
        auto* btn = new SkinButton(text);
        btn->setCommandMapping(cmd, aliases);
        btn->setFixedSize(w, h);
        btn->setStyleSheet(
            "QPushButton { background: transparent; color: #d0d0d0; border: none; font-size: 13px; font-weight: bold; border-radius: 3px; } "
            "QPushButton:hover { background: #323236; color: #ffffff; } "
            "QPushButton:pressed { background: #18181a; }"
        );
        return btn;
    };

    m_btnPlay = makeBtn("▶", "CMD_PLAY", {"CMD_MEDIA_PLAY"});
    connect(m_btnPlay, &QPushButton::clicked, this, &BottomControlBar::playClicked);
    layout->addWidget(m_btnPlay);

    m_btnPause = makeBtn("❚❚", "CMD_PAUSE", {"CMD_MEDIA_PAUSE"});
    m_btnPause->setVisible(false);
    connect(m_btnPause, &QPushButton::clicked, this, &BottomControlBar::pauseClicked);
    layout->addWidget(m_btnPause);

    m_btnStop = makeBtn("■", "CMD_STOP", {"CMD_MEDIA_STOP", "CMD_MEDIA_CLOSE"});
    connect(m_btnStop, &QPushButton::clicked, this, &BottomControlBar::stopClicked);
    layout->addWidget(m_btnStop);

    m_btnPrev = makeBtn("⏮", "CMD_PREV", {"ID_PROCESS_PREV", "ID_PLAYBACK_5SEC_BACK"});
    connect(m_btnPrev, &QPushButton::clicked, this, &BottomControlBar::prevClicked);
    layout->addWidget(m_btnPrev);

    m_btnNext = makeBtn("⏭", "CMD_NEXT", {"ID_PROCESS_NEXT", "ID_PLAYBACK_5SEC_FORW"});
    connect(m_btnNext, &QPushButton::clicked, this, &BottomControlBar::nextClicked);
    layout->addWidget(m_btnNext);

    m_btnOpen = makeBtn("📂", "CMD_OPEN", {"ID_BASE_OPEN", "ID_OPEN_FILE"});
    connect(m_btnOpen, &QPushButton::clicked, this, &BottomControlBar::openFileClicked);
    layout->addWidget(m_btnOpen);

    // Time Indicators
    layout->addSpacing(8);
    m_lblCurrentTime = new QLabel("00:00:00", m_buttonRow);
    m_lblCurrentTime->setStyleSheet("color: #dcdcdc; font-family: Tahoma; font-size: 11px;");
    layout->addWidget(m_lblCurrentTime);

    auto* sep = new QLabel("/", m_buttonRow);
    sep->setStyleSheet("color: #707070; font-family: Tahoma; font-size: 11px;");
    layout->addWidget(sep);

    m_lblTotalTime = new QLabel("00:00:00", m_buttonRow);
    m_lblTotalTime->setStyleSheet("color: #909090; font-family: Tahoma; font-size: 11px;");
    layout->addWidget(m_lblTotalTime);

    layout->addStretch(1);

    // Right drawers: Playlist & Control box
    m_btnControlBox = makeBtn("🎛", "CMD_CONTROL_BOX", {"CMD_CONTROL_PANEL", "CMD_PREFERENCES"}, 26, 26);
    connect(m_btnControlBox, &QPushButton::clicked, this, &BottomControlBar::controlBoxClicked);
    layout->addWidget(m_btnControlBox);

    m_btnPlaylist = makeBtn("☰", "CMD_PLAYLIST", {"CMD_PLAYLIST_TAB_SELECT", "CMD_ATTACH_PLAYLIST"}, 26, 26);
    connect(m_btnPlaylist, &QPushButton::clicked, this, &BottomControlBar::playlistClicked);
    layout->addWidget(m_btnPlaylist);
}

void BottomControlBar::setPlaying(bool playing) {
    m_btnPlay->setVisible(!playing);
    m_btnPause->setVisible(playing);
}

void BottomControlBar::setPosition(double currentSec, double totalSec) {
    if (m_lblCurrentTime) m_lblCurrentTime->setText(formatTime(currentSec));
    if (m_lblTotalTime) m_lblTotalTime->setText(formatTime(totalSec));

    if (!m_userSeeking && m_seekSlider && totalSec > 0.0) {
        int pos = static_cast<int>((currentSec / totalSec) * 1000.0);
        m_seekSlider->blockSignals(true);
        m_seekSlider->setValue(pos);
        m_seekSlider->blockSignals(false);
    }
}

void BottomControlBar::setVolume(int vol) {
    if (m_volumeSlider) {
        m_volumeSlider->blockSignals(true);
        m_volumeSlider->setValue(vol);
        m_volumeSlider->blockSignals(false);
    }
}

void BottomControlBar::setMuted(bool muted) {
    if (m_btnMute) {
        m_btnMute->setText(muted ? "🔇" : "🔊");
    }
}

void BottomControlBar::setLoopPoints(double aSec, double bSec, double totalSec) {
    m_loopASec = aSec;
    m_loopBSec = bSec;
    m_totalDurationSec = totalSec;
    update();
}

void BottomControlBar::applyTheme(const SkinThemeModel& model) {
    m_palette = model.palette;

    int totalH = (model.windowChrome.bottomControlHeight > 0) ? model.windowChrome.bottomControlHeight : 62;
    setFixedHeight(totalH);

    // Style Seek Slider
    if (m_seekSlider) {
        QString trackCol = m_palette.seekbarTrack.isValid() ? m_palette.seekbarTrack.name() : "#2d2d30";
        QString progCol = m_palette.seekbarProgress.isValid() ? m_palette.seekbarProgress.name() : "#f0b414";
        QString handleCol = m_palette.seekbarHandle.isValid() ? m_palette.seekbarHandle.name() : "#d0d0d5";
        QString borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor.name() : "#646468";

        m_seekSlider->setStyleSheet(QString(
            "QSlider::groove:horizontal { height: 4px; background: %1; border-radius: 2px; } "
            "QSlider::sub-page:horizontal { background: %2; border-radius: 2px; } "
            "QSlider::handle:horizontal { background: %3; border: 1px solid %4; width: 10px; margin: -3px 0; border-radius: 3px; } "
            "QSlider::handle:horizontal:hover { background: #ffffff; }"
        ).arg(trackCol, progCol, handleCol, borderCol));
    }

    // Style Volume Slider
    if (m_volumeSlider) {
        QString trackCol = m_palette.seekbarTrack.isValid() ? m_palette.seekbarTrack.name() : "#2d2d30";
        QString progCol = m_palette.seekbarProgress.isValid() ? m_palette.seekbarProgress.name() : "#f0b414";
        QString handleCol = m_palette.seekbarHandle.isValid() ? m_palette.seekbarHandle.name() : "#c8c8cd";

        m_volumeSlider->setStyleSheet(QString(
            "QSlider::groove:horizontal { height: 4px; background: %1; border-radius: 2px; } "
            "QSlider::sub-page:horizontal { background: %2; border-radius: 2px; } "
            "QSlider::handle:horizontal { background: %3; width: 8px; margin: -2px 0; border-radius: 2px; } "
            "QSlider::handle:horizontal:hover { background: #ffffff; }"
        ).arg(trackCol, progCol, handleCol));
    }

    // Style Transport Buttons
    QString btnTextCol = m_palette.buttonText.isValid() ? m_palette.buttonText.name() : "#d0d0d0";
    QString btnHoverBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.name() : "#323236";
    QString btnHoverText = m_palette.buttonHoverText.isValid() ? m_palette.buttonHoverText.name() : "#ffffff";
    QString btnPressBg = m_palette.buttonPressedBackground.isValid() ? m_palette.buttonPressedBackground.name() : "#18181a";

    QString btnStyle = QString(
        "QPushButton { background: transparent; color: %1; border: none; font-size: 13px; font-weight: bold; border-radius: 3px; } "
        "QPushButton:hover { background: %2; color: %3; } "
        "QPushButton:pressed { background: %4; }"
    ).arg(btnTextCol, btnHoverBg, btnHoverText, btnPressBg);

    QList<QPushButton*> btns = {m_btnPlay, m_btnPause, m_btnStop, m_btnPrev, m_btnNext, m_btnOpen, m_btnControlBox, m_btnPlaylist};
    for (auto* b : btns) {
        if (b) b->setStyleSheet(btnStyle);
    }

    if (m_btnMute) {
        QString muteCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#a0a0a0";
        m_btnMute->setStyleSheet(QString(
            "QPushButton { background: transparent; color: %1; border: none; font-size: 10px; } "
            "QPushButton:hover { color: #ffffff; }"
        ).arg(muteCol));
    }

    // Apply model sprite frames to all SkinButtons
    QList<SkinButton*> skinBtns = {m_btnPlay, m_btnPause, m_btnStop, m_btnPrev, m_btnNext, m_btnOpen, m_btnControlBox, m_btnPlaylist, m_btnMute};
    for (auto* b : skinBtns) {
        if (b) b->applyTheme(model);
    }

    // Style Time Labels
    if (m_lblCurrentTime) {
        QString curTextCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#dcdcdc";
        m_lblCurrentTime->setStyleSheet(QString("color: %1; font-family: Tahoma; font-size: 11px;").arg(curTextCol));
    }
    if (m_lblTotalTime) {
        QString totTextCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#909090";
        m_lblTotalTime->setStyleSheet(QString("color: %1; font-family: Tahoma; font-size: 11px;").arg(totTextCol));
    }

    update();
}

void BottomControlBar::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter p(this);

    // Draw 22px seek rail row background
    QColor seekRowBg = m_palette.bottomBarBackground.isValid() ? m_palette.bottomBarBackground.lighter(115) : QColor(32, 32, 34);
    QColor borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor : QColor(45, 45, 48);

    p.fillRect(0, 0, width(), 22, seekRowBg);
    p.setPen(borderCol);
    p.drawLine(0, 0, width(), 0);

    // Draw A-B loop timeline markers on the seek rail if active
    if (m_seekSlider && m_totalDurationSec > 0.0) {
        QRect sliderGeo = m_seekSlider->geometry();
        int railLeft = m_seekRow->x() + sliderGeo.x() + 5;
        int railWidth = sliderGeo.width() - 10;
        int railY = m_seekRow->y() + sliderGeo.y();

        if (m_loopASec >= 0.0 && m_loopASec <= m_totalDurationSec) {
            int markerAX = railLeft + static_cast<int>((m_loopASec / m_totalDurationSec) * railWidth);
            p.setPen(QPen(QColor(0, 200, 255), 2)); // Cyan for Point A
            p.drawLine(markerAX, railY + 2, markerAX, railY + 18);
            p.fillRect(markerAX - 2, railY + 1, 5, 4, QColor(0, 200, 255));
        }

        if (m_loopBSec >= 0.0 && m_loopBSec <= m_totalDurationSec) {
            int markerBX = railLeft + static_cast<int>((m_loopBSec / m_totalDurationSec) * railWidth);
            p.setPen(QPen(QColor(255, 80, 80), 2)); // Red/Orange for Point B
            p.drawLine(markerBX, railY + 2, markerBX, railY + 18);
            p.fillRect(markerBX - 2, railY + 15, 5, 4, QColor(255, 80, 80));
        }
    }

    // Draw buttons row background
    QColor btnRowBg = m_palette.bottomBarBackground.isValid() ? m_palette.bottomBarBackground : QColor(24, 24, 26);
    p.fillRect(0, 22, width(), height() - 22, btnRowBg);
    p.setPen(borderCol);
    p.drawLine(0, 22, width(), 22);
}

bool BottomControlBar::eventFilter(QObject* watched, QEvent* event) {
    if ((watched == m_seekSlider || watched == m_volumeSlider) && event->type() == QEvent::MouseButtonPress) {
        auto* mouseEv = static_cast<QMouseEvent*>(event);
        auto* slider = static_cast<QSlider*>(watched);
        if (mouseEv->button() == Qt::LeftButton && slider->width() > 0) {
            QStyleOptionSlider opt;
            opt.initFrom(slider);
            QRect sr = slider->style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, slider);
            QRect gr = slider->style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderGroove, slider);
            int span = std::max(1, gr.width() - sr.width());
            int pos = mouseEv->position().toPoint().x() - gr.x() - sr.width() / 2;
            int val = QStyle::sliderValueFromPosition(slider->minimum(), slider->maximum(), pos, span);
            slider->setValue(val);
            if (slider == m_seekSlider) {
                emit seekMoved(val);
            } else {
                emit volumeMoved(val);
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace Jonaki
