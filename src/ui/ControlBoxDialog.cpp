#include "ControlBoxDialog.h"
#include "BottomControlBar.h"
#include "../audio/AudioPresets.h"
#include "../video/VideoColorUtils.h"
#include "../playback/IPlaybackEngine.h"
#include "../playlist/PlaylistController.h"
#include "../subtitles/SubtitleManager.h"
#include "../settings/SettingsManager.h"
#include "../theme/ThemeManager.h"
#include <QEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace Jonaki {

ControlBoxDialog::ControlBoxDialog(IPlaybackEngine* engine,
                                   PlaylistController* playlist,
                                   SubtitleManager* subtitles,
                                   BottomControlBar* controlBar,
                                   QWidget* parent)
    : QDialog(parent, Qt::Tool | Qt::WindowCloseButtonHint)
    , m_engine(engine)
    , m_playlist(playlist)
    , m_subtitles(subtitles)
    , m_controlBar(controlBar) {
    setWindowTitle("Control Box (F7)");
    setFixedSize(388, 524);
    setupUi();

    connect(&ThemeManager::instance(), &ThemeManager::themeChanged,
            this, [this](const QString&, const SkinThemeModel& model) {
                applyTheme(model);
            });
    if (auto model = ThemeManager::instance().activeModel()) {
        applyTheme(*model);
    }
    syncFromEngine();
}

void ControlBoxDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(6);

    m_tabs = new QTabWidget(this);
    m_tabs->addTab(createVideoTab(), "Video");
    m_tabs->addTab(createAudioTab(), "Audio");
    m_tabs->addTab(createSubtitleTab(), "Subtitles");
    m_tabs->addTab(createPlaybackTab(), "Playback");
    root->addWidget(m_tabs, 1);

    auto* footer = new QHBoxLayout();
    footer->addStretch(1);
    auto* btnClose = new QPushButton("Close", this);
    btnClose->setFixedWidth(74);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::hide);
    footer->addWidget(btnClose);
    root->addLayout(footer);
}

static QSlider* makeMiniSlider(int minV, int maxV, int val, QWidget* parent) {
    auto* s = new QSlider(Qt::Horizontal, parent);
    s->setRange(minV, maxV);
    s->setValue(val);
    return s;
}

QWidget* ControlBoxDialog::createVideoTab() {
    auto* page = new QWidget(this);
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(8, 10, 8, 8);
    grid->setSpacing(8);

    auto addRow = [&](int row, const QString& label, QSlider*& sld, QLabel*& valLbl, int minV, int maxV, int defVal) {
        grid->addWidget(new QLabel(label, page), row, 0);
        sld = makeMiniSlider(minV, maxV, defVal, page);
        valLbl = new QLabel(QString::number(defVal), page);
        valLbl->setFixedWidth(40);
        valLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(sld, row, 1);
        grid->addWidget(valLbl, row, 2);
    };

    addRow(0, "Brightness:", m_sldBrightness, m_lblBrightnessVal, -100, 100, 0);
    addRow(1, "Contrast:",   m_sldContrast,   m_lblContrastVal,   -100, 100, 0);
    addRow(2, "Saturation:", m_sldSaturation, m_lblSaturationVal, -100, 100, 0);
    addRow(3, "Hue:",        m_sldHue,        m_lblHueVal,        -100, 100, 0);
    addRow(4, "Zoom (%):",   m_sldZoom,       m_lblZoomVal,        50,  300, 100);

    auto applyColor = [this]() {
        int b = m_sldBrightness->value();
        int c = m_sldContrast->value();
        int s = m_sldSaturation->value();
        int h = m_sldHue->value();
        m_lblBrightnessVal->setText(QString::number(b));
        m_lblContrastVal->setText(QString::number(c));
        m_lblSaturationVal->setText(QString::number(s));
        m_lblHueVal->setText(QString::number(h));
        if (m_engine) m_engine->setVideoColor(b, c, s, h);
        auto& sm = SettingsManager::instance();
        sm.setInt("Video", "Brightness", b);
        sm.setInt("Video", "Contrast", c);
        sm.setInt("Video", "Saturation", engineSaturationToRaw(s));
        sm.setInt("Video", "Hue", h);
    };
    connect(m_sldBrightness, &QSlider::valueChanged, this, applyColor);
    connect(m_sldContrast,   &QSlider::valueChanged, this, applyColor);
    connect(m_sldSaturation, &QSlider::valueChanged, this, applyColor);
    connect(m_sldHue,        &QSlider::valueChanged, this, applyColor);

    connect(m_sldZoom, &QSlider::valueChanged, this, [this](int pct) {
        m_lblZoomVal->setText(QString::number(pct) + "%");
        if (m_engine) {
            double logZ = std::log2(std::max(0.25, pct / 100.0));
            m_engine->setVideoZoom(logZ);
        }
    });

    auto* btnResetColor = new QPushButton("Reset Color (Q)", page);
    connect(btnResetColor, &QPushButton::clicked, this, [this]() {
        m_sldBrightness->setValue(0);
        m_sldContrast->setValue(0);
        m_sldSaturation->setValue(0);
        m_sldHue->setValue(0);
        if (m_engine) m_engine->showOsdMessage("Video Color: Reset");
    });

    auto* btnResetZoom = new QPushButton("Reset Zoom", page);
    connect(btnResetZoom, &QPushButton::clicked, this, [this]() {
        m_sldZoom->setValue(100);
        if (m_engine) {
            m_engine->resetVideoZoomAndPan();
            m_engine->showOsdMessage("Zoom: 100%");
        }
    });

    auto* btnRow = new QHBoxLayout();
    btnRow->addWidget(btnResetColor);
    btnRow->addWidget(btnResetZoom);
    grid->addLayout(btnRow, 5, 0, 1, 3);

    grid->addWidget(new QLabel("Aspect:", page), 6, 0);
    m_cmbAspect = new QComboBox(page);
    m_cmbAspect->addItems({"default", "16:9", "4:3", "16:10", "1:1", "1.85:1", "2.35:1"});
    connect(m_cmbAspect, &QComboBox::currentTextChanged, this, [this](const QString& ar) {
        SettingsManager::instance().setString("Video", "AspectRatio", ar == "default" ? "Default" : ar.toStdString());
        if (m_engine) m_engine->setAspectRatio(ar.toStdString());
    });
    grid->addWidget(m_cmbAspect, 6, 1, 1, 2);

    grid->addWidget(new QLabel("Rotation / Deint:", page), 7, 0);
    auto* optRow = new QHBoxLayout();
    m_cmbRotate = new QComboBox(page);
    m_cmbRotate->addItems({"0°", "90°", "180°", "270°"});
    connect(m_cmbRotate, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_engine) m_engine->setVideoRotation(idx * 90);
    });
    m_cmbDeint = new QComboBox(page);
    m_cmbDeint->addItems({"off", "auto", "on"});
    connect(m_cmbDeint, &QComboBox::currentTextChanged, this, [this](const QString& mode) {
        SettingsManager::instance().setString("Video", "DeinterlaceMode", mode.toStdString());
        if (m_engine) m_engine->setDeinterlacing(mode.toStdString());
    });
    optRow->addWidget(m_cmbRotate);
    optRow->addWidget(m_cmbDeint);
    grid->addLayout(optRow, 7, 1, 1, 2);

    auto* xformRow = new QHBoxLayout();
    m_chkFlipH = new QCheckBox("Flip H", page);
    m_chkFlipV = new QCheckBox("Flip V", page);
    auto* btnResetStretch = new QPushButton("Reset Stretch", page);
    xformRow->addWidget(m_chkFlipH);
    xformRow->addWidget(m_chkFlipV);
    xformRow->addWidget(btnResetStretch, 1);
    grid->addWidget(new QLabel("Transform:", page), 8, 0);
    grid->addLayout(xformRow, 8, 1, 1, 2);

    connect(m_chkFlipH, &QCheckBox::toggled, this, [this](bool fh) {
        if (m_engine) m_engine->setVideoFlip(fh, m_chkFlipV->isChecked());
    });
    connect(m_chkFlipV, &QCheckBox::toggled, this, [this](bool fv) {
        if (m_engine) m_engine->setVideoFlip(m_chkFlipH->isChecked(), fv);
    });
    connect(btnResetStretch, &QPushButton::clicked, this, [this]() {
        if (m_engine) m_engine->setVideoStretch(1.0, 1.0);
    });

    auto* advRow = new QHBoxLayout();
    m_cmbExtendCrop = new QComboBox(page);
    m_cmbExtendCrop->addItems({"Off", "4:3 Crop", "16:10 Crop", "16:9 Crop", "1.85:1 Crop", "2.35:1 Cinema Crop", "16:9 Expand", "16:10 Expand", "4:3 Expand", "1.85:1 Expand", "2.35:1 Expand", "Custom"});
    m_cmbStereo3D = new QComboBox(page);
    m_cmbStereo3D->addItems({"Off", "SBS -> 2D Left", "TAB -> 2D Top", "SBS -> Anaglyph", "TAB -> Anaglyph"});
    advRow->addWidget(m_cmbExtendCrop, 1);
    advRow->addWidget(m_cmbStereo3D, 1);
    grid->addWidget(new QLabel("Crop / 3D:", page), 9, 0);
    grid->addLayout(advRow, 9, 1, 1, 2);

    connect(m_cmbExtendCrop, &QComboBox::currentTextChanged, this, [this](const QString& preset) {
        if (!m_engine) return;
        if (preset == "Custom") {
            int t = 0, b = 0, l = 0, r = 0;
            bool extMode = false;
            m_engine->getCustomExtendCrop(t, b, l, r, extMode);
            if (t == 0 && b == 0 && l == 0 && r == 0 && receivers(SIGNAL(extendCropCustomRequested())) > 0) {
                emit extendCropCustomRequested();
                return;
            }
        }
        SettingsManager::instance().setString("Video", "ExtendCropPreset", preset.toStdString());
        m_engine->setExtendCropPreset(preset.toStdString());
    });
    connect(m_cmbStereo3D, &QComboBox::currentTextChanged, this, [this](const QString& mode) {
        if (m_engine) m_engine->setStereo3DMode(mode.toStdString());
    });

    grid->setRowStretch(10, 1);
    return page;
}

QWidget* ControlBoxDialog::createAudioTab() {
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 10, 8, 8);
    lay->setSpacing(10);

    auto* volRow = new QHBoxLayout();
    volRow->addWidget(new QLabel("Volume:", page));
    m_sldVolume = makeMiniSlider(0, 200, 100, page);
    m_lblVolumeVal = new QLabel("100%", page);
    m_lblVolumeVal->setFixedWidth(44);
    m_lblVolumeVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    volRow->addWidget(m_sldVolume, 1);
    volRow->addWidget(m_lblVolumeVal);
    lay->addLayout(volRow);

    connect(m_sldVolume, &QSlider::valueChanged, this, [this](int vol) {
        m_lblVolumeVal->setText(QString::number(vol) + "%");
        if (m_engine) m_engine->setVolume(vol);
        if (m_controlBar) m_controlBar->setVolume(vol);
    });

    auto* chkRow = new QHBoxLayout();
    m_chkMute = new QCheckBox("Mute (M)", page);
    m_chkNorm = new QCheckBox("Normalizer", page);
    m_chkEq = new QCheckBox("10-Band EQ", page);
    chkRow->addWidget(m_chkMute);
    chkRow->addWidget(m_chkNorm);
    chkRow->addWidget(m_chkEq);
    lay->addLayout(chkRow);

    connect(m_chkMute, &QCheckBox::toggled, this, [this](bool m) {
        if (m_engine) m_engine->setMute(m);
        if (m_controlBar) m_controlBar->setMuted(m);
    });
    connect(m_chkNorm, &QCheckBox::toggled, this, [this](bool n) {
        if (m_engine) m_engine->setAudioNormalization(n);
        SettingsManager::instance().setBool("Audio", "Normalization", n);
    });
    connect(m_chkEq, &QCheckBox::toggled, this, [this](bool e) {
        if (m_engine) m_engine->setEqualizerEnabled(e);
        SettingsManager::instance().setBool("Audio", "EqualizerEnabled", e);
    });

    auto* eqRow = new QHBoxLayout();
    eqRow->addWidget(new QLabel("Preset:", page));
    m_cmbEqPreset = new QComboBox(page);
    m_btnSaveEq = new QPushButton("Save", page);
    m_btnSaveEq->setFixedWidth(48);
    m_btnDelEq = new QPushButton("Del", page);
    m_btnDelEq->setFixedWidth(38);
    eqRow->addWidget(m_cmbEqPreset, 1);
    eqRow->addWidget(m_btnSaveEq);
    eqRow->addWidget(m_btnDelEq);
    lay->addLayout(eqRow);
    refreshEqPresets();

    // Compact 10-band graphic EQ sliders
    auto* eqSlidersRow = new QHBoxLayout();
    eqSlidersRow->setSpacing(3);
    static const char* bandLabels[10] = {"31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"};
    m_eqSliders.resize(10);
    for (int b = 0; b < 10; ++b) {
        auto* col = new QVBoxLayout();
        col->setSpacing(1);
        auto* sld = new QSlider(Qt::Vertical, page);
        sld->setRange(-12, 12);
        sld->setValue(0);
        sld->setFixedHeight(78);
        auto* lbl = new QLabel(bandLabels[b], page);
        lbl->setAlignment(Qt::AlignCenter);
        lbl->setStyleSheet("font-size: 8px;");
        col->addWidget(sld, 1, Qt::AlignHCenter);
        col->addWidget(lbl);
        eqSlidersRow->addLayout(col);
        m_eqSliders[b] = sld;
        connect(sld, &QSlider::valueChanged, this, [this, b](int val) {
            if (!m_engine) return;
            m_engine->setEqualizerBand(b, static_cast<double>(val));
            if (val != 0 && !m_engine->isEqualizerEnabled()) {
                m_chkEq->setChecked(true);
            }
            std::string bandsStr;
            for (int i = 0; i < 10; ++i) {
                if (i > 0) bandsStr += ";";
                bandsStr += std::to_string(m_eqSliders[i]->value());
            }
            SettingsManager::instance().setString("Audio", "EqualizerBands", bandsStr);
        });
    }
    lay->addLayout(eqSlidersRow);

    connect(m_cmbEqPreset, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_engine) return;
        auto presets = getAllEqPresets();
        if (idx < 0 || idx >= static_cast<int>(presets.size())) return;
        std::string bandsStr;
        for (int b = 0; b < 10; ++b) {
            double val = presets[idx].bands[b];
            m_engine->setEqualizerBand(b, val);
            if (b < static_cast<int>(m_eqSliders.size())) {
                m_eqSliders[b]->blockSignals(true);
                m_eqSliders[b]->setValue(static_cast<int>(std::lround(val)));
                m_eqSliders[b]->blockSignals(false);
            }
            if (b > 0) bandsStr += ";";
            bandsStr += std::to_string(static_cast<int>(std::lround(val)));
        }
        SettingsManager::instance().setString("Audio", "EqualizerBands", bandsStr);
        if (idx != 0 && !m_engine->isEqualizerEnabled()) {
            m_chkEq->setChecked(true);
        }
        m_engine->showOsdMessage("EQ Preset: " + presets[idx].name);
    });
    connect(m_btnSaveEq, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        QString name = QInputDialog::getText(this, "Save Custom EQ Preset", "Preset name:", QLineEdit::Normal, "", &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        std::array<double, 10> bands{};
        for (int b = 0; b < 10 && b < static_cast<int>(m_eqSliders.size()); ++b) {
            bands[b] = m_eqSliders[b]->value();
        }
        saveCustomEqPreset(name.trimmed().toStdString(), bands);
        refreshEqPresets();
        int idx = m_cmbEqPreset->findText(name.trimmed());
        if (idx >= 0) m_cmbEqPreset->setCurrentIndex(idx);
    });
    connect(m_btnDelEq, &QPushButton::clicked, this, [this]() {
        QString name = m_cmbEqPreset->currentText();
        if (deleteCustomEqPreset(name.toStdString())) {
            refreshEqPresets();
        }
    });

    // Audio Effects grid (PotPlayer Audio Effects)
    auto* fxGrid = new QGridLayout();
    fxGrid->setSpacing(4);
    m_chkFxCrystal = new QCheckBox("Crystal", page);
    m_chkFxDenoise = new QCheckBox("Denoise", page);
    m_chkFxEcho = new QCheckBox("Echo", page);
    m_chkFxVoiceRem = new QCheckBox("Voice Rem", page);
    m_chkFxVoiceEmph = new QCheckBox("Voice Emph", page);
    m_chkFxSwap = new QCheckBox("Swap L/R", page);
    fxGrid->addWidget(m_chkFxCrystal, 0, 0);
    fxGrid->addWidget(m_chkFxDenoise, 0, 1);
    fxGrid->addWidget(m_chkFxEcho, 0, 2);
    fxGrid->addWidget(m_chkFxVoiceRem, 1, 0);
    fxGrid->addWidget(m_chkFxVoiceEmph, 1, 1);
    fxGrid->addWidget(m_chkFxSwap, 1, 2);
    lay->addLayout(fxGrid);

    auto* chRow = new QHBoxLayout();
    chRow->addWidget(new QLabel("Channel:", page));
    m_cmbChannelMode = new QComboBox(page);
    m_cmbChannelMode->addItems({"Stereo (Both)", "Left Channel Only", "Right Channel Only"});
    chRow->addWidget(m_cmbChannelMode, 1);
    lay->addLayout(chRow);

    auto applyAudioFx = [this]() {
        if (!m_engine) return;
        AudioEffects fx;
        fx.crystal = m_chkFxCrystal->isChecked();
        fx.noiseReduction = m_chkFxDenoise->isChecked();
        fx.echo = m_chkFxEcho->isChecked();
        fx.voiceRemoval = m_chkFxVoiceRem->isChecked();
        fx.voiceEmphasis = m_chkFxVoiceEmph->isChecked();
        fx.swapStereo = m_chkFxSwap->isChecked();
        fx.channelMode = m_cmbChannelMode->currentIndex();
        m_engine->setAudioEffects(fx);
    };
    for (auto* chk : {m_chkFxCrystal, m_chkFxDenoise, m_chkFxEcho, m_chkFxVoiceRem, m_chkFxVoiceEmph, m_chkFxSwap}) {
        connect(chk, &QCheckBox::toggled, this, applyAudioFx);
    }
    connect(m_cmbChannelMode, &QComboBox::currentIndexChanged, this, applyAudioFx);

    auto* syncRow = new QHBoxLayout();
    syncRow->addWidget(new QLabel("Audio Sync:", page));
    auto* btnLess = new QPushButton("-0.05s", page);
    auto* btnReset = new QPushButton("Reset", page);
    auto* btnMore = new QPushButton("+0.05s", page);
    m_lblAudioSync = new QLabel("0.00 s", page);
    m_lblAudioSync->setFixedWidth(52);
    m_lblAudioSync->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    syncRow->addWidget(btnLess);
    syncRow->addWidget(btnReset);
    syncRow->addWidget(btnMore);
    syncRow->addWidget(m_lblAudioSync);
    lay->addLayout(syncRow);

    auto bumpAudioDelay = [this](double delta, bool reset) {
        if (!m_engine) return;
        double d = reset ? 0.0 : m_engine->getAudioDelay() + delta;
        m_engine->setAudioDelay(d);
        m_lblAudioSync->setText(QString::asprintf("%+.2f s", d));
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(2) << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
        m_engine->showOsdMessage(ss.str());
    };
    connect(btnLess, &QPushButton::clicked, this, [bumpAudioDelay]() { bumpAudioDelay(-0.05, false); });
    connect(btnReset, &QPushButton::clicked, this, [bumpAudioDelay]() { bumpAudioDelay(0.0, true); });
    connect(btnMore, &QPushButton::clicked, this, [bumpAudioDelay]() { bumpAudioDelay(+0.05, false); });

    auto* preampRow = new QHBoxLayout();
    preampRow->addWidget(new QLabel("PreAmp:", page));
    m_sldPreamp = makeMiniSlider(-12, 12, 0, page);
    m_lblPreampVal = new QLabel("0 dB", page);
    m_lblPreampVal->setFixedWidth(44);
    m_lblPreampVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_chkPitch = new QCheckBox("Pitch", page);
    m_chkPitch->setChecked(true);
    preampRow->addWidget(m_sldPreamp, 1);
    preampRow->addWidget(m_lblPreampVal);
    preampRow->addWidget(m_chkPitch);
    lay->addLayout(preampRow);

    connect(m_sldPreamp, &QSlider::valueChanged, this, [this](int db) {
        m_lblPreampVal->setText(QString::number(db) + " dB");
        if (m_engine) m_engine->setAudioPreampDb(static_cast<double>(db));
    });
    connect(m_chkPitch, &QCheckBox::toggled, this, [this](bool en) {
        if (m_engine) m_engine->setAudioPitchCorrection(en);
    });

    auto* balRow = new QHBoxLayout();
    balRow->addWidget(new QLabel("Balance:", page));
    m_sldBalance = makeMiniSlider(-100, 100, 0, page);
    m_lblBalanceVal = new QLabel("Center", page);
    m_lblBalanceVal->setFixedWidth(44);
    m_lblBalanceVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    balRow->addWidget(m_sldBalance, 1);
    balRow->addWidget(m_lblBalanceVal);
    lay->addLayout(balRow);

    connect(m_sldBalance, &QSlider::valueChanged, this, [this](int pct) {
        QString lbl = (pct == 0) ? QStringLiteral("Center")
                                 : (pct < 0 ? QString("L %1%").arg(-pct) : QString("R %1%").arg(pct));
        m_lblBalanceVal->setText(lbl);
        const double bal = pct / 100.0;
        SettingsManager::instance().setDouble("Audio", "Balance", bal);
        if (m_engine) m_engine->setAudioBalance(bal);
    });

    lay->addStretch(1);
    return page;
}

QWidget* ControlBoxDialog::createSubtitleTab() {
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 10, 8, 8);
    lay->setSpacing(10);

    auto* topRow = new QHBoxLayout();
    m_chkSubShow = new QCheckBox("Show Subtitles (Alt+H)", page);
    auto* btnLoad = new QPushButton("Load Subtitle...", page);
    topRow->addWidget(m_chkSubShow, 1);
    topRow->addWidget(btnLoad);
    lay->addLayout(topRow);

    connect(m_chkSubShow, &QCheckBox::toggled, this, [this](bool vis) {
        if (m_subtitles) m_subtitles->setVisibility(vis);
        else if (m_engine) m_engine->setSubtitleVisibility(vis);
    });
    connect(btnLoad, &QPushButton::clicked, this, [this]() {
        if (receivers(SIGNAL(subtitleLoadRequested())) > 0) {
            emit subtitleLoadRequested();
            return;
        }
        QString file = QFileDialog::getOpenFileName(this, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi *.lrc *.rt)");
        if (!file.isEmpty() && m_engine) {
            m_engine->loadExternalSubtitle(file.toStdString());
            m_engine->showOsdMessage("Subtitle loaded: " + QFileInfo(file).fileName().toStdString());
        }
    });

    const double subStep = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
    auto* syncRow = new QHBoxLayout();
    syncRow->addWidget(new QLabel("Sub Sync:", page));
    auto* btnLess = new QPushButton(QString("-%1s").arg(subStep, 0, 'g', 3), page);
    auto* btnReset = new QPushButton("Reset", page);
    auto* btnMore = new QPushButton(QString("+%1s").arg(subStep, 0, 'g', 3), page);
    m_lblSubDelay = new QLabel("0.0 s", page);
    m_lblSubDelay->setFixedWidth(48);
    m_lblSubDelay->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    syncRow->addWidget(btnLess);
    syncRow->addWidget(btnReset);
    syncRow->addWidget(btnMore);
    syncRow->addWidget(m_lblSubDelay);
    lay->addLayout(syncRow);

    auto bumpSub = [this](double delta, bool reset) {
        if (!m_engine) return;
        double d = reset ? 0.0 : m_engine->getSubtitleDelay() + delta;
        m_engine->setSubtitleDelay(d);
        m_lblSubDelay->setText(QString::asprintf("%+.1f s", d));
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(1) << "Subtitle Sync: " << (d >= 0 ? "+" : "") << d << " s";
        m_engine->showOsdMessage(ss.str());
    };
    connect(btnLess, &QPushButton::clicked, this, [bumpSub]() {
        double step = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
        bumpSub(-step, false);
    });
    connect(btnReset, &QPushButton::clicked, this, [bumpSub]() { bumpSub(0.0, true); });
    connect(btnMore, &QPushButton::clicked, this, [bumpSub]() {
        double step = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
        bumpSub(+step, false);
    });

    auto* szRow = new QHBoxLayout();
    szRow->addWidget(new QLabel("Font Size:", page));
    m_sldSubSize = makeMiniSlider(12, 64, 24, page);
    szRow->addWidget(m_sldSubSize, 1);
    lay->addLayout(szRow);

    auto* posRow = new QHBoxLayout();
    posRow->addWidget(new QLabel("Vertical Pos:", page));
    m_sldSubMargin = makeMiniSlider(0, 100, 90, page);
    posRow->addWidget(m_sldSubMargin, 1);
    lay->addLayout(posRow);

    connect(m_sldSubSize, &QSlider::valueChanged, this, [this](int sz) {
        auto& sm = SettingsManager::instance();
        sm.setInt("Subtitles", "FontSize", sz);
        if (m_engine) {
            m_engine->setSubtitleStyle(sm.getString("Subtitles", "FontName", "sans-serif"),
                                       sz,
                                       sm.getString("Subtitles", "FontColor", "#FFFFFFFF"),
                                       sm.getInt("Subtitles", "BorderSize", 2));
        }
    });
    connect(m_sldSubMargin, &QSlider::valueChanged, this, [this](int margin) {
        SettingsManager::instance().setInt("Subtitles", "VerticalMargin", margin);
        if (m_engine) m_engine->setSubtitleMargin(margin);
    });

    auto* styleRow = new QHBoxLayout();
    m_chkSubBold = new QCheckBox("Bold", page);
    m_chkSubItalic = new QCheckBox("Italic", page);
    m_chkSubOpaque = new QCheckBox("Opaque Box", page);
    styleRow->addWidget(m_chkSubBold);
    styleRow->addWidget(m_chkSubItalic);
    styleRow->addWidget(m_chkSubOpaque);
    lay->addLayout(styleRow);

    auto applyExtSubStyle = [this]() {
        auto& sm = SettingsManager::instance();
        sm.setBool("Subtitles", "Bold", m_chkSubBold->isChecked());
        sm.setBool("Subtitles", "Italic", m_chkSubItalic->isChecked());
        sm.setBool("Subtitles", "OpaqueBox", m_chkSubOpaque->isChecked());
        if (m_engine) {
            m_engine->setSubtitleStyleExtended(
                m_chkSubBold->isChecked(),
                m_chkSubItalic->isChecked(),
                m_chkSubOpaque->isChecked(),
                sm.getInt("Subtitles", "ShadowOffset", 1),
                sm.getBool("Subtitles", "RenderInMargins", true));
        }
    };
    connect(m_chkSubBold, &QCheckBox::toggled, this, applyExtSubStyle);
    connect(m_chkSubItalic, &QCheckBox::toggled, this, applyExtSubStyle);
    connect(m_chkSubOpaque, &QCheckBox::toggled, this, applyExtSubStyle);

    auto* trkRow = new QHBoxLayout();
    trkRow->addWidget(new QLabel("Track:", page));
    m_cmbSubTrack = new QComboBox(page);
    m_cmbSecSubTrack = new QComboBox(page);
    trkRow->addWidget(m_cmbSubTrack, 1);
    trkRow->addWidget(new QLabel("2nd:", page));
    trkRow->addWidget(m_cmbSecSubTrack, 1);
    lay->addLayout(trkRow);

    connect(m_cmbSubTrack, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_engine || idx < 0) return;
        int id = m_cmbSubTrack->itemData(idx).toInt();
        m_engine->selectTrack("sub", id);
    });
    connect(m_cmbSecSubTrack, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_engine || idx < 0) return;
        int id = m_cmbSecSubTrack->itemData(idx).toInt();
        m_engine->selectSecondarySubtitle(id);
    });

    lay->addStretch(1);
    return page;
}

QWidget* ControlBoxDialog::createPlaybackTab() {
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 10, 8, 8);
    lay->setSpacing(10);

    auto* spdRow = new QHBoxLayout();
    spdRow->addWidget(new QLabel("Speed:", page));
    m_sldSpeed = makeMiniSlider(2, 40, 10, page);
    m_lblSpeedVal = new QLabel("1.0x", page);
    m_lblSpeedVal->setFixedWidth(40);
    m_lblSpeedVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    spdRow->addWidget(m_sldSpeed, 1);
    spdRow->addWidget(m_lblSpeedVal);
    lay->addLayout(spdRow);

    connect(m_sldSpeed, &QSlider::valueChanged, this, [this](int tenths) {
        double s = tenths / 10.0;
        m_lblSpeedVal->setText(QString::asprintf("%.1fx", s));
        if (m_engine) m_engine->setSpeed(s);
    });

    auto* spdBtns = new QHBoxLayout();
    auto* btnSlower = new QPushButton("-0.1x (X)", page);
    auto* btnNormal = new QPushButton("1.0x (Z)", page);
    auto* btnFaster = new QPushButton("+0.1x (C)", page);
    spdBtns->addWidget(btnSlower);
    spdBtns->addWidget(btnNormal);
    spdBtns->addWidget(btnFaster);
    lay->addLayout(spdBtns);

    connect(btnSlower, &QPushButton::clicked, this, [this]() {
        double step = std::clamp(SettingsManager::instance().getDouble("Playback", "SpeedStep", 0.1), 0.05, 1.0);
        int delta = std::max(1, static_cast<int>(std::lround(step * 10.0)));
        m_sldSpeed->setValue(std::max(2, m_sldSpeed->value() - delta));
    });
    connect(btnNormal, &QPushButton::clicked, this, [this]() {
        m_sldSpeed->setValue(10);
    });
    connect(btnFaster, &QPushButton::clicked, this, [this]() {
        double step = std::clamp(SettingsManager::instance().getDouble("Playback", "SpeedStep", 0.1), 0.05, 1.0);
        int delta = std::max(1, static_cast<int>(std::lround(step * 10.0)));
        m_sldSpeed->setValue(std::min(40, m_sldSpeed->value() + delta));
    });

    auto* frameRow = new QHBoxLayout();
    auto* btnStepB = new QPushButton("◀ Frame Back (D)", page);
    auto* btnStepF = new QPushButton("Frame Fwd (F) ▶", page);
    frameRow->addWidget(btnStepB);
    frameRow->addWidget(btnStepF);
    lay->addLayout(frameRow);
    connect(btnStepB, &QPushButton::clicked, this, [this]() { if (m_engine) m_engine->stepFrame(-1); });
    connect(btnStepF, &QPushButton::clicked, this, [this]() { if (m_engine) m_engine->stepFrame(1); });

    auto* abRow = new QHBoxLayout();
    auto* btnA = new QPushButton("Set A ([)", page);
    auto* btnB = new QPushButton("Set B (])", page);
    auto* btnClr = new QPushButton("Clear (\\)", page);
    abRow->addWidget(btnA);
    abRow->addWidget(btnB);
    abRow->addWidget(btnClr);
    lay->addLayout(abRow);

    auto syncLoopUi = [this]() {
        if (m_engine && m_controlBar) {
            m_controlBar->setLoopPoints(m_engine->getLoopPointA(), m_engine->getLoopPointB(), m_engine->getDuration());
        }
    };
    connect(btnA, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine) m_engine->setLoopPointA(m_engine->getCurrentTime());
        syncLoopUi();
    });
    connect(btnB, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine) m_engine->setLoopPointB(m_engine->getCurrentTime());
        syncLoopUi();
    });
    connect(btnClr, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine) m_engine->clearLoop();
        syncLoopUi();
    });

    auto* ordRow = new QHBoxLayout();
    ordRow->addWidget(new QLabel("Order:", page));
    m_cmbOrder = new QComboBox(page);
    m_cmbOrder->addItems({"Sequential", "Repeat One", "Repeat All", "Shuffle"});
    connect(m_cmbOrder, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_playlist) return;
        switch (idx) {
            case 1: m_playlist->setPlaybackOrder(PlaybackOrder::RepeatOne); break;
            case 2: m_playlist->setPlaybackOrder(PlaybackOrder::RepeatAll); break;
            case 3: m_playlist->setPlaybackOrder(PlaybackOrder::Shuffle); break;
            case 0:
            default: m_playlist->setPlaybackOrder(PlaybackOrder::Sequential); break;
        }
    });
    ordRow->addWidget(m_cmbOrder, 1);
    lay->addLayout(ordRow);

    auto* chapRow = new QHBoxLayout();
    auto* btnPrevChap = new QPushButton("◀ Prev Chapter", page);
    auto* btnNextChap = new QPushButton("Next Chapter ▶", page);
    chapRow->addWidget(btnPrevChap);
    chapRow->addWidget(btnNextChap);
    lay->addLayout(chapRow);
    connect(btnPrevChap, &QPushButton::clicked, this, [this]() {
        if (!m_engine) return;
        int cur = m_engine->getCurrentChapter();
        auto chaps = m_engine->getChapters();
        if (!chaps.empty()) m_engine->jumpToChapter(std::max(0, cur - 1));
    });
    connect(btnNextChap, &QPushButton::clicked, this, [this]() {
        if (!m_engine) return;
        int cur = m_engine->getCurrentChapter();
        auto chaps = m_engine->getChapters();
        if (!chaps.empty()) m_engine->jumpToChapter(std::min(static_cast<int>(chaps.size()) - 1, cur + 1));
    });

    auto* abFineRow = new QHBoxLayout();
    auto* btnAFineM = new QPushButton("A -0.1s", page);
    auto* btnAFineP = new QPushButton("A +0.1s", page);
    auto* btnBFineM = new QPushButton("B -0.1s", page);
    auto* btnBFineP = new QPushButton("B +0.1s", page);
    abFineRow->addWidget(btnAFineM);
    abFineRow->addWidget(btnAFineP);
    abFineRow->addWidget(btnBFineM);
    abFineRow->addWidget(btnBFineP);
    lay->addLayout(abFineRow);
    connect(btnAFineM, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine && m_engine->getLoopPointA() >= 0.0) {
            m_engine->setLoopPointA(std::max(0.0, m_engine->getLoopPointA() - 0.1));
            syncLoopUi();
        }
    });
    connect(btnAFineP, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine && m_engine->getLoopPointA() >= 0.0) {
            m_engine->setLoopPointA(m_engine->getLoopPointA() + 0.1);
            syncLoopUi();
        }
    });
    connect(btnBFineM, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine && m_engine->getLoopPointB() >= 0.0) {
            m_engine->setLoopPointB(std::max(0.0, m_engine->getLoopPointB() - 0.1));
            syncLoopUi();
        }
    });
    connect(btnBFineP, &QPushButton::clicked, this, [this, syncLoopUi]() {
        if (m_engine && m_engine->getLoopPointB() >= 0.0) {
            m_engine->setLoopPointB(m_engine->getLoopPointB() + 0.1);
            syncLoopUi();
        }
    });

    m_chkSkipIntroOutro = new QCheckBox("Enable Auto-Skip Intro / Outro (Shift+')", page);
    connect(m_chkSkipIntroOutro, &QCheckBox::toggled, this, [](bool en) {
        SettingsManager::instance().setBool("Playback", "SkipEnabled", en);
    });
    lay->addWidget(m_chkSkipIntroOutro);

    lay->addStretch(1);
    return page;
}

void ControlBoxDialog::syncFromEngine() {
    if (!m_engine) return;

    m_sldBrightness->blockSignals(true);
    m_sldContrast->blockSignals(true);
    m_sldSaturation->blockSignals(true);
    m_sldHue->blockSignals(true);
    m_sldZoom->blockSignals(true);
    m_sldVolume->blockSignals(true);
    m_chkMute->blockSignals(true);
    m_chkEq->blockSignals(true);
    m_chkNorm->blockSignals(true);
    m_chkSubShow->blockSignals(true);
    m_sldSubSize->blockSignals(true);
    m_sldSubMargin->blockSignals(true);
    m_sldSpeed->blockSignals(true);

    int b = m_engine->getVideoBrightness();
    int c = m_engine->getVideoContrast();
    int s = m_engine->getVideoSaturation();
    int h = m_engine->getVideoHue();
    int zPct = static_cast<int>(std::round(std::pow(2.0, m_engine->getVideoZoom()) * 100.0));
    m_sldBrightness->setValue(b); m_lblBrightnessVal->setText(QString::number(b));
    m_sldContrast->setValue(c);   m_lblContrastVal->setText(QString::number(c));
    m_sldSaturation->setValue(s); m_lblSaturationVal->setText(QString::number(s));
    m_sldHue->setValue(h);        m_lblHueVal->setText(QString::number(h));
    m_sldZoom->setValue(std::clamp(zPct, 50, 300));
    m_lblZoomVal->setText(QString::number(m_sldZoom->value()) + "%");

    QString arText = QString::fromStdString(m_engine->getAspectRatio());
    if (arText.compare("Default", Qt::CaseInsensitive) == 0 || arText.isEmpty()) arText = "default";
    m_cmbAspect->blockSignals(true);
    m_cmbDeint->blockSignals(true);
    m_cmbRotate->blockSignals(true);
    m_cmbAspect->setCurrentText(arText);
    m_cmbDeint->setCurrentText(QString::fromStdString(m_engine->getDeinterlacing()));
    m_cmbRotate->setCurrentIndex((m_engine->getVideoRotation() / 90) % 4);
    m_cmbAspect->blockSignals(false);
    m_cmbDeint->blockSignals(false);
    m_cmbRotate->blockSignals(false);
    refreshEqPresets();

    int vol = m_engine->getVolume();
    m_sldVolume->setValue(vol);
    m_lblVolumeVal->setText(QString::number(vol) + "%");
    m_chkMute->setChecked(m_engine->isMute());
    m_chkEq->setChecked(m_engine->isEqualizerEnabled());
    m_chkNorm->setChecked(m_engine->isAudioNormalizationEnabled());
    for (int b = 0; b < 10 && b < static_cast<int>(m_eqSliders.size()); ++b) {
        m_eqSliders[b]->blockSignals(true);
        m_eqSliders[b]->setValue(static_cast<int>(std::lround(m_engine->getEqualizerBand(b))));
        m_eqSliders[b]->blockSignals(false);
    }
    if (m_chkFxCrystal) {
        AudioEffects fx = m_engine->getAudioEffects();
        for (auto* chk : {m_chkFxCrystal, m_chkFxDenoise, m_chkFxEcho, m_chkFxVoiceRem, m_chkFxVoiceEmph, m_chkFxSwap}) {
            chk->blockSignals(true);
        }
        m_cmbChannelMode->blockSignals(true);
        m_chkFxCrystal->setChecked(fx.crystal);
        m_chkFxDenoise->setChecked(fx.noiseReduction);
        m_chkFxEcho->setChecked(fx.echo);
        m_chkFxVoiceRem->setChecked(fx.voiceRemoval);
        m_chkFxVoiceEmph->setChecked(fx.voiceEmphasis);
        m_chkFxSwap->setChecked(fx.swapStereo);
        m_cmbChannelMode->setCurrentIndex(std::clamp(fx.channelMode, 0, 2));
        for (auto* chk : {m_chkFxCrystal, m_chkFxDenoise, m_chkFxEcho, m_chkFxVoiceRem, m_chkFxVoiceEmph, m_chkFxSwap}) {
            chk->blockSignals(false);
        }
        m_cmbChannelMode->blockSignals(false);
    }
    m_lblAudioSync->setText(QString::asprintf("%+.2f s", m_engine->getAudioDelay()));

    m_chkSubShow->setChecked(m_engine->isSubtitleVisible());
    m_lblSubDelay->setText(QString::asprintf("%+.1f s", m_engine->getSubtitleDelay()));
    m_sldSubSize->setValue(std::clamp(SettingsManager::instance().getInt("Subtitles", "FontSize", 24), 12, 64));
    m_sldSubMargin->setValue(std::clamp(SettingsManager::instance().getInt("Subtitles", "VerticalMargin", 90), 0, 100));
    if (m_chkSubBold && m_chkSubItalic && m_chkSubOpaque) {
        auto& sm = SettingsManager::instance();
        m_chkSubBold->blockSignals(true);
        m_chkSubItalic->blockSignals(true);
        m_chkSubOpaque->blockSignals(true);
        m_chkSubBold->setChecked(sm.getBool("Subtitles", "Bold", false));
        m_chkSubItalic->setChecked(sm.getBool("Subtitles", "Italic", false));
        m_chkSubOpaque->setChecked(sm.getBool("Subtitles", "OpaqueBox", false));
        m_chkSubBold->blockSignals(false);
        m_chkSubItalic->blockSignals(false);
        m_chkSubOpaque->blockSignals(false);
    }
    if (m_cmbSubTrack && m_cmbSecSubTrack) {
        m_cmbSubTrack->blockSignals(true);
        m_cmbSecSubTrack->blockSignals(true);
        m_cmbSubTrack->clear();
        m_cmbSecSubTrack->clear();
        m_cmbSubTrack->addItem("(Off)", 0);
        m_cmbSecSubTrack->addItem("(Off)", -1);
        int activeSubId = 0;
        const int secSubId = m_engine->getSecondarySubtitleId();
        for (const auto& t : m_engine->getTracks()) {
            if (t.type == "sub") {
                QString lbl = QString::fromStdString(!t.title.empty() ? t.title : "Sub") +
                              (!t.language.empty() ? QString(" [%1]").arg(QString::fromStdString(t.language)) : QString(" #%1").arg(t.id));
                m_cmbSubTrack->addItem(lbl, t.id);
                m_cmbSecSubTrack->addItem(lbl, t.id);
                if (t.selected) activeSubId = t.id;
            }
        }
        int pIdx = m_cmbSubTrack->findData(activeSubId);
        m_cmbSubTrack->setCurrentIndex(pIdx >= 0 ? pIdx : 0);
        int sIdx = m_cmbSecSubTrack->findData(secSubId);
        m_cmbSecSubTrack->setCurrentIndex(sIdx >= 0 ? sIdx : 0);
        m_cmbSubTrack->blockSignals(false);
        m_cmbSecSubTrack->blockSignals(false);
    }

    int spdTenths = std::clamp(static_cast<int>(std::round(m_engine->getSpeed() * 10.0)), 2, 40);
    m_sldSpeed->setValue(spdTenths);
    m_lblSpeedVal->setText(QString::asprintf("%.1fx", spdTenths / 10.0));
    if (m_chkSkipIntroOutro) {
        m_chkSkipIntroOutro->blockSignals(true);
        m_chkSkipIntroOutro->setChecked(SettingsManager::instance().getBool("Playback", "SkipEnabled", false));
        m_chkSkipIntroOutro->blockSignals(false);
    }

    if (m_chkFlipH && m_chkFlipV) {
        m_chkFlipH->blockSignals(true);
        m_chkFlipV->blockSignals(true);
        m_chkFlipH->setChecked(m_engine->isVideoFlipHorizontal());
        m_chkFlipV->setChecked(m_engine->isVideoFlipVertical());
        m_chkFlipH->blockSignals(false);
        m_chkFlipV->blockSignals(false);
    }
    if (m_cmbExtendCrop) {
        m_cmbExtendCrop->blockSignals(true);
        int eIdx = m_cmbExtendCrop->findText(QString::fromStdString(m_engine->getExtendCropPreset()));
        if (eIdx >= 0) m_cmbExtendCrop->setCurrentIndex(eIdx);
        m_cmbExtendCrop->blockSignals(false);
    }
    if (m_cmbStereo3D) {
        m_cmbStereo3D->blockSignals(true);
        int sIdx = m_cmbStereo3D->findText(QString::fromStdString(m_engine->getStereo3DMode()));
        if (sIdx >= 0) m_cmbStereo3D->setCurrentIndex(sIdx);
        m_cmbStereo3D->blockSignals(false);
    }
    if (m_sldPreamp && m_lblPreampVal) {
        int db = std::clamp(static_cast<int>(std::round(m_engine->getAudioPreampDb())), -12, 12);
        m_sldPreamp->blockSignals(true);
        m_sldPreamp->setValue(db);
        m_lblPreampVal->setText(QString::number(db) + " dB");
        m_sldPreamp->blockSignals(false);
    }
    if (m_chkPitch) {
        m_chkPitch->blockSignals(true);
        m_chkPitch->setChecked(m_engine->isAudioPitchCorrectionEnabled());
        m_chkPitch->blockSignals(false);
    }
    if (m_sldBalance && m_lblBalanceVal) {
        int pct = std::clamp(static_cast<int>(std::lround(m_engine->getAudioBalance() * 100.0)), -100, 100);
        m_sldBalance->blockSignals(true);
        m_sldBalance->setValue(pct);
        m_lblBalanceVal->setText(pct == 0 ? QStringLiteral("Center")
                                          : (pct < 0 ? QString("L %1%").arg(-pct) : QString("R %1%").arg(pct)));
        m_sldBalance->blockSignals(false);
    }

    if (m_playlist && m_cmbOrder) {
        m_cmbOrder->blockSignals(true);
        switch (m_playlist->playbackOrder()) {
            case PlaybackOrder::RepeatOne: m_cmbOrder->setCurrentIndex(1); break;
            case PlaybackOrder::RepeatAll: m_cmbOrder->setCurrentIndex(2); break;
            case PlaybackOrder::Shuffle:   m_cmbOrder->setCurrentIndex(3); break;
            case PlaybackOrder::Sequential:
            default:                       m_cmbOrder->setCurrentIndex(0); break;
        }
        m_cmbOrder->blockSignals(false);
    }

    m_sldBrightness->blockSignals(false);
    m_sldContrast->blockSignals(false);
    m_sldSaturation->blockSignals(false);
    m_sldHue->blockSignals(false);
    m_sldZoom->blockSignals(false);
    m_sldVolume->blockSignals(false);
    m_chkMute->blockSignals(false);
    m_chkEq->blockSignals(false);
    m_chkNorm->blockSignals(false);
    m_chkSubShow->blockSignals(false);
    m_sldSubSize->blockSignals(false);
    m_sldSubMargin->blockSignals(false);
    m_sldSpeed->blockSignals(false);
}

void ControlBoxDialog::refreshEqPresets() {
    if (!m_cmbEqPreset) return;
    QString prev = m_cmbEqPreset->currentText();
    m_cmbEqPreset->blockSignals(true);
    m_cmbEqPreset->clear();
    for (const auto& pr : getAllEqPresets()) {
        m_cmbEqPreset->addItem(QString::fromStdString(pr.name));
    }
    int idx = m_cmbEqPreset->findText(prev);
    if (idx >= 0) m_cmbEqPreset->setCurrentIndex(idx);
    m_cmbEqPreset->blockSignals(false);
}

void ControlBoxDialog::setTooltipsEnabled(bool enabled) {
    m_tooltipsEnabled = enabled;
    for (QWidget* w : findChildren<QWidget*>()) {
        if (enabled) w->removeEventFilter(this);
        else w->installEventFilter(this);
    }
}

bool ControlBoxDialog::eventFilter(QObject* watched, QEvent* event) {
    if (!m_tooltipsEnabled && event->type() == QEvent::ToolTip) {
        return true;
    }
    return QDialog::eventFilter(watched, event);
}

void ControlBoxDialog::applyTheme(const SkinThemeModel& model) {
    const ThemePalette& p = model.palette;
    QString winBg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
    QString textCol = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
    QString borderCol = p.borderColor.isValid() ? p.borderColor.name() : "#34343c";
    QString accentCol = p.accentColor.isValid() ? p.accentColor.name() : "#f0b414";
    QString panelBg = winBg;
    QString btnBg = p.buttonHoverBackground.isValid() ? p.buttonHoverBackground.name() : "#282830";

    setStyleSheet(QString(
        "QDialog, QWidget { background: %1; color: %2; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; } "
        "QTabWidget::pane { border: 1px solid %3; background: %4; top: -1px; } "
        "QTabBar::tab { background: %5; color: %2; border: 1px solid %3; padding: 5px 10px; margin-right: 2px; } "
        "QTabBar::tab:selected { background: %4; border-bottom: 2px solid %6; font-weight: 600; } "
        "QPushButton { background: %5; color: %2; border: 1px solid %3; border-radius: 2px; padding: 4px 8px; } "
        "QPushButton:hover { border-color: %6; } "
        "QComboBox { background: %5; color: %2; border: 1px solid %3; padding: 3px 6px; }"
    ).arg(winBg, textCol, borderCol, panelBg, btnBg, accentCol));
}

} // namespace Jonaki
