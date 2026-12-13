#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QLabel>
#include <QRadioButton>
#include "SkinThemeModel.h"

namespace Jonaki {

class JumpToTimeDialog : public QDialog {
    Q_OBJECT

public:
    explicit JumpToTimeDialog(double currentSec, double durationSec, double fps = 0.0, QWidget* parent = nullptr);

    double targetSeconds() const { return m_targetSec; }
    static double parseTimeExpression(const QString& text, bool* ok = nullptr);

private:
    void setupUi();
    void applyTheme(const SkinThemeModel& model);
    void bumpSeconds(double delta);
    void accept() override;

    double m_currentSec = 0.0;
    double m_durationSec = 0.0;
    double m_fps = 0.0;
    double m_targetSec = 0.0;

    QLineEdit* m_txtInput = nullptr;
    QRadioButton* m_rbTime = nullptr;
    QRadioButton* m_rbFrame = nullptr;
    QLabel* m_lblError = nullptr;
    QLabel* m_lblDuration = nullptr;
};

} // namespace Jonaki
