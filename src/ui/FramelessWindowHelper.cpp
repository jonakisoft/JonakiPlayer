#include "FramelessWindowHelper.h"
#include "../settings/SettingsManager.h"
#include "../platform/PlatformWindowHelper.h"
#include <QCursor>
#include <QEvent>
#include <QMouseEvent>

namespace Jonaki {

FramelessWindowHelper::FramelessWindowHelper(QWidget* window)
    : QObject(window), m_window(window) {
    if (m_window) {
        m_window->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinMaxButtonsHint);
        if (!PlatformWindowHelper::usesNativeEdgeResize()) {
            m_window->setMouseTracking(true);
            m_window->installEventFilter(this);
        }
    }
}

bool FramelessWindowHelper::eventFilter(QObject* watched, QEvent* event) {
    if (!PlatformWindowHelper::usesNativeEdgeResize() && watched == m_window && m_window) {
        if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            Qt::Edges edges = PlatformWindowHelper::hitTestResizeEdges(m_window, me->position().toPoint(), m_borderWidth);
            if ((edges == (Qt::TopEdge | Qt::LeftEdge)) || (edges == (Qt::BottomEdge | Qt::RightEdge))) {
                m_window->setCursor(Qt::SizeFDiagCursor);
            } else if ((edges == (Qt::TopEdge | Qt::RightEdge)) || (edges == (Qt::BottomEdge | Qt::LeftEdge))) {
                m_window->setCursor(Qt::SizeBDiagCursor);
            } else if (edges & (Qt::LeftEdge | Qt::RightEdge)) {
                m_window->setCursor(Qt::SizeHorCursor);
            } else if (edges & (Qt::TopEdge | Qt::BottomEdge)) {
                m_window->setCursor(Qt::SizeVerCursor);
            } else {
                m_window->unsetCursor();
            }
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton &&
                PlatformWindowHelper::startSystemResizeIfOnEdge(m_window, me->position().toPoint(), m_borderWidth)) {
                return true;
            }
        } else if (event->type() == QEvent::Move) {
            if (SettingsManager::instance().getBool("General", "SnapToEdge", true)) {
                PlatformWindowHelper::snapToScreenEdges(m_window, 12);
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

void FramelessWindowHelper::setDraggableWidget(QWidget* widget) {
    m_titleBar = widget;
}

bool FramelessWindowHelper::handleNativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    return PlatformWindowHelper::handleFramelessNativeEvent(
        m_window,
        m_titleBar,
        m_borderWidth,
        SettingsManager::instance().getBool("General", "SnapToEdge", true),
        SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true),
        eventType,
        message,
        result);
}

} // namespace Jonaki
