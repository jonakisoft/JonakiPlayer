#pragma once

#include "SkinThemeModel.h"
#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QPainter>

namespace Jonaki {

/**
 * @brief Centered playback-state overlay widget displaying animated Play/Pause badges.
 *
 * Implements non-blocking 3-stage animation (Fade In, Hold, Fade Out) with smooth
 * state retriggering and safe shutdown cancellation.
 */
class PlayPauseOverlayWidget : public QWidget {
    Q_OBJECT

public:
    enum class OverlayState {
        Hidden,
        FadeIn,
        Hold,
        FadeOut
    };

    enum class OverlayIcon {
        None,
        Play,
        Pause
    };

    explicit PlayPauseOverlayWidget(QWidget* parent = nullptr);
    ~PlayPauseOverlayWidget() override;

    void setAnimationSpec(const OverlayAnimationSpec& spec);
    const OverlayAnimationSpec& animationSpec() const { return m_spec; }

    void setSkinModel(std::shared_ptr<SkinThemeModel> model);

    void triggerPlay();
    void triggerPause();
    void stopAndHide();

    OverlayState currentState() const { return m_state; }
    OverlayIcon currentIcon() const { return m_icon; }
    qreal currentOpacity() const { return m_currentOpacity; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private slots:
    void onAnimationTick();

private:
    void startAnimation(OverlayIcon icon);

    OverlayAnimationSpec m_spec;
    std::shared_ptr<SkinThemeModel> m_model;

    OverlayState m_state{OverlayState::Hidden};
    OverlayIcon m_icon{OverlayIcon::None};

    qreal m_currentOpacity{0.0};
    QTimer m_animTimer;
    QElapsedTimer m_stageTimer;
};

} // namespace Jonaki
