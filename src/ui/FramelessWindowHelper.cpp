#include "FramelessWindowHelper.h"
#include <QCursor>

#if defined(Q_OS_WIN)
#include <windows.h>
#include <windowsx.h>
#endif

namespace Jonaki {

FramelessWindowHelper::FramelessWindowHelper(QWidget* window)
    : m_window(window) {
    if (m_window) {
        m_window->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinMaxButtonsHint);
    }
}

void FramelessWindowHelper::setDraggableWidget(QWidget* widget) {
    m_titleBar = widget;
}

bool FramelessWindowHelper::handleNativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
#if defined(Q_OS_WIN)
    if (eventType == "windows_generic_MSG") {
        MSG* msg = static_cast<MSG*>(message);
        if (!msg || !m_window) return false;

        switch (msg->message) {
            case WM_NCHITTEST: {
                if (m_window->isFullScreen()) {
                    return false;
                }

                if (!m_window->isMaximized()) {
                    POINT pt = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
                    RECT winRect;
                    GetWindowRect(msg->hwnd, &winRect);

                    const qreal dpr = m_window->devicePixelRatioF();
                    const int border = static_cast<int>(m_borderWidth * dpr);

                    int x = pt.x - winRect.left;
                    int y = pt.y - winRect.top;
                    int w = winRect.right - winRect.left;
                    int h = winRect.bottom - winRect.top;

                    bool left = (x < border);
                    bool right = (x >= w - border);
                    bool top = (y < border);
                    bool bottom = (y >= h - border);

                    if (top && left) { *result = HTTOPLEFT; return true; }
                    if (top && right) { *result = HTTOPRIGHT; return true; }
                    if (bottom && left) { *result = HTBOTTOMLEFT; return true; }
                    if (bottom && right) { *result = HTBOTTOMRIGHT; return true; }
                    if (left) { *result = HTLEFT; return true; }
                    if (right) { *result = HTRIGHT; return true; }
                    if (top) { *result = HTTOP; return true; }
                    if (bottom) { *result = HTBOTTOM; return true; }
                }

                // Check title bar region using DPI-correct logical coordinates
                if (m_titleBar) {
                    QPoint localPt = m_window->mapFromGlobal(QCursor::pos());
                    if (localPt.y() >= 0 && localPt.y() < m_titleBar->height()) {
                        QWidget* child = m_window->childAt(localPt);
                        if (child == m_titleBar || (child && child->property("isTitleBarDraggable").toBool())) {
                            *result = HTCAPTION;
                            return true;
                        }
                    }
                }
                break;
            }
            default:
                break;
        }
    }
#else
    Q_UNUSED(eventType);
    Q_UNUSED(message);
    Q_UNUSED(result);
#endif
    return false;
}

} // namespace Jonaki
