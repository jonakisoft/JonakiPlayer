#pragma once

#include <QWidget>
#include <QSlider>
#include <QLabel>
#include <vector>
#include "SkinThemeModel.h"
#include "SkinButton.h"

namespace Jonaki {

class ThumbnailExtractor;

class BottomControlBar : public QWidget {
    Q_OBJECT

public:
    explicit BottomControlBar(QWidget* parent = nullptr);
    ~BottomControlBar() override;

    void setPlaying(bool playing);
    void setPosition(double currentSec, double totalSec);
    void setVolume(int vol);
    void setMuted(bool muted);
    void setPlaylistOpen(bool open);
    void setLoopPoints(double aSec, double bSec, double totalSec);
    void setChapters(const std::vector<double>& chapterTimesSec);
    void setChapterEntries(const std::vector<std::pair<double, QString>>& chapters);
    void setBookmarks(const std::vector<double>& bookmarkTimesSec);
    void setBufferedDuration(double bufferedSec);
    void setSeekStepSeconds(int seconds);
    void setThumbnailMediaPath(const QString& path);
    void setTooltipsEnabled(bool enabled);
    void setSeekbarOptions(bool showThumbnails, bool showChapters, bool showBookmarks, bool showTimeTooltip);
    void setTouchMode(bool enabled);
    void applyTheme(const SkinThemeModel& model);

    SkinButton* playButton() const { return m_btnPlay; }
    SkinButton* pauseButton() const { return m_btnPause; }
    SkinButton* stopButton() const { return m_btnStop; }
    SkinButton* prevButton() const { return m_btnPrev; }
    SkinButton* nextButton() const { return m_btnNext; }
    SkinButton* openButton() const { return m_btnOpen; }
    SkinButton* playlistButton() const { return m_btnPlaylist; }
    SkinButton* muteButton() const { return m_btnMute; }
    SkinButton* controlBoxButton() const { return m_btnControlBox; }

signals:
    void playClicked();
    void pauseClicked();
    void stopClicked();
    void prevClicked();
    void nextClicked();
    void openFileClicked();
    void playlistClicked();
    void controlBoxClicked();
    void seekMoved(int position);
    void seekStepRequested(int deltaSeconds);
    void volumeMoved(int volume);
    void volumeStepRequested(int deltaPercent);
    void muteToggled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void setupSeekRow();
    void setupButtonRow();
    void updateTimeLabelDisplay(double currentSec, double totalSec);

    QWidget* m_seekRow = nullptr;
    QWidget* m_buttonRow = nullptr;

    QSlider* m_seekSlider = nullptr;
    QSlider* m_volumeSlider = nullptr;
    SkinButton* m_btnMute = nullptr;

    SkinButton* m_btnPlay = nullptr;
    SkinButton* m_btnPause = nullptr;
    SkinButton* m_btnStop = nullptr;
    SkinButton* m_btnPrev = nullptr;
    SkinButton* m_btnNext = nullptr;
    SkinButton* m_btnOpen = nullptr;

    QLabel* m_lblCurrentTime = nullptr;
    QLabel* m_lblTotalTime = nullptr;

    SkinButton* m_btnPlaylist = nullptr;
    SkinButton* m_btnControlBox = nullptr;

    bool m_userSeeking = false;
    bool m_showRemainingTime = false;
    bool m_seekHovered = false;
    bool m_volHovered = false;
    bool m_seekDragging = false;
    bool m_volDragging = false;
    int m_lastEmittedSeekVal = -1;
    int m_seekStepSec = 5;
    bool m_tooltipsEnabled = true;
    bool m_touchMode = false;
    bool m_showSeekThumbnails = true;
    bool m_showSeekChapters = true;
    bool m_showSeekBookmarks = true;
    bool m_showSeekTimeTooltip = true;
    double m_loopASec = -1.0;
    double m_loopBSec = -1.0;
    double m_lastCurrentSec = 0.0;
    double m_totalDurationSec = 0.0;
    double m_bufferedDurationSec = 0.0;
    std::vector<double> m_chapterTimesSec;
    std::vector<std::pair<double, QString>> m_chapterEntries;
    std::vector<double> m_bookmarkTimesSec;

    ThumbnailExtractor* m_thumbExtractor = nullptr;
    QWidget* m_thumbPopup = nullptr;
    QLabel* m_thumbImageLbl = nullptr;
    QLabel* m_thumbTimeLbl = nullptr;
    double m_lastHoverSec = -1.0;

    ThemePalette m_palette;
    SkinThemeModel m_activeModel;
    bool m_hasActiveModel = false;
    SpriteSlice m_seekTrackSlice;
    SpriteSlice m_seekThumbSlice;
    SpriteSlice m_volTrackSlice;
    SpriteSlice m_volThumbSlice;
    QImage m_seekAtlas;
    QImage m_volAtlas;
};

} // namespace Jonaki
