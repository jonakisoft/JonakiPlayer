#pragma once

#include <QDialog>
#include <QComboBox>
#include <QRadioButton>
#include <QSpinBox>

namespace Jonaki {

class IPlaybackEngine;

/**
 * @brief Clean-room Custom Extend / Crop Video Margins dialog (Ctrl+Shift+Q).
 */
class ExtendCropDialog : public QDialog {
    Q_OBJECT

public:
    explicit ExtendCropDialog(IPlaybackEngine* engine, QWidget* parent = nullptr);

public slots:
    void reject() override;

private:
    void setupUi();
    void applyCurrent();

    IPlaybackEngine* m_engine = nullptr;
    QComboBox* m_cmbPreset = nullptr;
    QRadioButton* m_radCrop = nullptr;
    QRadioButton* m_radExtend = nullptr;
    QSpinBox* m_spnTop = nullptr;
    QSpinBox* m_spnBottom = nullptr;
    QSpinBox* m_spnLeft = nullptr;
    QSpinBox* m_spnRight = nullptr;

    std::string m_initPreset{"Off"};
    int m_initTop{0}, m_initBottom{0}, m_initLeft{0}, m_initRight{0};
    bool m_initExtend{false};
};

} // namespace Jonaki
