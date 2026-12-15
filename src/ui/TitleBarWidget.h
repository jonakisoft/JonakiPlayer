#pragma once

#include <QWidget>
#include <QLabel>
#include <QHBoxLayout>
#include "SkinThemeModel.h"
#include "SkinButton.h"

namespace Jonaki {

/**
 * @brief PotPlayer-style custom frameless title bar (exact 31px height).
 * Houses Main Menu button, title label, and system window buttons.
 */
class TitleBarWidget : public QWidget {
    Q_OBJECT

public:
    explicit TitleBarWidget(QWidget* parent = nullptr);

    void setTitleText(const QString& title);
    void setPinned(bool pinned);
    void setMaximized(bool maximized);
    void setTooltipsEnabled(bool enabled);
    void applyTheme(const SkinThemeModel& model);

    SkinButton* menuButton() const { return m_btnMainMenu; }
    SkinButton* pinButton() const { return m_btnPin; }
    SkinButton* minButton() const { return m_btnMin; }
    SkinButton* maxButton() const { return m_btnMax; }
    SkinButton* fullscreenButton() const { return m_btnFullscreen; }
    SkinButton* closeButton() const { return m_btnClose; }

signals:
    void mainMenuClicked();
    void minimizeClicked();
    void maximizeRestoreClicked();
    void fullscreenClicked();
    void closeClicked();
    void pinClicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QLabel* m_lblTitle = nullptr;
    SkinButton* m_btnMainMenu = nullptr;
    SkinButton* m_btnPin = nullptr;
    SkinButton* m_btnMin = nullptr;
    SkinButton* m_btnMax = nullptr;
    SkinButton* m_btnFullscreen = nullptr;
    SkinButton* m_btnClose = nullptr;
    bool m_tooltipsEnabled = true;

    ThemePalette m_palette;
    SpriteSlice m_bgSlice;
    QImage m_bgAtlas;
};

} // namespace Jonaki
