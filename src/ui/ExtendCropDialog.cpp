#include "ExtendCropDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../settings/SettingsManager.h"
#include "../theme/ThemeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QLabel>

namespace Jonaki {

ExtendCropDialog::ExtendCropDialog(IPlaybackEngine* engine, QWidget* parent)
    : QDialog(parent), m_engine(engine) {
    if (m_engine) {
        m_initPreset = m_engine->getExtendCropPreset();
        m_engine->getCustomExtendCrop(m_initTop, m_initBottom, m_initLeft, m_initRight, m_initExtend);
    }
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        const auto& p = m->palette;
        QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
        QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
        QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
        setStyleSheet(QString("QDialog { background: %1; color: %2; } "
                              "QGroupBox { border: 1px solid %3; margin-top: 8px; padding-top: 8px; font-weight: 600; color: %2; } "
                              "QLabel, QRadioButton { color: %2; }")
                          .arg(bg, fg, border));
    }
}

void ExtendCropDialog::setupUi() {
    setWindowTitle("Extend / Crop Video (Ctrl+Shift+Q)");
    resize(420, 320);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    auto* grpPreset = new QGroupBox("Preset Ratio / Framing", this);
    auto* fPreset = new QFormLayout(grpPreset);
    m_cmbPreset = new QComboBox(grpPreset);
    m_cmbPreset->addItems({
        "Off", "4:3 Crop", "16:10 Crop", "16:9 Crop", "1.85:1 Crop", "2.35:1 Cinema Crop",
        "16:9 Expand", "16:10 Expand", "4:3 Expand", "1.85:1 Expand", "2.35:1 Expand", "Custom"
    });
    if (m_engine) {
        int idx = m_cmbPreset->findText(QString::fromStdString(m_engine->getExtendCropPreset()));
        if (idx >= 0) m_cmbPreset->setCurrentIndex(idx);
    }
    fPreset->addRow("Preset Mode:", m_cmbPreset);
    root->addWidget(grpPreset);

    auto* grpCustom = new QGroupBox("Custom Pixel Margins (applied when Mode = Custom)", this);
    auto* vCustom = new QVBoxLayout(grpCustom);

    auto* modeRow = new QHBoxLayout();
    m_radCrop = new QRadioButton("Crop (Trim pixels)", grpCustom);
    m_radExtend = new QRadioButton("Extend / Pad (Add black margins)", grpCustom);
    bool extendMode = false;
    int top = 0, bottom = 0, left = 0, right = 0;
    if (m_engine) m_engine->getCustomExtendCrop(top, bottom, left, right, extendMode);
    m_radExtend->setChecked(extendMode);
    m_radCrop->setChecked(!extendMode);
    modeRow->addWidget(m_radCrop);
    modeRow->addWidget(m_radExtend);
    vCustom->addLayout(modeRow);

    auto makeSpin = [this](int val) {
        auto* sp = new QSpinBox(this);
        sp->setRange(0, 1080);
        sp->setSingleStep(4);
        sp->setSuffix(" px");
        sp->setValue(val);
        return sp;
    };
    m_spnTop = makeSpin(top);
    m_spnBottom = makeSpin(bottom);
    m_spnLeft = makeSpin(left);
    m_spnRight = makeSpin(right);

    auto* fMargins = new QFormLayout();
    fMargins->addRow("Top:", m_spnTop);
    fMargins->addRow("Bottom:", m_spnBottom);
    fMargins->addRow("Left:", m_spnLeft);
    fMargins->addRow("Right:", m_spnRight);
    vCustom->addLayout(fMargins);
    root->addWidget(grpCustom);

    auto* btnRow = new QHBoxLayout();
    auto* btnReset = new QPushButton("Reset Off", this);
    auto* btnApply = new QPushButton("Apply", this);
    auto* btnOk = new QPushButton("OK", this);
    auto* btnCancel = new QPushButton("Cancel", this);
    btnRow->addWidget(btnReset);
    btnRow->addStretch();
    btnRow->addWidget(btnApply);
    btnRow->addWidget(btnOk);
    btnRow->addWidget(btnCancel);
    root->addLayout(btnRow);

    auto markCustom = [this]() {
        if (m_spnTop->value() > 0 || m_spnBottom->value() > 0 || m_spnLeft->value() > 0 || m_spnRight->value() > 0) {
            m_cmbPreset->blockSignals(true);
            m_cmbPreset->setCurrentText("Custom");
            m_cmbPreset->blockSignals(false);
        }
    };
    connect(m_spnTop, &QSpinBox::valueChanged, this, markCustom);
    connect(m_spnBottom, &QSpinBox::valueChanged, this, markCustom);
    connect(m_spnLeft, &QSpinBox::valueChanged, this, markCustom);
    connect(m_spnRight, &QSpinBox::valueChanged, this, markCustom);

    connect(btnReset, &QPushButton::clicked, this, [this]() {
        m_spnTop->setValue(0);
        m_spnBottom->setValue(0);
        m_spnLeft->setValue(0);
        m_spnRight->setValue(0);
        m_cmbPreset->setCurrentText("Off");
        applyCurrent();
    });
    connect(btnApply, &QPushButton::clicked, this, &ExtendCropDialog::applyCurrent);
    connect(btnOk, &QPushButton::clicked, this, [this]() {
        applyCurrent();
        accept();
    });
    connect(btnCancel, &QPushButton::clicked, this, &ExtendCropDialog::reject);
}

void ExtendCropDialog::reject() {
    if (m_engine) {
        if (m_initPreset == "Custom") {
            m_engine->setCustomExtendCrop(m_initTop, m_initBottom, m_initLeft, m_initRight, m_initExtend);
        } else {
            m_engine->setExtendCropPreset(m_initPreset);
        }
    }
    auto& sm = SettingsManager::instance();
    sm.setString("Video", "ExtendCropPreset", m_initPreset);
    sm.setInt("Video", "CropTop", m_initTop);
    sm.setInt("Video", "CropBottom", m_initBottom);
    sm.setInt("Video", "CropLeft", m_initLeft);
    sm.setInt("Video", "CropRight", m_initRight);
    sm.setBool("Video", "CropExtendMode", m_initExtend);
    QDialog::reject();
}

void ExtendCropDialog::applyCurrent() {
    QString preset = m_cmbPreset->currentText();
    auto& sm = SettingsManager::instance();
    sm.setString("Video", "ExtendCropPreset", preset.toStdString());
    sm.setInt("Video", "CropTop", m_spnTop->value());
    sm.setInt("Video", "CropBottom", m_spnBottom->value());
    sm.setInt("Video", "CropLeft", m_spnLeft->value());
    sm.setInt("Video", "CropRight", m_spnRight->value());
    sm.setBool("Video", "CropExtendMode", m_radExtend->isChecked());
    if (!m_engine) return;
    if (preset == "Custom") {
        m_engine->setCustomExtendCrop(m_spnTop->value(), m_spnBottom->value(),
                                      m_spnLeft->value(), m_spnRight->value(),
                                      m_radExtend->isChecked());
    } else {
        m_engine->setExtendCropPreset(preset.toStdString());
    }
    m_engine->showOsdMessage("Extend / Crop: " + preset.toStdString());
}

} // namespace Jonaki
