#include "SkinButton.h"
#include "SkinRenderer.h"
#include <QPainter>
#include <QEnterEvent>

namespace Jonaki {

SkinButton::SkinButton(QWidget* parent)
    : QPushButton(parent) {
}

SkinButton::SkinButton(const QString& fallbackText, QWidget* parent)
    : QPushButton(fallbackText, parent) {
}

void SkinButton::setCommandMapping(const std::string& primaryCmd, const std::vector<std::string>& aliases) {
    m_primaryCmd = primaryCmd;
    m_aliases = aliases;
}

void SkinButton::applyTheme(const SkinThemeModel& model) {
    m_hasSprites = false;
    m_pixNormal = QPixmap();
    m_pixHover = QPixmap();
    m_pixPressed = QPixmap();
    m_pixDisabled = QPixmap();
    m_pixCheckedNormal = QPixmap();
    m_pixCheckedHover = QPixmap();
    m_pixCheckedPressed = QPixmap();

    m_hoverBg = model.palette.buttonHoverBackground;
    m_pressedBg = model.palette.buttonPressedBackground;

    const ControlDefinition* ctrl = nullptr;
    if (!m_primaryCmd.empty()) {
        ctrl = model.findControlByCommand(m_primaryCmd);
        if (!ctrl) {
            ctrl = model.findControl(m_primaryCmd);
        }
    }
    if (!ctrl) {
        for (const auto& alias : m_aliases) {
            ctrl = model.findControlByCommand(alias);
            if (!ctrl) {
                ctrl = model.findControl(alias);
            }
            if (ctrl) break;
        }
    }

    if (ctrl && ctrl->stateFrames.hasState(InteractionState::Normal)) {
        // Ensure SkinRenderer is in sync with model
        if (!SkinRenderer::instance().themeModel() || SkinRenderer::instance().themeModel().get() != &model) {
            SkinRenderer::instance().setThemeModel(std::make_shared<SkinThemeModel>(model));
        }

        QSize targetSz;
        SpriteSlice normalSlice = ctrl->stateFrames.getSlice(InteractionState::Normal);
        if (normalSlice.patchMode != PatchMode::SingleSlice) {
            targetSz = size();
        }

        m_pixNormal = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::Normal, targetSz);
        m_pixHover = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::Hover, targetSz);
        m_pixPressed = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::Pressed, targetSz);
        m_pixDisabled = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::Disabled, targetSz);

        if (ctrl->stateFrames.hasState(InteractionState::CheckedNormal)) {
            m_pixCheckedNormal = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::CheckedNormal, targetSz);
            m_pixCheckedHover = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::CheckedHover, targetSz);
            m_pixCheckedPressed = SkinRenderer::instance().renderControl(ctrl->id, InteractionState::CheckedPressed, targetSz);
        }

        if (!m_pixNormal.isNull()) {
            m_hasSprites = true;
        }
    }

    update();
}

InteractionState SkinButton::currentInteractionState() const {
    if (!isEnabled()) {
        return InteractionState::Disabled;
    }
    if (isDown()) {
        return (isCheckable() && isChecked()) ? InteractionState::CheckedPressed : InteractionState::Pressed;
    }
    if (m_isHovered || underMouse()) {
        return (isCheckable() && isChecked()) ? InteractionState::CheckedHover : InteractionState::Hover;
    }
    return (isCheckable() && isChecked()) ? InteractionState::CheckedNormal : InteractionState::Normal;
}

QPixmap SkinButton::spriteForState(InteractionState state) const {
    switch (state) {
        case InteractionState::Disabled:
            if (!m_pixDisabled.isNull()) return m_pixDisabled;
            break;
        case InteractionState::Pressed:
            if (!m_pixPressed.isNull()) return m_pixPressed;
            break;
        case InteractionState::Hover:
            if (!m_pixHover.isNull()) return m_pixHover;
            break;
        case InteractionState::CheckedPressed:
            if (!m_pixCheckedPressed.isNull()) return m_pixCheckedPressed;
            if (!m_pixPressed.isNull()) return m_pixPressed;
            break;
        case InteractionState::CheckedHover:
            if (!m_pixCheckedHover.isNull()) return m_pixCheckedHover;
            if (!m_pixHover.isNull()) return m_pixHover;
            break;
        case InteractionState::CheckedNormal:
            if (!m_pixCheckedNormal.isNull()) return m_pixCheckedNormal;
            break;
        case InteractionState::Normal:
        default:
            break;
    }
    return m_pixNormal;
}

void SkinButton::enterEvent(QEnterEvent* event) {
    m_isHovered = true;
    update();
    QPushButton::enterEvent(event);
}

void SkinButton::leaveEvent(QEvent* event) {
    m_isHovered = false;
    update();
    QPushButton::leaveEvent(event);
}

void SkinButton::paintEvent(QPaintEvent* event) {
    if (m_hasSprites) {
        InteractionState state = currentInteractionState();
        QPixmap pix = spriteForState(state);
        if (!pix.isNull()) {
            QPainter p(this);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.setRenderHint(QPainter::Antialiasing, true);

            if (m_drawHoverBackground) {
                QColor activeHover = m_customHoverBg.isValid() ? m_customHoverBg : m_hoverBg;
                QColor activePress = m_customPressedBg.isValid() ? m_customPressedBg : m_pressedBg;

                if (state == InteractionState::Hover || state == InteractionState::CheckedHover) {
                    if (activeHover.isValid() && activeHover.alpha() > 0) {
                        p.setPen(Qt::NoPen);
                        p.setBrush(activeHover);
                        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 3, 3);
                    }
                } else if (state == InteractionState::Pressed || state == InteractionState::CheckedPressed) {
                    if (activePress.isValid() && activePress.alpha() > 0) {
                        p.setPen(Qt::NoPen);
                        p.setBrush(activePress);
                        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 3, 3);
                    }
                }
            }

            int x = (width() - pix.width()) / 2;
            int y = (height() - pix.height()) / 2;
            p.drawPixmap(x, y, pix);
            return;
        }
    }

    QPushButton::paintEvent(event);
}

} // namespace Jonaki
