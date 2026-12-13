#include "FramelessWindowHelper.h"
#include "../settings/SettingsManager.h"
#include <QCursor>
#include <cstdlib>

#if defined(Q_OS_WIN)
#include <windows.h>
#include <windowsx.h>
#include <QKeyEvent>
#include <QCoreApplication>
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
            case WM_WINDOWPOSCHANGING: {
                if (m_window->isMaximized() || m_window->isFullScreen()) {
                    return false;
                }
                if (!SettingsManager::instance().getBool("General", "SnapToEdge", true)) {
                    return false;
                }
                WINDOWPOS* wp = reinterpret_cast<WINDOWPOS*>(msg->lParam);
                if (!wp || (wp->flags & SWP_NOMOVE)) {
                    return false;
                }
                HMONITOR mon = MonitorFromWindow(msg->hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{};
                mi.cbSize = sizeof(mi);
                if (!GetMonitorInfoW(mon, &mi)) {
                    return false;
                }
                RECT curRect{};
                GetWindowRect(msg->hwnd, &curRect);
                int w = (wp->flags & SWP_NOSIZE) ? (curRect.right - curRect.left) : wp->cx;
                int h = (wp->flags & SWP_NOSIZE) ? (curRect.bottom - curRect.top) : wp->cy;
                const int snapPx = static_cast<int>(12 * m_window->devicePixelRatioF());
                const RECT& wa = mi.rcWork;

                if (std::abs(wp->x - wa.left) <= snapPx) wp->x = wa.left;
                else if (std::abs((wp->x + w) - wa.right) <= snapPx) wp->x = wa.right - w;

                if (std::abs(wp->y - wa.top) <= snapPx) wp->y = wa.top;
                else if (std::abs((wp->y + h) - wa.bottom) <= snapPx) wp->y = wa.bottom - h;
                break;
            }
            case WM_APPCOMMAND: {
                if (!SettingsManager::instance().getBool("Keyboard", "GlobalMediaKeys", true)) {
                    break;
                }
                int cmd = GET_APPCOMMAND_LPARAM(msg->lParam);
                int qtKey = 0;
                switch (cmd) {
                    case APPCOMMAND_MEDIA_PLAY_PAUSE: qtKey = Qt::Key_MediaTogglePlayPause; break;
                    case APPCOMMAND_MEDIA_PLAY:       qtKey = Qt::Key_MediaPlay; break;
                    case APPCOMMAND_MEDIA_PAUSE:      qtKey = Qt::Key_MediaPause; break;
                    case APPCOMMAND_MEDIA_STOP:       qtKey = Qt::Key_MediaStop; break;
                    case APPCOMMAND_MEDIA_NEXTTRACK:  qtKey = Qt::Key_MediaNext; break;
                    case APPCOMMAND_MEDIA_PREVIOUSTRACK: qtKey = Qt::Key_MediaPrevious; break;
                    default: break;
                }
                if (qtKey != 0) {
                    QKeyEvent ev(QEvent::KeyPress, qtKey, Qt::NoModifier);
                    QCoreApplication::sendEvent(m_window, &ev);
                    *result = 1;
                    return true;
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
