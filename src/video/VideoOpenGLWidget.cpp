#include "VideoOpenGLWidget.h"
#include "../playback/MpvPlaybackEngine.h"
#include "../settings/SettingsManager.h"
#include "../core/Logger.h"
#include <QApplication>
#include <QOpenGLContext>
#include <QCoreApplication>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QWindow>
#include <QtMath>

namespace Jonaki {

static void* get_proc_address_mpv(void* ctx, const char* name) {
    (void)ctx;
    QOpenGLContext* glctx = QOpenGLContext::currentContext();
    if (!glctx) return nullptr;
    return reinterpret_cast<void*>(glctx->getProcAddress(QByteArray(name)));
}

VideoOpenGLWidget::VideoOpenGLWidget(QWidget* parent)
    : QOpenGLWidget(parent) {
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
    setMouseTracking(true);
}

VideoOpenGLWidget::~VideoOpenGLWidget() {
    cleanupRenderContext();
}

void VideoOpenGLWidget::cleanupRenderContext() {
    if (m_glDestroyConn) {
        QObject::disconnect(m_glDestroyConn);
        m_glDestroyConn = {};
    }
#if defined(HAVE_MPV)
    // 1. Prevent any new render calls
    m_renderAllowed.store(false, std::memory_order_release);

    if (m_mpvGL) {
        // 2. Deactivate callback execution gate
        if (m_callbackGate) {
            m_callbackGate->active.store(false, std::memory_order_release);
        }

        // 3. Unregister callback from libmpv
        mpv_render_context_set_update_callback(m_mpvGL, nullptr, nullptr);

        // 4. Drain all in-flight callback executions
        if (m_callbackGate) {
            std::unique_lock<std::mutex> lock(m_callbackGate->mutex);
            m_callbackGate->cv.wait(lock, [&]() {
                return m_callbackGate->inFlight.load(std::memory_order_acquire) == 0;
            });
        }

        // 5. Purge any pending posted update events from Qt event queue
        QCoreApplication::removePostedEvents(this);

        // 6. Acquire OpenGL context and free mpv render context
        makeCurrent();
        mpv_render_context_free(m_mpvGL);
        m_mpvGL = nullptr;
        doneCurrent();
        Logger::info("mpv OpenGL render context cleaned up cleanly.");
    }
#endif
}

void VideoOpenGLWidget::setEngine(MpvPlaybackEngine* engine) {
    m_engine = engine;
}

void VideoOpenGLWidget::initializeGL() {
    initializeOpenGLFunctions();

#if defined(HAVE_MPV)
    if (m_engine && m_engine->rawHandle() && !m_mpvGL) {
        m_renderAllowed.store(true, std::memory_order_release);
        m_callbackGate = std::make_shared<RenderUpdateGate>();
        m_callbackGate->active.store(true, std::memory_order_release);
        m_callbackGate->widget = this;

        mpv_opengl_init_params gl_init_params{get_proc_address_mpv, nullptr};
        mpv_render_param params[]{
            {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)},
            {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl_init_params},
            {MPV_RENDER_PARAM_INVALID, nullptr}
        };

        int err = mpv_render_context_create(&m_mpvGL, m_engine->rawHandle(), params);
        if (err < 0) {
            Logger::error("Failed to create mpv OpenGL render context: " + std::string(mpv_error_string(err)));
        } else {
            mpv_render_context_set_update_callback(m_mpvGL, onMpvUpdate, m_callbackGate.get());
            if (context()) {
                m_glDestroyConn = connect(context(), &QOpenGLContext::aboutToBeDestroyed, this,
                                          &VideoOpenGLWidget::cleanupRenderContext, Qt::DirectConnection);
            }
            Logger::info("mpv OpenGL render context initialized successfully.");
        }
    }
#endif
}

void VideoOpenGLWidget::resizeGL(int w, int h) {
    (void)w;
    (void)h;
}

void VideoOpenGLWidget::paintGL() {
#if defined(HAVE_MPV)
    if (m_mpvGL && m_renderAllowed.load(std::memory_order_acquire)) {
        int w = qRound(width() * devicePixelRatioF());
        int h = qRound(height() * devicePixelRatioF());
        if (w <= 0 || h <= 0) return;

        GLint defaultFbo = defaultFramebufferObject();
        mpv_opengl_fbo fbo{defaultFbo, w, h, 0};
        int flip_y = 1;

        mpv_render_param params[]{
            {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
            {MPV_RENDER_PARAM_FLIP_Y, &flip_y},
            {MPV_RENDER_PARAM_INVALID, nullptr}
        };

        mpv_render_context_render(m_mpvGL, params);
        return;
    }
#endif

    // Fallback: clear to black
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void VideoOpenGLWidget::onMpvUpdate(void* ctx) {
    auto gate = static_cast<RenderUpdateGate*>(ctx);
    if (!gate || !gate->active.load(std::memory_order_acquire)) {
        return;
    }

    gate->inFlight.fetch_add(1, std::memory_order_acq_rel);
    if (!gate->active.load(std::memory_order_acquire)) {
        gate->inFlight.fetch_sub(1, std::memory_order_acq_rel);
        gate->cv.notify_all();
        return;
    }

    if (gate->widget) {
        QMetaObject::invokeMethod(gate->widget.data(), &VideoOpenGLWidget::handleMpvUpdate, Qt::QueuedConnection);
    }

    gate->inFlight.fetch_sub(1, std::memory_order_acq_rel);
    gate->cv.notify_all();
}

void VideoOpenGLWidget::handleMpvUpdate() {
    if (m_renderAllowed.load(std::memory_order_acquire)) {
        update();
    }
}

void VideoOpenGLWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_leftPressed = true;
        m_didDragMove = false;
        m_pressGlobalPos = event->globalPosition().toPoint();
        if (window()) {
            m_windowDragStartPos = window()->pos();
        }
    } else if (event->button() == Qt::MiddleButton) {
        emit middleClicked();
    }
    QOpenGLWidget::mousePressEvent(event);
}

void VideoOpenGLWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const bool wasDragging = m_didDragMove;
        const bool suppress = m_suppressNextClick;
        m_leftPressed = false;
        m_didDragMove = false;
        m_suppressNextClick = false;
        if (!wasDragging && !suppress) {
            emit leftClicked();
        }
    }
    QOpenGLWidget::mouseReleaseEvent(event);
}

void VideoOpenGLWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_leftPressed = false;
        m_didDragMove = false;
        m_suppressNextClick = true;
        emit leftDoubleClicked();
    }
    QOpenGLWidget::mouseDoubleClickEvent(event);
}

void VideoOpenGLWidget::wheelEvent(QWheelEvent* event) {
    int deltaY = event->angleDelta().y();
    if (deltaY != 0) {
        if (event->modifiers() & Qt::ControlModifier) {
            emit ctrlWheelScrolled(deltaY);
        } else {
            emit wheelScrolled(deltaY);
        }
    }
    event->accept();
}

void VideoOpenGLWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_leftPressed && (event->buttons() & Qt::LeftButton) && window() &&
        !window()->isMaximized() && !window()->isFullScreen() &&
        !SettingsManager::instance().getBool("Mouse", "PreventOutsideDrag", false)) {
        QPoint curGlobal = event->globalPosition().toPoint();
        if (!m_didDragMove && (curGlobal - m_pressGlobalPos).manhattanLength() >= QApplication::startDragDistance()) {
            m_didDragMove = true;
            if (window()->windowHandle() && window()->windowHandle()->startSystemMove()) {
                m_leftPressed = false;
                return;
            }
        }
        if (m_didDragMove) {
            window()->move(m_windowDragStartPos + (curGlobal - m_pressGlobalPos));
            return;
        }
    }
    emit mouseMoved();
    QOpenGLWidget::mouseMoveEvent(event);
}

} // namespace Jonaki
