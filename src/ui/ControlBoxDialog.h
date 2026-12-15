#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QComboBox>
#include <vector>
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
    void setTooltipsEnabled(bool enabled);
    QTabWidget* tabWidget() const { return m_tabs; }

signals:
    void subtitleLoadRequested();
    void extendCropCustomRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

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
    QComboBox* m_cmbExtendCrop = nullptr;
    QComboBox* m_cmbStereo3D = nullptr;
    QCheckBox* m_chkFlipH = nullptr;
    QCheckBox* m_chkFlipV = nullptr;

    // Audio controls
    QSlider* m_sldVolume = nullptr;
    QLabel* m_lblVolumeVal = nullptr;
    QSlider* m_sldPreamp = nullptr;
    QLabel* m_lblPreampVal = nullptr;
    QSlider* m_sldBalance = nullptr;
    QLabel* m_lblBalanceVal = nullptr;
    QCheckBox* m_chkMute = nullptr;
    QCheckBox* m_chkEq = nullptr;
    QCheckBox* m_chkNorm = nullptr;
    QCheckBox* m_chkPitch = nullptr;
    QComboBox* m_cmbEqPreset = nullptr;
    QPushButton* m_btnSaveEq = nullptr;
    QPushButton* m_btnDelEq = nullptr;
    std::vector<QSlider*> m_eqSliders;
    QCheckBox* m_chkFxCrystal = nullptr;
    QCheckBox* m_chkFxDenoise = nullptr;
    QCheckBox* m_chkFxEcho = nullptr;
    QCheckBox* m_chkFxVoiceRem = nullptr;
    QCheckBox* m_chkFxVoiceEmph = nullptr;
    QCheckBox* m_chkFxSwap = nullptr;
    QComboBox* m_cmbChannelMode = nullptr;
    QLabel* m_lblAudioSync = nullptr;
    void refreshEqPresets();

    // Subtitle controls
    QCheckBox* m_chkSubShow = nullptr;
    QCheckBox* m_chkSubBold = nullptr;
    QCheckBox* m_chkSubItalic = nullptr;
    QCheckBox* m_chkSubOpaque = nullptr;
    QComboBox* m_cmbSubTrack = nullptr;
    QComboBox* m_cmbSecSubTrack = nullptr;
    QLabel* m_lblSubDelay = nullptr;
    QSlider* m_sldSubSize = nullptr;
    QSlider* m_sldSubMargin = nullptr;

    // Playback controls
    QSlider* m_sldSpeed = nullptr;
    QLabel* m_lblSpeedVal = nullptr;
    QComboBox* m_cmbOrder = nullptr;
    QCheckBox* m_chkSkipIntroOutro = nullptr;
    bool m_tooltipsEnabled = true;
};

} // namespace Jonaki
