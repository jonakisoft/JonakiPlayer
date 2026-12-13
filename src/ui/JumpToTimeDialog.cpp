#include "JumpToTimeDialog.h"
#include "../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace Jonaki {

static QString formatHms(double seconds) {
    if (seconds < 0.0) seconds = 0.0;
    int total = static_cast<int>(seconds);
    int h = total / 3600;
    int m = (total % 3600) / 60;
    int s = total % 60;
    return QString::asprintf("%02d:%02d:%02d", h, m, s);
}

JumpToTimeDialog::JumpToTimeDialog(double currentSec, double durationSec, double fps, QWidget* parent)
    : QDialog(parent)
    , m_currentSec(std::max(0.0, currentSec))
    , m_durationSec(std::max(0.0, durationSec))
    , m_fps(fps > 0.0 ? fps : 24.0)
    , m_targetSec(std::max(0.0, currentSec)) {
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        applyTheme(*m);
    }
}

void JumpToTimeDialog::setupUi() {
    setWindowTitle("Jump to Time (G)");
    setModal(true);
    setFixedSize(360, 195);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(8);

    m_lblDuration = new QLabel(
        QString("Current: %1   |   Duration: %2")
            .arg(formatHms(m_currentSec), m_durationSec > 0.0 ? formatHms(m_durationSec) : "--:--:--"),
        this);
    root->addWidget(m_lblDuration);

    auto* modeRow = new QHBoxLayout();
    m_rbTime = new QRadioButton("Time (HH:MM:SS or sec)", this);
    m_rbFrame = new QRadioButton("Frame #", this);
    m_rbTime->setChecked(true);
    modeRow->addWidget(m_rbTime);
    modeRow->addWidget(m_rbFrame);
    modeRow->addStretch();
    root->addLayout(modeRow);

    m_txtInput = new QLineEdit(formatHms(m_currentSec), this);
    m_txtInput->selectAll();
    root->addWidget(m_txtInput);

    connect(m_rbFrame, &QRadioButton::toggled, this, [this](bool isFrame) {
        if (isFrame) {
            int curFrame = static_cast<int>(std::llround(m_currentSec * m_fps));
            m_txtInput->setText(QString::number(curFrame));
        } else {
            m_txtInput->setText(formatHms(m_currentSec));
        }
        m_txtInput->selectAll();
        m_txtInput->setFocus();
    });

    auto* bumpRow = new QHBoxLayout();
    auto* btnM5 = new QPushButton("-5m", this);
    auto* btnM1 = new QPushButton("-1m", this);
    auto* btnP1 = new QPushButton("+1m", this);
    auto* btnP5 = new QPushButton("+5m", this);
    for (auto* b : {btnM5, btnM1, btnP1, btnP5}) bumpRow->addWidget(b);
    root->addLayout(bumpRow);

    connect(btnM5, &QPushButton::clicked, this, [this]() { bumpSeconds(-300.0); });
    connect(btnM1, &QPushButton::clicked, this, [this]() { bumpSeconds(-60.0); });
    connect(btnP1, &QPushButton::clicked, this, [this]() { bumpSeconds(+60.0); });
    connect(btnP5, &QPushButton::clicked, this, [this]() { bumpSeconds(+300.0); });

    m_lblError = new QLabel(this);
    m_lblError->setStyleSheet("color: #ff6666; font-size: 8.5pt;");
    m_lblError->setVisible(false);
    root->addWidget(m_lblError);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    auto* btnOk = new QPushButton("Jump", this);
    btnOk->setDefault(true);
    auto* btnCancel = new QPushButton("Cancel", this);
    connect(btnOk, &QPushButton::clicked, this, &JumpToTimeDialog::accept);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    btnRow->addWidget(btnOk);
    btnRow->addWidget(btnCancel);
    root->addLayout(btnRow);
}

void JumpToTimeDialog::bumpSeconds(double delta) {
    bool ok = false;
    double base = m_rbFrame->isChecked()
                      ? (m_txtInput->text().trimmed().toDouble(&ok) / m_fps)
                      : parseTimeExpression(m_txtInput->text(), &ok);
    if (!ok) base = m_currentSec;
    double next = std::max(0.0, base + delta);
    if (m_durationSec > 0.0) next = std::min(next, m_durationSec);
    if (m_rbFrame->isChecked()) {
        m_txtInput->setText(QString::number(static_cast<int>(std::llround(next * m_fps))));
    } else {
        m_txtInput->setText(formatHms(next));
    }
    m_lblError->setVisible(false);
}

double JumpToTimeDialog::parseTimeExpression(const QString& text, bool* ok) {
    QString s = text.trimmed();
    if (s.isEmpty()) {
        if (ok) *ok = false;
        return 0.0;
    }
    if (!s.contains(':')) {
        bool numOk = false;
        double sec = s.toDouble(&numOk);
        if (ok) *ok = numOk && sec >= 0.0;
        return numOk ? std::max(0.0, sec) : 0.0;
    }
    QStringList parts = s.split(':');
    if (parts.size() < 2 || parts.size() > 3) {
        if (ok) *ok = false;
        return 0.0;
    }
    double total = 0.0;
    for (const QString& part : parts) {
        bool partOk = false;
        double val = part.trimmed().toDouble(&partOk);
        if (!partOk || val < 0.0) {
            if (ok) *ok = false;
            return 0.0;
        }
        total = total * 60.0 + val;
    }
    if (ok) *ok = true;
    return total;
}

void JumpToTimeDialog::accept() {
    bool ok = false;
    double sec = 0.0;
    if (m_rbFrame->isChecked()) {
        int frame = m_txtInput->text().trimmed().toInt(&ok);
        if (ok && frame >= 0) {
            sec = static_cast<double>(frame) / m_fps;
        } else {
            ok = false;
        }
    } else {
        sec = parseTimeExpression(m_txtInput->text(), &ok);
    }

    if (!ok) {
        m_lblError->setText("Invalid format. Use HH:MM:SS, MM:SS, seconds, or frame number.");
        m_lblError->setVisible(true);
        m_txtInput->setFocus();
        return;
    }

    if (m_durationSec > 0.0) {
        sec = std::min(sec, m_durationSec);
    }
    m_targetSec = std::max(0.0, sec);
    QDialog::accept();
}

void JumpToTimeDialog::applyTheme(const SkinThemeModel& model) {
    const auto& p = model.palette;
    QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
    QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
    QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
    QString inputBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
    QString btnBg = p.buttonHoverBackground.isValid() ? p.buttonHoverBackground.name() : "#2a2a32";
    QString accent = p.accentColor.isValid() ? p.accentColor.name() : "#f0b414";

    setStyleSheet(QString(
        "QDialog { background: %1; color: %2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; } "
        "QLabel, QRadioButton { color: %2; } "
        "QLineEdit { background: %4; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px 6px; } "
        "QLineEdit:focus { border-color: %6; } "
        "QPushButton { background: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px 10px; } "
        "QPushButton:hover { border-color: %6; }"
    ).arg(bg, fg, border, inputBg, btnBg, accent));
}

} // namespace Jonaki
