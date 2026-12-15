#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QMetaObject>
#include <QPointer>
#include <memory>
#include <atomic>
#include <mutex>
#include <condition_variable>

#if defined(HAVE_MPV)
#include <mpv/client.h>
#include <mpv/render_gl.h>
#endif

namespace Jonaki {

class MpvPlaybackEngine;
class VideoOpenGLWidget;

/**
 * @brief Thread-safe execution gate for mpv render update callbacks.
 * Encapsulates atomic in-flight tracking, cancellation barrier, and Qt QPointer safety.
 */
struct RenderUpdateGate {
    std::atomic<bool> active{true};
    std::atomic<int> inFlight{0};
    std::mutex mutex;
    std::condition_variable cv;
    QPointer<VideoOpenGLWidget> widget;
};

/**
 * @brief Hardware-accelerated OpenGL rendering widget hosting mpv_render_context.
 *
 * Implements off-screen / swapchain frame rendering with automatic resize handling
 * and DPI scaling support.
 */
class VideoOpenGLWidget : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT

public:
    explicit VideoOpenGLWidget(QWidget* parent = nullptr);
    ~VideoOpenGLWidget() override;

    void setEngine(MpvPlaybackEngine* engine);
    void cleanupRenderContext();

signals:
    void leftClicked();
    void leftDoubleClicked();
    void middleClicked();
    void wheelScrolled(int angleDeltaY);
    void ctrlWheelScrolled(int angleDeltaY);
    void mouseMoved();
    void windowDragged();

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    static void onMpvUpdate(void* ctx);
    void handleMpvUpdate();

    MpvPlaybackEngine* m_engine = nullptr;
    QPoint m_pressGlobalPos;
    QPoint m_vrLastPos;
    QPoint m_windowDragStartPos;
    Qt::KeyboardModifiers m_dragModifiers{Qt::NoModifier};
    double m_dragStartPanX{0.0};
    double m_dragStartPanY{0.0};
    double m_dragStartZoom{0.0};
    int m_dragStartSubMargin{90};
    bool m_leftPressed = false;
    bool m_didDragMove = false;
    bool m_suppressNextClick = false;

    std::atomic<bool> m_renderAllowed{true};
    std::shared_ptr<RenderUpdateGate> m_callbackGate;
    QMetaObject::Connection m_glDestroyConn;

#if defined(HAVE_MPV)
    mpv_render_context* m_mpvGL = nullptr;
#endif
};

} // namespace Jonaki
