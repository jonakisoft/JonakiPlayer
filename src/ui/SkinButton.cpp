#include "SkinButton.h"
#include "SkinRenderer.h"
#include <QPainter>
#include <QPainterPath>
#include <QEnterEvent>
#include <cmath>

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
    m_useVectorTheme = (model.id == "default_dark" || model.id == "classic_navy" || model.id == "clean_light");
    m_vecNormal = model.palette.buttonText.isValid() ? model.palette.buttonText : QColor(216, 216, 222);
    m_vecHover = model.palette.buttonHoverText.isValid() ? model.palette.buttonHoverText : Qt::white;
    m_vecAccent = model.palette.accentColor.isValid() ? model.palette.accentColor : QColor(240, 180, 20);
    m_vecPressed = m_vecAccent;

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
    InteractionState state = currentInteractionState();

    if (m_useVectorTheme && !m_primaryCmd.empty()) {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        if (m_drawHoverBackground) {
            QColor activeHover = m_customHoverBg.isValid() ? m_customHoverBg : m_hoverBg;
            QColor activePress = m_customPressedBg.isValid() ? m_customPressedBg : m_pressedBg;

            if (state == InteractionState::Hover || state == InteractionState::CheckedHover) {
                if (activeHover.isValid() && activeHover.alpha() > 0) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(activeHover);
                    if (m_sharpHoverRect) p.drawRect(rect());
                    else p.drawRoundedRect(rect().adjusted(2, 2, -2, -2), 4, 4);
                }
            } else if (state == InteractionState::Pressed || state == InteractionState::CheckedPressed) {
                if (activePress.isValid() && activePress.alpha() > 0) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(activePress);
                    if (m_sharpHoverRect) p.drawRect(rect());
                    else p.drawRoundedRect(rect().adjusted(2, 2, -2, -2), 4, 4);
                }
            }
        }

        if (paintVectorGlyph(p, state)) {
            return;
        }
    }

    if (m_hasSprites) {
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
                        if (m_sharpHoverRect) p.drawRect(rect());
                        else p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 3, 3);
                    }
                } else if (state == InteractionState::Pressed || state == InteractionState::CheckedPressed) {
                    if (activePress.isValid() && activePress.alpha() > 0) {
                        p.setPen(Qt::NoPen);
                        p.setBrush(activePress);
                        if (m_sharpHoverRect) p.drawRect(rect());
                        else p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 3, 3);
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

bool SkinButton::paintVectorGlyph(QPainter& p, InteractionState state) const {
    QColor fg = m_vecNormal;
    if (state == InteractionState::Disabled) {
        fg.setAlpha(95);
    } else if (state == InteractionState::Pressed || state == InteractionState::CheckedPressed) {
        fg = (m_primaryCmd == "CMD_CLOSE") ? Qt::white : m_vecPressed;
    } else if (state == InteractionState::CheckedNormal || state == InteractionState::CheckedHover) {
        fg = m_vecAccent;
    } else if (state == InteractionState::Hover) {
        fg = (m_primaryCmd == "CMD_CLOSE") ? Qt::white : m_vecHover;
    }

    const qreal cx = width() * 0.5;
    const qreal cy = height() * 0.5;

    if (m_primaryCmd == "CMD_PLAY") {
        QPainterPath path;
        path.moveTo(cx - 5.0, cy - 6.5);
        path.lineTo(cx + 6.5, cy);
        path.lineTo(cx - 5.0, cy + 6.5);
        path.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(path);
        return true;
    }
    if (m_primaryCmd == "CMD_PAUSE") {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(cx - 5.0, cy - 6.0, 3.4, 12.0), 1.0, 1.0);
        p.drawRoundedRect(QRectF(cx + 1.6, cy - 6.0, 3.4, 12.0), 1.0, 1.0);
        return true;
    }
    if (m_primaryCmd == "CMD_STOP") {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(cx - 5.0, cy - 5.0, 10.0, 10.0), 1.5, 1.5);
        return true;
    }
    if (m_primaryCmd == "CMD_PREV") {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawRoundedRect(QRectF(cx - 6.0, cy - 5.2, 2.2, 10.4), 0.7, 0.7);
        QPainterPath path;
        path.moveTo(cx + 5.5, cy - 5.2);
        path.lineTo(cx - 2.4, cy);
        path.lineTo(cx + 5.5, cy + 5.2);
        path.closeSubpath();
        p.drawPath(path);
        return true;
    }
    if (m_primaryCmd == "CMD_NEXT") {
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        QPainterPath path;
        path.moveTo(cx - 5.5, cy - 5.2);
        path.lineTo(cx + 2.4, cy);
        path.lineTo(cx - 5.5, cy + 5.2);
        path.closeSubpath();
        p.drawPath(path);
        p.drawRoundedRect(QRectF(cx + 3.8, cy - 5.2, 2.2, 10.4), 0.7, 0.7);
        return true;
    }
    if (m_primaryCmd == "CMD_OPEN") {
        // PotPlayer Eject/Open icon: crisp triangle over horizontal bar
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        QPainterPath path;
        path.moveTo(cx, cy - 5.8);
        path.lineTo(cx + 6.0, cy + 1.2);
        path.lineTo(cx - 6.0, cy + 1.2);
        path.closeSubpath();
        p.drawPath(path);
        p.drawRoundedRect(QRectF(cx - 6.0, cy + 3.2, 12.0, 2.2), 0.8, 0.8);
        return true;
    }
    if (m_primaryCmd == "CMD_MUTE") {
        // Crisp monochrome speaker cone + sound waves / mute cross
        QPainterPath speaker;
        speaker.moveTo(cx - 6.5, cy - 2.3);
        speaker.lineTo(cx - 3.6, cy - 2.3);
        speaker.lineTo(cx + 0.2, cy - 5.4);
        speaker.lineTo(cx + 0.2, cy + 5.4);
        speaker.lineTo(cx - 3.6, cy + 2.3);
        speaker.lineTo(cx - 6.5, cy + 2.3);
        speaker.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(speaker);

        QPen pen(fg, 1.35, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        if (isCheckable() && isChecked()) {
            QPen mutePen(QColor(225, 85, 85), 1.5, Qt::SolidLine, Qt::RoundCap);
            p.setPen(mutePen);
            p.drawLine(QPointF(cx + 2.5, cy - 2.6), QPointF(cx + 6.7, cy + 2.6));
            p.drawLine(QPointF(cx + 6.7, cy - 2.6), QPointF(cx + 2.5, cy + 2.6));
        } else {
            p.drawArc(QRectF(cx - 1.4, cy - 3.2, 5.4, 6.4), -48 * 16, 96 * 16);
            p.drawArc(QRectF(cx - 1.2, cy - 5.6, 8.6, 11.2), -48 * 16, 96 * 16);
        }
        return true;
    }
    if (m_primaryCmd == "CMD_CONTROL_BOX") {
        // Multi-tooth vector settings gear
        p.save();
        p.translate(cx, cy);
        QPainterPath gear;
        const int teeth = 8;
        const qreal rOuter = 7.4;
        const qreal rInner = 5.4;
        for (int i = 0; i < teeth; ++i) {
            qreal a0 = (i * 45.0 - 11.0) * 3.14159265 / 180.0;
            qreal a1 = (i * 45.0 + 11.0) * 3.14159265 / 180.0;
            qreal a2 = (i * 45.0 + 22.5 - 8.0) * 3.14159265 / 180.0;
            qreal a3 = (i * 45.0 + 22.5 + 8.0) * 3.14159265 / 180.0;
            QPointF p0(rOuter * std::cos(a0), rOuter * std::sin(a0));
            QPointF p1(rOuter * std::cos(a1), rOuter * std::sin(a1));
            QPointF p2(rInner * std::cos(a2), rInner * std::sin(a2));
            QPointF p3(rInner * std::cos(a3), rInner * std::sin(a3));
            if (i == 0) gear.moveTo(p0);
            else gear.lineTo(p0);
            gear.lineTo(p1);
            gear.lineTo(p2);
            gear.lineTo(p3);
        }
        gear.closeSubpath();
        QPainterPath hole;
        hole.addEllipse(QPointF(0, 0), 2.5, 2.5);
        gear = gear.subtracted(hole);
        p.setPen(Qt::NoPen);
        p.setBrush(fg);
        p.drawPath(gear);
        p.restore();
        return true;
    }
    if (m_primaryCmd == "CMD_PLAYLIST") {
        QPen pen(fg, 1.7, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(QPointF(cx - 6.0, cy - 4.2), QPointF(cx + 6.0, cy - 4.2));
        p.drawLine(QPointF(cx - 6.0, cy), QPointF(cx + 6.0, cy));
        p.drawLine(QPointF(cx - 6.0, cy + 4.2), QPointF(cx + 6.0, cy + 4.2));
        return true;
    }
    if (m_primaryCmd == "CMD_PIN") {
        p.save();
        p.translate(cx, cy);
        bool pinned = isCheckable() && isChecked();
        p.rotate(pinned ? 0.0 : -35.0);
        QPen pen(fg, 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(pinned ? QBrush(fg) : Qt::NoBrush);
        QPainterPath body;
        body.moveTo(-2.6, -4.5);
        body.lineTo(2.6, -4.5);
        body.lineTo(2.0, -0.5);
        body.lineTo(3.8, 1.6);
        body.lineTo(-3.8, 1.6);
        body.lineTo(-2.0, -0.5);
        body.closeSubpath();
        p.drawPath(body);
        p.drawLine(QPointF(0.0, 1.6), QPointF(0.0, 5.8));
        p.restore();
        return true;
    }
    if (m_primaryCmd == "CMD_MINIMIZE") {
        QPen pen(fg, 1.35, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(QPointF(cx - 4.8, cy + 0.5), QPointF(cx + 4.8, cy + 0.5));
        return true;
    }
    if (m_primaryCmd == "CMD_MAXIMIZE") {
        QPen pen(fg, 1.25, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        if (isCheckable() && isChecked()) {
            p.drawRect(QRectF(cx - 4.5, cy - 2.5, 7.0, 7.0));
            p.drawPolyline(QPolygonF({QPointF(cx - 2.5, cy - 2.5), QPointF(cx - 2.5, cy - 4.5), QPointF(cx + 4.5, cy - 4.5), QPointF(cx + 4.5, cy + 2.5), QPointF(cx + 2.5, cy + 2.5)}));
        } else {
            p.drawRect(QRectF(cx - 4.5, cy - 4.5, 9.0, 9.0));
        }
        return true;
    }
    if (m_primaryCmd == "CMD_FULLSCREEN") {
        QPen pen(fg, 1.25, Qt::SolidLine, Qt::RoundCap, Qt::MiterJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        // Four corner brackets
        const qreal d = 4.6;
        const qreal l = 3.0;
        // Top-left
        p.drawPolyline(QPolygonF({QPointF(cx - d, cy - d + l), QPointF(cx - d, cy - d), QPointF(cx - d + l, cy - d)}));
        // Top-right
        p.drawPolyline(QPolygonF({QPointF(cx + d - l, cy - d), QPointF(cx + d, cy - d), QPointF(cx + d, cy - d + l)}));
        // Bottom-left
        p.drawPolyline(QPolygonF({QPointF(cx - d, cy + d - l), QPointF(cx - d, cy + d), QPointF(cx - d + l, cy + d)}));
        // Bottom-right
        p.drawPolyline(QPolygonF({QPointF(cx + d - l, cy + d), QPointF(cx + d, cy + d), QPointF(cx + d, cy + d - l)}));
        return true;
    }
    if (m_primaryCmd == "CMD_CLOSE") {
        QPen pen(fg, 1.35, Qt::SolidLine, Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(QPointF(cx - 4.3, cy - 4.3), QPointF(cx + 4.3, cy + 4.3));
        p.drawLine(QPointF(cx + 4.3, cy - 4.3), QPointF(cx - 4.3, cy + 4.3));
        return true;
    }

    return false;
}

} // namespace Jonaki
