#pragma once

#include <QPushButton>
#include <QPixmap>
#include <QColor>
#include <string>
#include <vector>

#include "SkinThemeModel.h"

namespace Jonaki {

/**
 * @brief High-fidelity skinnable button widget for JonakiPlayer.
 *
 * Renders multi-state sprite frames (Normal, Hover, Pressed, Disabled, Checked)
 * from the active SkinThemeModel atlas. If no sprite is mapped, seamlessly
 * falls back to standard styled QPushButton with CSS and text glyphs.
 */
class SkinButton : public QPushButton {
    Q_OBJECT

public:
    explicit SkinButton(QWidget* parent = nullptr);
    explicit SkinButton(const QString& fallbackText, QWidget* parent = nullptr);

    void setCommandMapping(const std::string& primaryCmd, const std::vector<std::string>& aliases = {});
    const std::string& primaryCommand() const { return m_primaryCmd; }
    const std::vector<std::string>& aliases() const { return m_aliases; }

    void applyTheme(const SkinThemeModel& model);

    bool hasSprites() const { return m_hasSprites; }
    InteractionState currentInteractionState() const;
    QPixmap spriteForState(InteractionState state) const;

    void setCustomHoverBackground(const QColor& color) { m_customHoverBg = color; }
    void setCustomPressedBackground(const QColor& color) { m_customPressedBg = color; }
    void setDrawHoverBackground(bool enable) { m_drawHoverBackground = enable; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    std::string m_primaryCmd;
    std::vector<std::string> m_aliases;

    bool m_hasSprites{false};
    bool m_isHovered{false};
    bool m_drawHoverBackground{true};

    QColor m_hoverBg;
    QColor m_pressedBg;
    QColor m_customHoverBg;
    QColor m_customPressedBg;

    QPixmap m_pixNormal;
    QPixmap m_pixHover;
    QPixmap m_pixPressed;
    QPixmap m_pixDisabled;
    QPixmap m_pixCheckedNormal;
    QPixmap m_pixCheckedHover;
    QPixmap m_pixCheckedPressed;
};

} // namespace Jonaki
