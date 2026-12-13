#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include "SkinThemeModel.h"

namespace Jonaki {

class IPlaybackEngine;
class PlaylistController;
class SubtitleManager;
class BottomControlBar;

/**
 * @brief Non-modal PotPlayer-style floating Control Box (toggled via F7 / Gear icon).
 *
 * Provides instant real-time access to Video Color & Zoom/Rotation, Audio EQ/Sync/Volume,
 * Subtitle sync/styling, and Playback speed/A-B loop without opening the modal Preferences tree.
 */
class ControlBoxDialog : public QDialog {
    Q_OBJECT

public:
    explicit ControlBoxDialog(IPlaybackEngine* engine,
                              PlaylistController* playlist = nullptr,
                              SubtitleManager* subtitles = nullptr,
                              BottomControlBar* controlBar = nullptr,
                              QWidget* parent = nullptr);

    void syncFromEngine();
    void applyTheme(const SkinThemeModel& model);
    QTabWidget* tabWidget() const { return m_tabs; }

private:
    void setupUi();
    QWidget* createVideoTab();
    QWidget* createAudioTab();
    QWidget* createSubtitleTab();
    QWidget* createPlaybackTab();

    IPlaybackEngine* m_engine = nullptr;
    PlaylistController* m_playlist = nullptr;
    SubtitleManager* m_subtitles = nullptr;
    BottomControlBar* m_controlBar = nullptr;

    QTabWidget* m_tabs = nullptr;

    // Video controls
    QSlider* m_sldBrightness = nullptr;
    QSlider* m_sldContrast = nullptr;
    QSlider* m_sldSaturation = nullptr;
    QSlider* m_sldHue = nullptr;
    QSlider* m_sldZoom = nullptr;
    QLabel* m_lblBrightnessVal = nullptr;
    QLabel* m_lblContrastVal = nullptr;
    QLabel* m_lblSaturationVal = nullptr;
    QLabel* m_lblHueVal = nullptr;
    QLabel* m_lblZoomVal = nullptr;
    QComboBox* m_cmbAspect = nullptr;
    QComboBox* m_cmbDeint = nullptr;
    QComboBox* m_cmbRotate = nullptr;

    // Audio controls
    QSlider* m_sldVolume = nullptr;
    QLabel* m_lblVolumeVal = nullptr;
    QCheckBox* m_chkMute = nullptr;
    QCheckBox* m_chkEq = nullptr;
    QCheckBox* m_chkNorm = nullptr;
    QComboBox* m_cmbEqPreset = nullptr;
    QLabel* m_lblAudioSync = nullptr;

    // Subtitle controls
    QCheckBox* m_chkSubShow = nullptr;
    QLabel* m_lblSubDelay = nullptr;
    QSlider* m_sldSubSize = nullptr;
    QSlider* m_sldSubMargin = nullptr;

    // Playback controls
    QSlider* m_sldSpeed = nullptr;
    QLabel* m_lblSpeedVal = nullptr;
    QComboBox* m_cmbOrder = nullptr;
};

} // namespace Jonaki
