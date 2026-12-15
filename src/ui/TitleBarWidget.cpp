#include "TitleBarWidget.h"
#include "NinePatchRenderer.h"
#include "../platform/PlatformWindowHelper.h"
#include <QPainter>
#include <QMouseEvent>
#include <QIcon>
#include <QFrame>

namespace Jonaki {

TitleBarWidget::TitleBarWidget(QWidget* parent)
    : QWidget(parent) {
    setFixedHeight(31);
    setProperty("isTitleBarDraggable", true);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Flat PotPlayer-style Main Menu Button
    m_btnMainMenu = new SkinButton("Jonaki  ⌄", this);
    m_btnMainMenu->setCommandMapping("CMD_MAIN_MENU");
    m_btnMainMenu->setIcon(QIcon(":/icons/app_icon.png"));
    m_btnMainMenu->setIconSize(QSize(15, 15));
    m_btnMainMenu->setFixedSize(96, 30);
    m_btnMainMenu->setFlat(true);
    m_btnMainMenu->setFocusPolicy(Qt::NoFocus);
    m_btnMainMenu->setToolTip("Main Menu");
    m_btnMainMenu->setStyleSheet(
        "QPushButton { background: transparent; color: #dcdce2; border: none; border-right: 1px solid #2c2c32; font-family: 'Segoe UI', sans-serif; font-size: 9pt; font-weight: 600; padding: 0 8px; } "
        "QPushButton:hover { background: rgba(255,255,255,14); color: #ffffff; } "
        "QPushButton:pressed { background: rgba(255,255,255,8); }"
    );
    connect(m_btnMainMenu, &QPushButton::clicked, this, &TitleBarWidget::mainMenuClicked);
    layout->addWidget(m_btnMainMenu);
    layout->addSpacing(8);

    // Dynamic Title Label
    m_lblTitle = new QLabel(this);
    m_lblTitle->setStyleSheet("color: #9e9ea6; font-family: 'Segoe UI', sans-serif; font-size: 9pt; background: transparent;");
    m_lblTitle->setText("JonakiPlayer");
    m_lblTitle->setProperty("isTitleBarDraggable", true);
    layout->addWidget(m_lblTitle, 1);

    auto makeCapBtn = [this](const char* cmd, const std::vector<std::string>& aliases, const QString& tip) {
        auto* btn = new SkinButton(this);
        btn->setCommandMapping(cmd, aliases);
        btn->setFixedSize(28, 30);
        btn->setSharpHoverRect(true);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setToolTip(tip);
        return btn;
    };

    // Always on top / Pin Button
    m_btnPin = makeCapBtn("CMD_PIN", {"CMD_PIN_WINDOW"}, "Always on Top (Ctrl+T)");
    m_btnPin->setCheckable(true);
    connect(m_btnPin, &QPushButton::clicked, this, &TitleBarWidget::pinClicked);
    layout->addWidget(m_btnPin);

    // Minimize Button
    m_btnMin = makeCapBtn("CMD_MINIMIZE", {"CMD_MIN_WINDOW"}, "Minimize");
    connect(m_btnMin, &QPushButton::clicked, this, &TitleBarWidget::minimizeClicked);
    layout->addWidget(m_btnMin);

    // Maximize/Restore Button
    m_btnMax = makeCapBtn("CMD_MAXIMIZE", {"CMD_MAX_WINDOW", "CMD_RESTORE_WINDOW"}, "Maximize / Restore");
    m_btnMax->setCheckable(true);
    connect(m_btnMax, &QPushButton::clicked, this, &TitleBarWidget::maximizeRestoreClicked);
    layout->addWidget(m_btnMax);

    // Fullscreen Button (PotPlayer parity)
    m_btnFullscreen = makeCapBtn("CMD_FULLSCREEN", {"CMD_FULL_WINDOW"}, "Fullscreen (Enter)");
    connect(m_btnFullscreen, &QPushButton::clicked, this, &TitleBarWidget::fullscreenClicked);
    layout->addWidget(m_btnFullscreen);

    // Close Button
    m_btnClose = makeCapBtn("CMD_CLOSE", {"ID_APP_EXIT"}, "Close");
    m_btnClose->setFixedSize(32, 30);
    m_btnClose->setCustomHoverBackground(QColor(232, 17, 35));
    m_btnClose->setCustomPressedBackground(QColor(180, 14, 28));
    connect(m_btnClose, &QPushButton::clicked, this, &TitleBarWidget::closeClicked);
    layout->addWidget(m_btnClose);

    const QList<QWidget*> tipWidgets = {m_btnMainMenu, m_btnPin, m_btnMin, m_btnMax, m_btnFullscreen, m_btnClose};
    for (QWidget* w : tipWidgets) {
        if (w) w->installEventFilter(this);
    }
}

void TitleBarWidget::setTooltipsEnabled(bool enabled) {
    m_tooltipsEnabled = enabled;
}

bool TitleBarWidget::eventFilter(QObject* watched, QEvent* event) {
    if (!m_tooltipsEnabled && event->type() == QEvent::ToolTip) {
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void TitleBarWidget::setTitleText(const QString& title) {
    if (m_lblTitle) {
        m_lblTitle->setText(title);
    }
}

void TitleBarWidget::setPinned(bool pinned) {
    if (m_btnPin) {
        m_btnPin->setChecked(pinned);
        m_btnPin->update();
    }
}

void TitleBarWidget::setMaximized(bool maximized) {
    if (m_btnMax) {
        m_btnMax->setChecked(maximized);
        m_btnMax->update();
    }
}

void TitleBarWidget::applyTheme(const SkinThemeModel& model) {
    m_palette = model.palette;

    int barH = (model.windowChrome.titleBarHeight > 0) ? model.windowChrome.titleBarHeight : 31;
    setFixedHeight(barH);

    const bool isLight = m_palette.titleBarBackground.isValid() && m_palette.titleBarBackground.lightness() > 140;
    const QString borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor.name() : "#2c2c32";
    const QString menuText = m_palette.titleBarText.isValid() ? m_palette.titleBarText.name() : "#dcdce2";
    const QString hoverFill = isLight ? "rgba(0,0,0,18)" : "rgba(255,255,255,14)";
    const QString pressFill = isLight ? "rgba(0,0,0,30)" : "rgba(255,255,255,8)";

    if (m_btnMainMenu) {
        m_btnMainMenu->setStyleSheet(QString(
            "QPushButton { background: transparent; color: %1; border: none; border-right: 1px solid %2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; font-weight: 600; padding: 0 8px; } "
            "QPushButton:hover { background: %3; } "
            "QPushButton:pressed { background: %4; }"
        ).arg(menuText, borderCol, hoverFill, pressFill));
    }

    if (m_lblTitle) {
        QString textCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#9e9ea6";
        m_lblTitle->setStyleSheet(QString("color: %1; font-family: 'Segoe UI', sans-serif; font-size: 9pt; background: transparent;").arg(textCol));
    }

    if (m_btnMainMenu) m_btnMainMenu->applyTheme(model);
    if (m_btnPin) m_btnPin->applyTheme(model);
    if (m_btnMin) m_btnMin->applyTheme(model);
    if (m_btnMax) m_btnMax->applyTheme(model);
    if (m_btnFullscreen) m_btnFullscreen->applyTheme(model);
    if (m_btnClose) {
        m_btnClose->setCustomHoverBackground(QColor(232, 17, 35));
        m_btnClose->setCustomPressedBackground(QColor(180, 14, 28));
        m_btnClose->applyTheme(model);
    }

    m_bgSlice = SpriteSlice();
    m_bgAtlas = QImage();
    if (const auto* topCtrl = model.findControlByCommand("CMD_TOP_CTRL")) {
        if (topCtrl->backgroundSlice.isValid()) {
            if (const QImage* atlas = model.getAtlas(topCtrl->backgroundSlice.assetId)) {
                m_bgSlice = topCtrl->backgroundSlice;
                m_bgAtlas = *atlas;
            }
        }
    }

    update();
}

void TitleBarWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter p(this);

    if (m_bgSlice.isValid() && !m_bgAtlas.isNull()) {
        QImage rendered = NinePatchRenderer::renderToImage(m_bgAtlas, m_bgSlice, size());
        if (!rendered.isNull()) {
            p.drawImage(0, 0, rendered);
            return;
        }
    }

    QColor baseBg = m_palette.titleBarBackground.isValid() ? m_palette.titleBarBackground : QColor(30, 30, 34);
    p.fillRect(rect(), baseBg);

    // Subtle bottom hairline separator matching PotPlayer chrome
    QColor borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor : QColor(44, 44, 50);
    p.setPen(borderCol);
    p.drawLine(0, height() - 1, width(), height() - 1);
}

void TitleBarWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        PlatformWindowHelper::startSystemMove(window());
    }
    QWidget::mousePressEvent(event);
}

void TitleBarWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        emit maximizeRestoreClicked();
    }
}

} // namespace Jonaki
