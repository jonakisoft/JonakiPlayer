#include "TitleBarWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWindow>
#include <QIcon>

namespace Jonaki {

TitleBarWidget::TitleBarWidget(QWidget* parent)
    : QWidget(parent) {
    setFixedHeight(31);
    setProperty("isTitleBarDraggable", true);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(5, 0, 8, 0);
    layout->setSpacing(4);

    // Main Menu Button (94x28) with Application Icon
    m_btnMainMenu = new SkinButton("Jonaki ▼", this);
    m_btnMainMenu->setCommandMapping("CMD_MAIN_MENU");
    m_btnMainMenu->setIcon(QIcon(":/icons/app_icon.png"));
    m_btnMainMenu->setIconSize(QSize(16, 16));
    m_btnMainMenu->setFixedSize(94, 28);
    m_btnMainMenu->setStyleSheet(
        "QPushButton { background: #26262a; color: #d0d0d0; border: 1px solid #3c3c40; font-family: Tahoma; font-size: 11px; font-weight: bold; border-radius: 2px; } "
        "QPushButton:hover { background: #323236; color: #ffffff; } "
        "QPushButton:pressed { background: #1c1c1e; }"
    );
    connect(m_btnMainMenu, &QPushButton::clicked, this, &TitleBarWidget::mainMenuClicked);
    layout->addWidget(m_btnMainMenu);
    layout->addSpacing(4);

    // Dynamic Title Label
    m_lblTitle = new QLabel(this);
    m_lblTitle->setStyleSheet("color: #a0a0a5; font-family: Tahoma; font-size: 11px;");
    m_lblTitle->setText("JonakiPlayer");
    m_lblTitle->setProperty("isTitleBarDraggable", true);
    layout->addWidget(m_lblTitle, 1);

    // Always on top / Pin Button
    m_btnPin = new SkinButton("📌", this);
    m_btnPin->setCommandMapping("CMD_PIN", {"CMD_PIN_WINDOW"});
    m_btnPin->setFixedSize(16, 16);
    m_btnPin->setStyleSheet(
        "QPushButton { background: transparent; color: #888888; border: none; font-size: 10px; } "
        "QPushButton:hover { color: #ffffff; }"
    );
    connect(m_btnPin, &QPushButton::clicked, this, &TitleBarWidget::pinClicked);
    layout->addWidget(m_btnPin);

    // Minimize Button
    m_btnMin = new SkinButton("─", this);
    m_btnMin->setCommandMapping("CMD_MINIMIZE", {"CMD_MIN_WINDOW"});
    m_btnMin->setFixedSize(16, 16);
    m_btnMin->setStyleSheet(
        "QPushButton { background: transparent; color: #a0a0a0; border: none; font-size: 10px; font-weight: bold; } "
        "QPushButton:hover { background: #38383c; color: #ffffff; }"
    );
    connect(m_btnMin, &QPushButton::clicked, this, &TitleBarWidget::minimizeClicked);
    layout->addWidget(m_btnMin);

    // Maximize/Restore Button
    m_btnMax = new SkinButton("▢", this);
    m_btnMax->setCommandMapping("CMD_MAXIMIZE", {"CMD_MAX_WINDOW", "CMD_RESTORE_WINDOW"});
    m_btnMax->setFixedSize(16, 16);
    m_btnMax->setStyleSheet(
        "QPushButton { background: transparent; color: #a0a0a0; border: none; font-size: 10px; } "
        "QPushButton:hover { background: #38383c; color: #ffffff; }"
    );
    connect(m_btnMax, &QPushButton::clicked, this, &TitleBarWidget::maximizeRestoreClicked);
    layout->addWidget(m_btnMax);

    // Close Button
    m_btnClose = new SkinButton("✕", this);
    m_btnClose->setCommandMapping("CMD_CLOSE", {"ID_APP_EXIT"});
    m_btnClose->setCustomHoverBackground(QColor(196, 43, 28));
    m_btnClose->setFixedSize(16, 16);
    m_btnClose->setStyleSheet(
        "QPushButton { background: transparent; color: #a0a0a0; border: none; font-size: 10px; } "
        "QPushButton:hover { background: #c42b1c; color: #ffffff; }"
    );
    connect(m_btnClose, &QPushButton::clicked, this, &TitleBarWidget::closeClicked);
    layout->addWidget(m_btnClose);
}

void TitleBarWidget::setTitleText(const QString& title) {
    if (m_lblTitle) {
        m_lblTitle->setText(title);
    }
}

void TitleBarWidget::applyTheme(const SkinThemeModel& model) {
    m_palette = model.palette;

    int barH = (model.windowChrome.titleBarHeight > 0) ? model.windowChrome.titleBarHeight : 31;
    setFixedHeight(barH);

    // Style Main Menu button
    if (m_btnMainMenu) {
        QString menuBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.name() : "#26262a";
        QString menuText = m_palette.titleBarText.isValid() ? m_palette.titleBarText.name() : "#d0d0d0";
        QString borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor.name() : "#3c3c40";
        QString hoverBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.lighter(115).name() : "#323236";
        QString pressBg = m_palette.buttonPressedBackground.isValid() ? m_palette.buttonPressedBackground.name() : "#1c1c1e";

        m_btnMainMenu->setStyleSheet(QString(
            "QPushButton { background: %1; color: %2; border: 1px solid %3; font-family: Tahoma; font-size: 11px; font-weight: bold; border-radius: 2px; } "
            "QPushButton:hover { background: %4; color: #ffffff; } "
            "QPushButton:pressed { background: %5; }"
        ).arg(menuBg, menuText, borderCol, hoverBg, pressBg));
    }

    // Style Title Label
    if (m_lblTitle) {
        QString textCol = m_palette.titleBarText.isValid() ? m_palette.titleBarText.name() : "#a0a0a5";
        m_lblTitle->setStyleSheet(QString("color: %1; font-family: Tahoma; font-size: 11px;").arg(textCol));
    }

    // Style Pin Button
    if (m_btnPin) {
        QString normalCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#888888";
        QString accentCol = m_palette.accentColor.isValid() ? m_palette.accentColor.name() : "#ffffff";
        m_btnPin->setStyleSheet(QString(
            "QPushButton { background: transparent; color: %1; border: none; font-size: 10px; } "
            "QPushButton:hover { color: %2; }"
        ).arg(normalCol, accentCol));
    }

    // Style Min and Max Buttons
    auto styleWinBtn = [this](QPushButton* btn) {
        if (!btn) return;
        QString normalCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#a0a0a0";
        QString hoverBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.name() : "#38383c";
        btn->setStyleSheet(QString(
            "QPushButton { background: transparent; color: %1; border: none; font-size: 10px; font-weight: bold; } "
            "QPushButton:hover { background: %2; color: #ffffff; }"
        ).arg(normalCol, hoverBg));
    };
    styleWinBtn(m_btnMin);
    styleWinBtn(m_btnMax);

    // Style Close Button
    if (m_btnClose) {
        QString normalCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#a0a0a0";
        m_btnClose->setStyleSheet(QString(
            "QPushButton { background: transparent; color: %1; border: none; font-size: 10px; } "
            "QPushButton:hover { background: #c42b1c; color: #ffffff; }"
        ).arg(normalCol));
    }

    // Apply model sprite frames to all SkinButtons
    if (m_btnMainMenu) m_btnMainMenu->applyTheme(model);
    if (m_btnPin) m_btnPin->applyTheme(model);
    if (m_btnMin) m_btnMin->applyTheme(model);
    if (m_btnMax) m_btnMax->applyTheme(model);
    if (m_btnClose) m_btnClose->applyTheme(model);

    update();
}

void TitleBarWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter p(this);

    QColor baseBg = m_palette.titleBarBackground.isValid() ? m_palette.titleBarBackground : QColor(36, 36, 38);
    QColor darkBg = baseBg.darker(120);

    QLinearGradient grad(0, 0, 0, height());
    grad.setColorAt(0.0, baseBg);
    grad.setColorAt(1.0, darkBg);
    p.fillRect(rect(), grad);

    // 1px top highlight and bottom separator
    QColor borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor : QColor(58, 58, 60);
    p.setPen(borderCol.lighter(110));
    p.drawLine(0, 0, width(), 0);
    p.setPen(borderCol.darker(110));
    p.drawLine(0, height() - 1, width(), height() - 1);
}

void TitleBarWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
#if !defined(Q_OS_WIN)
        if (window() && window()->windowHandle()) {
            window()->windowHandle()->startSystemMove();
        }
#endif
    }
    QWidget::mousePressEvent(event);
}

void TitleBarWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        emit maximizeRestoreClicked();
    }
}

} // namespace Jonaki
