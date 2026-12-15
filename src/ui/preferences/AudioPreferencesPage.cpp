#include "AudioPreferencesPage.h"
#include "../../audio/AudioPresets.h"
#include "../../playback/IPlaybackEngine.h"
#include "../../settings/SettingsTransaction.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QMessageBox>
#include <cmath>
#include <sstream>

namespace Jonaki {

AudioPreferencesPage::AudioPreferencesPage(QWidget* parent)
    : PreferencesPageBase(parent) {
    setupUi();
}

void AudioPreferencesPage::markDirty() {
    m_dirty = true;
    emit pageModified();
}

void AudioPreferencesPage::setPlaybackEngine(IPlaybackEngine* engine) {
    m_engine = engine;
    populateAudioDevices();
}

void AudioPreferencesPage::populateAudioDevices() {
    if (!m_cmbOutputDevice || !m_engine) return;
    QString currentData = m_cmbOutputDevice->currentData().toString();
    if (currentData.isEmpty() || !m_pendingOutputDevice.isEmpty()) {
        if (!m_pendingOutputDevice.isEmpty()) currentData = m_pendingOutputDevice;
        else currentData = m_cmbOutputDevice->currentText();
    }
    m_cmbOutputDevice->blockSignals(true);
    m_cmbOutputDevice->clear();
    m_cmbOutputDevice->addItem("Default (Auto)", "auto");
    for (const auto& dev : m_engine->getAudioDevices()) {
        QString label = dev.description.empty()
                            ? QString::fromStdString(dev.name)
                            : QString("%1 (%2)").arg(QString::fromStdString(dev.description),
                                                     QString::fromStdString(dev.name));
        m_cmbOutputDevice->addItem(label, QString::fromStdString(dev.name));
    }
    int idx = m_cmbOutputDevice->findData(currentData);
    if (idx < 0) idx = m_cmbOutputDevice->findText(currentData, Qt::MatchContains);
    if (idx < 0 && !currentData.isEmpty() && currentData != "auto") {
        m_cmbOutputDevice->addItem(currentData, currentData);
        idx = m_cmbOutputDevice->count() - 1;
    }
    if (idx >= 0) m_cmbOutputDevice->setCurrentIndex(idx);
    m_cmbOutputDevice->blockSignals(false);
}

void AudioPreferencesPage::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    m_subStack = new QStackedWidget(this);

    // ==========================================
    // Sub-page 0: Audio Output & Speakers (Dialog 356)
    // ==========================================
    auto* page0 = new QWidget(this);
    auto* l0 = new QVBoxLayout(page0);
    l0->setContentsMargins(0, 0, 0, 0);

    auto* grp0 = new QGroupBox("Audio Render Output & Speaker Channels (Dialog 356)", page0);
    auto* f0 = new QFormLayout(grp0);
    m_cmbOutputDevice = new QComboBox(grp0);
    m_cmbOutputDevice->addItems({"Default (DirectSound / WASAPI Auto)", "WASAPI (Exclusive)", "WASAPI (Shared)", "DirectSound"});
    m_cmbSpeakerChannels = new QComboBox(grp0);
    m_cmbSpeakerChannels->addItems({"Stereo (2.0 channels)", "5.1 Surround", "7.1 Surround", "Mono (1.0 channel)"});
    m_chkExpandStereo = new QCheckBox("Expand stereo to center and surround channels", grp0);

    f0->addRow("Audio Output Device:", m_cmbOutputDevice);
    f0->addRow("Speaker Configuration:", m_cmbSpeakerChannels);
    f0->addRow("", m_chkExpandStereo);
    l0->addWidget(grp0);
    l0->addStretch();

    // ==========================================
    // Sub-page 1: Volume Normalizer (dynaudnorm)
    // ==========================================
    auto* page1 = new QWidget(this);
    auto* l1 = new QVBoxLayout(page1);
    l1->setContentsMargins(0, 0, 0, 0);

    auto* grp1 = new QGroupBox("Volume Normalization & Dynamics", page1);
    auto* f1 = new QFormLayout(grp1);
    m_chkNormalization = new QCheckBox("Enable real-time volume normalization (Shift+N)", grp1);
    m_cmbNormMethod = new QComboBox(grp1);
    m_cmbNormMethod->addItem("Dynamic Normalizer (dynaudnorm)", "dynaudnorm");
    m_cmbNormMethod->addItem("EBU R128 Loudness (loudnorm)", "loudnorm");
    m_cmbNormMethod->addItem("Dynamic Compressor (acompressor)", "acompressor");
    m_spnNormTargetPeak = new QDoubleSpinBox(grp1);
    m_spnNormTargetPeak->setRange(0.50, 1.00);
    m_spnNormTargetPeak->setSingleStep(0.05);
    m_spnNormTargetPeak->setValue(0.95);
    m_spnNormMaxGain = new QSpinBox(grp1);
    m_spnNormMaxGain->setRange(1, 30);
    m_spnNormMaxGain->setValue(10);
    m_spnNormMaxGain->setSuffix(" dB");

    f1->addRow("", m_chkNormalization);
    f1->addRow("Normalization Method:", m_cmbNormMethod);
    f1->addRow("Target Peak Level:", m_spnNormTargetPeak);
    f1->addRow("Maximum Gain Amplification:", m_spnNormMaxGain);
    l1->addWidget(grp1);
    l1->addStretch();

    // ==========================================
    // Sub-page 2: 10-Band Equalizer (Dialog 363)
    // ==========================================
    auto* page2 = new QWidget(this);
    auto* l2 = new QVBoxLayout(page2);
    l2->setContentsMargins(0, 0, 0, 0);

    auto* grp2 = new QGroupBox("10-Band Graphic Equalizer (Dialog 363)", page2);
    auto* v2 = new QVBoxLayout(grp2);

    auto* topH = new QHBoxLayout();
    m_chkEqualizerEnabled = new QCheckBox("Enable 10-band graphic equalizer (Shift+E)", grp2);
    m_cmbEqPresets = new QComboBox(grp2);
    m_btnResetEq = new QPushButton("Reset (0 dB)", grp2);
    m_btnSaveEqPreset = new QPushButton("Save...", grp2);
    m_btnDeleteEqPreset = new QPushButton("Delete", grp2);
    topH->addWidget(m_chkEqualizerEnabled);
    topH->addStretch();
    topH->addWidget(new QLabel("Preset:", grp2));
    topH->addWidget(m_cmbEqPresets);
    topH->addWidget(m_btnSaveEqPreset);
    topH->addWidget(m_btnDeleteEqPreset);
    topH->addWidget(m_btnResetEq);
    v2->addLayout(topH);
    refreshEqPresets();

    auto* sliderH = new QHBoxLayout();
    const char* bandNames[] = {"31Hz", "62Hz", "125Hz", "250Hz", "500Hz", "1kHz", "2kHz", "4kHz", "8kHz", "16kHz"};
    m_eqSliders.resize(10);
    m_eqLabels.resize(10);

    for (int i = 0; i < 10; ++i) {
        auto* bandV = new QVBoxLayout();
        auto* valLbl = new QLabel("0dB", grp2);
        valLbl->setAlignment(Qt::AlignCenter);

        auto* sld = new QSlider(Qt::Vertical, grp2);
        sld->setRange(-12, 12);
        sld->setValue(0);
        sld->setTickPosition(QSlider::TicksBothSides);
        sld->setTickInterval(3);

        auto* nameLbl = new QLabel(bandNames[i], grp2);
        nameLbl->setAlignment(Qt::AlignCenter);
        nameLbl->setStyleSheet("font-size: 10px; color: #a0a0a0;");

        connect(sld, &QSlider::valueChanged, this, [this, valLbl](int val) {
            valLbl->setText(QString("%1dB").arg(val));
            markDirty();
        });

        bandV->addWidget(valLbl);
        bandV->addWidget(sld);
        bandV->addWidget(nameLbl);
        sliderH->addLayout(bandV);

        m_eqSliders[i] = sld;
        m_eqLabels[i] = valLbl;
    }
    v2->addLayout(sliderH);
    l2->addWidget(grp2);

    connect(m_btnResetEq, &QPushButton::clicked, this, [this]() {
        for (auto* sld : m_eqSliders) {
            sld->setValue(0);
        }
        markDirty();
    });

    connect(m_cmbEqPresets, &QComboBox::currentIndexChanged, this, [this](int idx) {
        auto presets = getAllEqPresets();
        if (idx >= 0 && idx < static_cast<int>(presets.size())) {
            for (int i = 0; i < 10; ++i) {
                m_eqSliders[i]->setValue(static_cast<int>(std::lround(presets[idx].bands[i])));
            }
            markDirty();
        }
    });
    connect(m_btnSaveEqPreset, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        QString name = QInputDialog::getText(this, "Save Custom EQ Preset", "Preset name:", QLineEdit::Normal, "", &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        std::array<double, 10> bands{};
        for (int i = 0; i < 10; ++i) bands[i] = m_eqSliders[i]->value();
        saveCustomEqPreset(name.trimmed().toStdString(), bands);
        refreshEqPresets();
        int idx = m_cmbEqPresets->findText(name.trimmed());
        if (idx >= 0) m_cmbEqPresets->setCurrentIndex(idx);
        markDirty();
    });
    connect(m_btnDeleteEqPreset, &QPushButton::clicked, this, [this]() {
        QString name = m_cmbEqPresets->currentText();
        if (deleteCustomEqPreset(name.toStdString())) {
            refreshEqPresets();
            markDirty();
        }
    });

    // ==========================================
    // Sub-page 3: Audio Delay & Codec (Dialog 361)
    // ==========================================
    auto* page3 = new QWidget(this);
    auto* l3 = new QVBoxLayout(page3);
    l3->setContentsMargins(0, 0, 0, 0);

    auto* grp3 = new QGroupBox("Audio Synchronization & Pass-Through", page3);
    auto* f3 = new QFormLayout(grp3);
    m_spnAudioDelay = new QDoubleSpinBox(grp3);
    m_spnAudioDelay->setRange(-10.0, 10.0);
    m_spnAudioDelay->setSingleStep(0.05);
    m_spnAudioDelay->setDecimals(2);
    m_spnAudioDelay->setSuffix(" sec (Shift+< / Shift+>)");
    m_chkPassThrough = new QCheckBox("Enable AC3/DTS/TrueHD digital pass-through (S/PDIF / HDMI)", grp3);

    f3->addRow("Default Audio Sync Delay:", m_spnAudioDelay);
    f3->addRow("", m_chkPassThrough);
    l3->addWidget(grp3);
    l3->addStretch();

    m_subStack->addWidget(page0);
    m_subStack->addWidget(page1);
    m_subStack->addWidget(page2);
    m_subStack->addWidget(page3);

    mainLayout->addWidget(m_subStack);

    // Signals
    connect(m_cmbOutputDevice, &QComboBox::currentIndexChanged, this, &AudioPreferencesPage::markDirty);
    connect(m_cmbSpeakerChannels, &QComboBox::currentIndexChanged, this, &AudioPreferencesPage::markDirty);
    connect(m_chkExpandStereo, &QCheckBox::toggled, this, &AudioPreferencesPage::markDirty);
    connect(m_chkNormalization, &QCheckBox::toggled, this, &AudioPreferencesPage::markDirty);
    connect(m_cmbNormMethod, &QComboBox::currentIndexChanged, this, &AudioPreferencesPage::markDirty);
    connect(m_spnNormTargetPeak, &QDoubleSpinBox::valueChanged, this, &AudioPreferencesPage::markDirty);
    connect(m_spnNormMaxGain, &QSpinBox::valueChanged, this, &AudioPreferencesPage::markDirty);
    connect(m_chkEqualizerEnabled, &QCheckBox::toggled, this, &AudioPreferencesPage::markDirty);
    connect(m_spnAudioDelay, &QDoubleSpinBox::valueChanged, this, &AudioPreferencesPage::markDirty);
    connect(m_chkPassThrough, &QCheckBox::toggled, this, &AudioPreferencesPage::markDirty);
}

void AudioPreferencesPage::refreshEqPresets() {
    if (!m_cmbEqPresets) return;
    QString prev = m_cmbEqPresets->currentText();
    m_cmbEqPresets->blockSignals(true);
    m_cmbEqPresets->clear();
    for (const auto& pr : getAllEqPresets()) {
        m_cmbEqPresets->addItem(QString::fromStdString(pr.name));
    }
    int idx = m_cmbEqPresets->findText(prev);
    if (idx >= 0) m_cmbEqPresets->setCurrentIndex(idx);
    m_cmbEqPresets->blockSignals(false);
}

void AudioPreferencesPage::showSubPage(int subPageIndex) {
    if (subPageIndex >= 0 && subPageIndex < m_subStack->count()) {
        m_subStack->setCurrentIndex(subPageIndex);
    }
}

void AudioPreferencesPage::loadFrom(const SettingsTransaction& tx) {
    QString savedDev = QString::fromStdString(tx.getString("Audio", "OutputDevice", "auto"));
    m_pendingOutputDevice = savedDev.isEmpty() ? QStringLiteral("auto") : savedDev;
    populateAudioDevices();
    int dIdx = m_cmbOutputDevice->findData(m_pendingOutputDevice);
    if (dIdx < 0) dIdx = m_cmbOutputDevice->findText(m_pendingOutputDevice, Qt::MatchContains);
    if (dIdx < 0 && m_cmbOutputDevice->count() > 0 && !m_pendingOutputDevice.isEmpty() && m_pendingOutputDevice != "auto") {
        m_cmbOutputDevice->addItem(m_pendingOutputDevice, m_pendingOutputDevice);
        dIdx = m_cmbOutputDevice->count() - 1;
    }
    if (dIdx >= 0) m_cmbOutputDevice->setCurrentIndex(dIdx);
    m_cmbSpeakerChannels->setCurrentText(QString::fromStdString(tx.getString("Audio", "SpeakerChannels", "Stereo (2.0 channels)")));
    m_chkExpandStereo->setChecked(tx.getBool("Audio", "ExpandStereo", false));

    m_chkNormalization->setChecked(tx.getBool("Audio", "Normalization", false));
    int nmIdx = m_cmbNormMethod->findData(QString::fromStdString(tx.getString("Audio", "NormMethod", "dynaudnorm")));
    m_cmbNormMethod->setCurrentIndex(nmIdx >= 0 ? nmIdx : 0);
    m_spnNormTargetPeak->setValue(tx.getDouble("Audio", "NormTargetPeak", 0.95));
    m_spnNormMaxGain->setValue(tx.getInt("Audio", "NormMaxGain", 10));

    m_chkEqualizerEnabled->setChecked(tx.getBool("Audio", "EqualizerEnabled", false));

    std::string bandsStr = tx.getString("Audio", "EqualizerBands", "0;0;0;0;0;0;0;0;0;0");
    std::stringstream ss(bandsStr);
    std::string token;
    int idx = 0;
    while (std::getline(ss, token, ';') && idx < 10) {
        try {
            int val = std::stoi(token);
            m_eqSliders[idx]->setValue(val);
        } catch (...) {
            m_eqSliders[idx]->setValue(0);
        }
        idx++;
    }

    m_spnAudioDelay->setValue(tx.getDouble("Audio", "AudioDelay", 0.0));
    m_chkPassThrough->setChecked(tx.getBool("Audio", "PassThrough", false));

    m_dirty = false;
}

void AudioPreferencesPage::saveTo(SettingsTransaction& tx) {
    QString devId = m_cmbOutputDevice->currentData().toString();
    if (devId.isEmpty()) devId = m_cmbOutputDevice->currentText();
    tx.setString("Audio", "OutputDevice", devId.toStdString());
    tx.setString("Audio", "SpeakerChannels", m_cmbSpeakerChannels->currentText().toStdString());
    tx.setBool("Audio", "ExpandStereo", m_chkExpandStereo->isChecked());

    tx.setBool("Audio", "Normalization", m_chkNormalization->isChecked());
    tx.setString("Audio", "NormMethod", m_cmbNormMethod->currentData().toString().toStdString());
    tx.setDouble("Audio", "NormTargetPeak", m_spnNormTargetPeak->value());
    tx.setInt("Audio", "NormMaxGain", m_spnNormMaxGain->value());

    tx.setBool("Audio", "EqualizerEnabled", m_chkEqualizerEnabled->isChecked());

    std::string bandsStr;
    for (size_t i = 0; i < m_eqSliders.size(); ++i) {
        if (i > 0) bandsStr += ";";
        bandsStr += std::to_string(m_eqSliders[i]->value());
    }
    tx.setString("Audio", "EqualizerBands", bandsStr);

    tx.setDouble("Audio", "AudioDelay", m_spnAudioDelay->value());
    tx.setBool("Audio", "PassThrough", m_chkPassThrough->isChecked());

    m_dirty = false;
}

void AudioPreferencesPage::resetToDefaults(SettingsTransaction& tx) {
    tx.setString("Audio", "OutputDevice", "auto");
    tx.setString("Audio", "SpeakerChannels", "Stereo (2.0 channels)");
    tx.setBool("Audio", "ExpandStereo", false);
    tx.setBool("Audio", "Normalization", false);
    tx.setString("Audio", "NormMethod", "dynaudnorm");
    tx.setDouble("Audio", "NormTargetPeak", 0.95);
    tx.setInt("Audio", "NormMaxGain", 10);
    tx.setBool("Audio", "EqualizerEnabled", false);
    tx.setString("Audio", "EqualizerBands", "0;0;0;0;0;0;0;0;0;0");
    tx.setDouble("Audio", "AudioDelay", 0.0);
    tx.setBool("Audio", "PassThrough", false);

    loadFrom(tx);
    markDirty();
}

bool AudioPreferencesPage::isDirty() const {
    return m_dirty;
}

} // namespace Jonaki
