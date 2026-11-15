#include "PlayPauseOverlayWidget.h"
#include "NinePatchRenderer.h"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>

namespace Jonaki {

PlayPauseOverlayWidget::PlayPauseOverlayWidget(QWidget* parent)
    : QWidget(parent) {
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setAttribute(Qt::WA_TranslucentBackground, true);
    hide();

    m_animTimer.setInterval(16); // ~60 fps
    connect(&m_animTimer, &QTimer::timeout, this, &PlayPauseOverlayWidget::onAnimationTick);
}

PlayPauseOverlayWidget::~PlayPauseOverlayWidget() {
    stopAndHide();
}

void PlayPauseOverlayWidget::setAnimationSpec(const OverlayAnimationSpec& spec) {
    m_spec = spec;
}

void PlayPauseOverlayWidget::setSkinModel(std::shared_ptr<SkinThemeModel> model) {
    m_model = std::move(model);
    if (m_model && m_model->overlayAnimation.totalDurationMs() > 0) {
        m_spec = m_model->overlayAnimation;
    }
}

void PlayPauseOverlayWidget::triggerPlay() {
    startAnimation(OverlayIcon::Play);
}

void PlayPauseOverlayWidget::triggerPause() {
    startAnimation(OverlayIcon::Pause);
}

void PlayPauseOverlayWidget::stopAndHide() {
    m_animTimer.stop();
    m_state = OverlayState::Hidden;
    m_icon = OverlayIcon::None;
    m_currentOpacity = 0.0;
    hide();
    update();
}

void PlayPauseOverlayWidget::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    if (m_state != OverlayState::Hidden) {
        m_animTimer.stop();
        m_state = OverlayState::Hidden;
        m_currentOpacity = 0.0;
    }
}

void PlayPauseOverlayWidget::startAnimation(OverlayIcon icon) {
    m_icon = icon;

    // Retrigger handling: if already active in FadeIn or Hold, reset hold timer smoothly
    if (m_state == OverlayState::FadeIn || m_state == OverlayState::Hold) {
        m_state = OverlayState::Hold;
        m_stageTimer.restart();
    } else {
        // Start Fade In
        m_state = OverlayState::FadeIn;
        m_currentOpacity = 0.0;
        m_stageTimer.restart();
    }

    if (!m_animTimer.isActive()) {
        m_animTimer.start();
    }

    show();
    raise();
    update();
}

void PlayPauseOverlayWidget::onAnimationTick() {
    qint64 elapsed = m_stageTimer.elapsed();

    switch (m_state) {
        case OverlayState::FadeIn: {
            int duration = std::max(1, m_spec.fadeInDurationMs);
            qreal progress = static_cast<qreal>(elapsed) / duration;
            if (progress >= 1.0) {
                m_currentOpacity = m_spec.maxOpacity;
                m_state = OverlayState::Hold;
                m_stageTimer.restart();
            } else {
                m_currentOpacity = progress * m_spec.maxOpacity;
            }
            update();
            break;
        }
        case OverlayState::Hold: {
            int duration = std::max(1, m_spec.holdDurationMs);
            m_currentOpacity = m_spec.maxOpacity;
            if (elapsed >= duration) {
                m_state = OverlayState::FadeOut;
                m_stageTimer.restart();
            }
            break;
        }
        case OverlayState::FadeOut: {
            int duration = std::max(1, m_spec.fadeOutDurationMs);
            qreal progress = static_cast<qreal>(elapsed) / duration;
            if (progress >= 1.0) {
                stopAndHide();
            } else {
                m_currentOpacity = (1.0 - progress) * m_spec.maxOpacity;
                update();
            }
            break;
        }
        case OverlayState::Hidden:
        default:
            stopAndHide();
            break;
    }
}

void PlayPauseOverlayWidget::paintEvent(QPaintEvent* /*event*/) {
    if (m_state == OverlayState::Hidden || m_currentOpacity <= 0.0 || m_icon == OverlayIcon::None) {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setOpacity(m_currentOpacity);

    // Determine sprite
    const SpriteSlice* slice = nullptr;
    if (m_icon == OverlayIcon::Play && m_spec.playSprite.isValid()) {
        slice = &m_spec.playSprite;
    } else if (m_icon == OverlayIcon::Pause && m_spec.pauseSprite.isValid()) {
        slice = &m_spec.pauseSprite;
    }

    const QImage* atlas = nullptr;
    if (slice && m_model) {
        atlas = m_model->getAtlas(slice->assetId);
    }

    int centerX = width() / 2;
    int centerY = height() / 2;

    if (slice && atlas && !atlas->isNull()) {
        int iconW = slice->sourceRect.width();
        int iconH = slice->sourceRect.height();
        QRect dstRect(centerX - iconW / 2, centerY - iconH / 2, iconW, iconH);
        NinePatchRenderer::renderSlice(&painter, *atlas, *slice, dstRect);
    } else {
        // Clean-room procedural fallback badge
        int badgeSize = 80;
        QRect badgeRect(centerX - badgeSize / 2, centerY - badgeSize / 2, badgeSize, badgeSize);

        // Dark translucent circle background
        painter.setBrush(QColor(0, 0, 0, 160));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(badgeRect);

        // White icon geometry
        painter.setBrush(Qt::white);
        if (m_icon == OverlayIcon::Play) {
            QPolygonF triangle;
            triangle << QPointF(centerX - 10, centerY - 18)
                     << QPointF(centerX + 18, centerY)
                     << QPointF(centerX - 10, centerY + 18);
            painter.drawPolygon(triangle);
        } else if (m_icon == OverlayIcon::Pause) {
            painter.drawRect(centerX - 14, centerY - 16, 9, 32);
            painter.drawRect(centerX + 5, centerY - 16, 9, 32);
        }
    }
}

} // namespace Jonaki
