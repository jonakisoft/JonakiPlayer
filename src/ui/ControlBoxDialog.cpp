#include "ControlBoxDialog.h"
#include "BottomControlBar.h"
#include "../audio/AudioPresets.h"
#include "../video/VideoColorUtils.h"
#include "../playback/IPlaybackEngine.h"
#include "../playlist/PlaylistController.h"
#include "../subtitles/SubtitleManager.h"
#include "../settings/SettingsManager.h"
#include "../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFileDialog>
#include <QFileInfo>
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
    setFixedSize(336, 368);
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
        if (m_engine) m_engine->setDeinterlacing(mode.toStdString());
    });
    optRow->addWidget(m_cmbRotate);
    optRow->addWidget(m_cmbDeint);
    grid->addLayout(optRow, 7, 1, 1, 2);
    grid->setRowStretch(8, 1);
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
    eqRow->addWidget(new QLabel("EQ Preset:", page));
    m_cmbEqPreset = new QComboBox(page);
    const auto& presets = getBuiltinEqPresets();
    for (const auto& pr : presets) {
        m_cmbEqPreset->addItem(pr.name);
    }
    eqRow->addWidget(m_cmbEqPreset, 1);
    lay->addLayout(eqRow);

    connect(m_cmbEqPreset, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_engine) return;
        const auto& presets = getBuiltinEqPresets();
        if (idx < 0 || idx >= static_cast<int>(presets.size())) return;
        std::string bandsStr;
        for (int b = 0; b < 10; ++b) {
            double val = presets[idx].bands[b];
            m_engine->setEqualizerBand(b, val);
            if (b > 0) bandsStr += ";";
            bandsStr += std::to_string(static_cast<int>(std::lround(val)));
        }
        SettingsManager::instance().setString("Audio", "EqualizerBands", bandsStr);
        if (idx != 0 && !m_engine->isEqualizerEnabled()) {
            m_chkEq->setChecked(true);
        }
        m_engine->showOsdMessage(std::string("EQ Preset: ") + presets[idx].name);
    });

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
        QString file = QFileDialog::getOpenFileName(this, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi)");
        if (!file.isEmpty() && m_engine) {
            m_engine->loadExternalSubtitle(file.toStdString());
            m_engine->showOsdMessage("Subtitle loaded: " + QFileInfo(file).fileName().toStdString());
        }
    });

    auto* syncRow = new QHBoxLayout();
    syncRow->addWidget(new QLabel("Sub Sync:", page));
    auto* btnLess = new QPushButton("-0.5s", page);
    auto* btnReset = new QPushButton("Reset", page);
    auto* btnMore = new QPushButton("+0.5s", page);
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
    connect(btnLess, &QPushButton::clicked, this, [bumpSub]() { bumpSub(-0.5, false); });
    connect(btnReset, &QPushButton::clicked, this, [bumpSub]() { bumpSub(0.0, true); });
    connect(btnMore, &QPushButton::clicked, this, [bumpSub]() { bumpSub(+0.5, false); });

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
        if (m_engine) {
            auto& sm = SettingsManager::instance();
            m_engine->setSubtitleStyle(sm.getString("Subtitles", "FontName", "sans-serif"),
                                       sz,
                                       sm.getString("Subtitles", "FontColor", "#FFFFFFFF"),
                                       sm.getInt("Subtitles", "BorderSize", 2));
        }
    });
    connect(m_sldSubMargin, &QSlider::valueChanged, this, [this](int margin) {
        if (m_engine) m_engine->setSubtitleMargin(margin);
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
    m_sldSpeed = makeMiniSlider(2, 30, 10, page);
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
        m_sldSpeed->setValue(std::max(2, m_sldSpeed->value() - 1));
    });
    connect(btnNormal, &QPushButton::clicked, this, [this]() {
        m_sldSpeed->setValue(10);
    });
    connect(btnFaster, &QPushButton::clicked, this, [this]() {
        m_sldSpeed->setValue(std::min(30, m_sldSpeed->value() + 1));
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

    m_cmbAspect->setCurrentText(QString::fromStdString(m_engine->getAspectRatio()));
    m_cmbDeint->setCurrentText(QString::fromStdString(m_engine->getDeinterlacing()));
    m_cmbRotate->setCurrentIndex((m_engine->getVideoRotation() / 90) % 4);

    int vol = m_engine->getVolume();
    m_sldVolume->setValue(vol);
    m_lblVolumeVal->setText(QString::number(vol) + "%");
    m_chkMute->setChecked(m_engine->isMute());
    m_chkEq->setChecked(m_engine->isEqualizerEnabled());
    m_chkNorm->setChecked(m_engine->isAudioNormalizationEnabled());
    m_lblAudioSync->setText(QString::asprintf("%+.2f s", m_engine->getAudioDelay()));

    m_chkSubShow->setChecked(m_engine->isSubtitleVisible());
    m_lblSubDelay->setText(QString::asprintf("%+.1f s", m_engine->getSubtitleDelay()));

    int spdTenths = std::clamp(static_cast<int>(std::round(m_engine->getSpeed() * 10.0)), 2, 30);
    m_sldSpeed->setValue(spdTenths);
    m_lblSpeedVal->setText(QString::asprintf("%.1fx", spdTenths / 10.0));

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
    m_sldSpeed->blockSignals(false);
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
