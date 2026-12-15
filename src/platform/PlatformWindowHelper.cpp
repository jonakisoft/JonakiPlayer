#include "PlatformWindowHelper.h"
#include <QWindow>
#include <QScreen>
#include <QGuiApplication>
#include <QCoreApplication>
#include <QCursor>
#include <QKeyEvent>
#include <algorithm>
#include <cmath>

#if defined(Q_OS_WIN)
#include <windows.h>
#include <windowsx.h>
#endif

namespace Jonaki {

void PlatformWindowHelper::setAlwaysOnTop(QWidget* window, bool onTop) {
    if (!window) return;
#if defined(Q_OS_WIN)
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        SetWindowPos(hwnd,
                     onTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                     0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
#else
    const bool wasFullScreen = window->isFullScreen();
    const bool wasMaximized = window->isMaximized();
    window->setWindowFlag(Qt::WindowStaysOnTopHint, onTop);
    if (wasFullScreen) window->showFullScreen();
    else if (wasMaximized) window->showMaximized();
    else window->show();
#endif
}

void PlatformWindowHelper::bringToFront(QWidget* window) {
    if (!window) return;
    window->show();
    window->raise();
    window->activateWindow();
#if defined(Q_OS_WIN)
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd) {
        SetForegroundWindow(hwnd);
    }
#endif
}

void PlatformWindowHelper::setGlobalMediaHotkeys(QWidget* window, bool enabled) {
#if defined(Q_OS_WIN)
    if (!window) return;
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) return;
    constexpr int kIdPlayPause = 0x4A01;
    constexpr int kIdStop = 0x4A02;
    constexpr int kIdNext = 0x4A03;
    constexpr int kIdPrev = 0x4A04;
    // Always unregister first so toggles are idempotent
    UnregisterHotKey(hwnd, kIdPlayPause);
    UnregisterHotKey(hwnd, kIdStop);
    UnregisterHotKey(hwnd, kIdNext);
    UnregisterHotKey(hwnd, kIdPrev);
    if (enabled) {
        RegisterHotKey(hwnd, kIdPlayPause, MOD_NOREPEAT, VK_MEDIA_PLAY_PAUSE);
        RegisterHotKey(hwnd, kIdStop, MOD_NOREPEAT, VK_MEDIA_STOP);
        RegisterHotKey(hwnd, kIdNext, MOD_NOREPEAT, VK_MEDIA_NEXT_TRACK);
        RegisterHotKey(hwnd, kIdPrev, MOD_NOREPEAT, VK_MEDIA_PREV_TRACK);
    }
#else
    Q_UNUSED(window);
    Q_UNUSED(enabled);
#endif
}

Qt::Edges PlatformWindowHelper::hitTestResizeEdges(QWidget* window, const QPoint& localPos, int borderWidth) {
    if (!window || window->isMaximized() || window->isFullScreen()) {
        return {};
    }
    Qt::Edges edges;
    if (localPos.x() < borderWidth) edges |= Qt::LeftEdge;
    else if (localPos.x() >= window->width() - borderWidth) edges |= Qt::RightEdge;
    if (localPos.y() < borderWidth) edges |= Qt::TopEdge;
    else if (localPos.y() >= window->height() - borderWidth) edges |= Qt::BottomEdge;
    return edges;
}

bool PlatformWindowHelper::startSystemResizeIfOnEdge(QWidget* window, const QPoint& localPos, int borderWidth) {
    Qt::Edges edges = hitTestResizeEdges(window, localPos, borderWidth);
    if (!edges || !window || !window->windowHandle()) return false;
    return window->windowHandle()->startSystemResize(edges);
}

void PlatformWindowHelper::snapToScreenEdges(QWidget* window, int snapPx) {
    if (!window || window->isMaximized() || window->isFullScreen()) return;
    QScreen* scr = QGuiApplication::screenAt(window->frameGeometry().center());
    if (!scr) return;
    const QRect avail = scr->availableGeometry();
    int nx = window->x();
    int ny = window->y();
    const int w = window->width();
    const int h = window->height();

    if (std::abs(nx - avail.left()) <= snapPx) nx = avail.left();
    else if (std::abs((nx + w) - (avail.right() + 1)) <= snapPx) nx = avail.right() + 1 - w;

    if (std::abs(ny - avail.top()) <= snapPx) ny = avail.top();
    else if (std::abs((ny + h) - (avail.bottom() + 1)) <= snapPx) ny = avail.bottom() + 1 - h;

    // Also snap magnetically to adjacent visible top-level Qt windows
    QWindow* selfWin = window->windowHandle();
    for (QWindow* other : QGuiApplication::topLevelWindows()) {
        if (!other || other == selfWin || !other->isVisible() || (other->windowState() & Qt::WindowMinimized)) {
            continue;
        }
        if (other->type() == Qt::ToolTip || other->type() == Qt::Popup) continue;
        const QRect orRect = other->frameGeometry();
        if (orRect.isEmpty()) continue;
        const bool yOverlap = (ny < orRect.bottom() + 1 + snapPx) && (ny + h > orRect.top() - snapPx);
        const bool xOverlap = (nx < orRect.right() + 1 + snapPx) && (nx + w > orRect.left() - snapPx);
        if (yOverlap) {
            if (std::abs(nx - (orRect.right() + 1)) <= snapPx) nx = orRect.right() + 1;
            else if (std::abs((nx + w) - orRect.left()) <= snapPx) nx = orRect.left() - w;
        }
        if (xOverlap) {
            if (std::abs(ny - (orRect.bottom() + 1)) <= snapPx) ny = orRect.bottom() + 1;
            else if (std::abs((ny + h) - orRect.top()) <= snapPx) ny = orRect.top() - h;
        }
    }

    if (nx != window->x() || ny != window->y()) {
        window->move(nx, ny);
    }
}

bool PlatformWindowHelper::usesNativeEdgeResize() {
#if defined(Q_OS_WIN)
    return true;
#else
    return false;
#endif
}

bool PlatformWindowHelper::startSystemMove(QWidget* window) {
#if !defined(Q_OS_WIN)
    if (window && window->windowHandle()) {
        return window->windowHandle()->startSystemMove();
    }
#else
    Q_UNUSED(window);
#endif
    return false;
}

bool PlatformWindowHelper::handleFramelessNativeEvent(QWidget* window,
                                                      QWidget* titleBar,
                                                      int borderWidth,
                                                      bool snapEnabled,
                                                      bool globalMediaKeys,
                                                      const QByteArray& eventType,
                                                      void* message,
                                                      qintptr* result) {
#if defined(Q_OS_WIN)
    if (eventType == "windows_generic_MSG") {
        MSG* msg = static_cast<MSG*>(message);
        if (!msg || !window) return false;

        switch (msg->message) {
            case WM_NCHITTEST: {
                if (window->isFullScreen()) {
                    return false;
                }

                if (!window->isMaximized()) {
                    POINT pt = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
                    RECT winRect{};
                    GetWindowRect(msg->hwnd, &winRect);

                    const qreal dpr = window->devicePixelRatioF();
                    const int border = static_cast<int>(borderWidth * dpr);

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

                if (titleBar) {
                    QPoint localPt = window->mapFromGlobal(QCursor::pos());
                    if (localPt.y() >= 0 && localPt.y() < titleBar->height()) {
                        QWidget* child = window->childAt(localPt);
                        if (child == titleBar || (child && child->property("isTitleBarDraggable").toBool())) {
                            *result = HTCAPTION;
                            return true;
                        }
                    }
                }
                break;
            }
            case WM_WINDOWPOSCHANGING: {
                if (window->isMaximized() || window->isFullScreen() || !snapEnabled) {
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
                const int snapPx = static_cast<int>(12 * window->devicePixelRatioF());
                const RECT& wa = mi.rcWork;

                if (std::abs(wp->x - wa.left) <= snapPx) wp->x = wa.left;
                else if (std::abs((wp->x + w) - wa.right) <= snapPx) wp->x = wa.right - w;

                if (std::abs(wp->y - wa.top) <= snapPx) wp->y = wa.top;
                else if (std::abs((wp->y + h) - wa.bottom) <= snapPx) wp->y = wa.bottom - h;

                // Snap magnetically to adjacent visible top-level desktop windows
                struct SnapEnumCtx {
                    HWND self;
                    std::vector<RECT> rects;
                } snapCtx{msg->hwnd, {}};
                EnumWindows([](HWND hw, LPARAM lp) -> BOOL {
                    auto* ctx = reinterpret_cast<SnapEnumCtx*>(lp);
                    if (!hw || hw == ctx->self || !IsWindowVisible(hw) || IsIconic(hw)) return TRUE;
                    if (GetWindowTextLengthW(hw) <= 0) return TRUE;
                    LONG ex = GetWindowLongW(hw, GWL_EXSTYLE);
                    if (ex & WS_EX_TOOLWINDOW) return TRUE;
                    RECT r{};
                    if (GetWindowRect(hw, &r) && (r.right - r.left) > 40 && (r.bottom - r.top) > 40) {
                        ctx->rects.push_back(r);
                    }
                    return TRUE;
                }, reinterpret_cast<LPARAM>(&snapCtx));

                for (const RECT& orRect : snapCtx.rects) {
                    const bool yOverlap = (wp->y < orRect.bottom + snapPx) && (wp->y + h > orRect.top - snapPx);
                    const bool xOverlap = (wp->x < orRect.right + snapPx) && (wp->x + w > orRect.left - snapPx);
                    if (yOverlap) {
                        if (std::abs(wp->x - orRect.right) <= snapPx) wp->x = orRect.right;
                        else if (std::abs((wp->x + w) - orRect.left) <= snapPx) wp->x = orRect.left - w;
                    }
                    if (xOverlap) {
                        if (std::abs(wp->y - orRect.bottom) <= snapPx) wp->y = orRect.bottom;
                        else if (std::abs((wp->y + h) - orRect.top) <= snapPx) wp->y = orRect.top - h;
                    }
                }
                break;
            }
            case WM_APPCOMMAND: {
                if (!globalMediaKeys) break;
                int cmd = GET_APPCOMMAND_LPARAM(msg->lParam);
                int qtKey = 0;
                switch (cmd) {
                    case APPCOMMAND_MEDIA_PLAY_PAUSE:    qtKey = Qt::Key_MediaTogglePlayPause; break;
                    case APPCOMMAND_MEDIA_PLAY:          qtKey = Qt::Key_MediaPlay; break;
                    case APPCOMMAND_MEDIA_PAUSE:         qtKey = Qt::Key_MediaPause; break;
                    case APPCOMMAND_MEDIA_STOP:          qtKey = Qt::Key_MediaStop; break;
                    case APPCOMMAND_MEDIA_NEXTTRACK:     qtKey = Qt::Key_MediaNext; break;
                    case APPCOMMAND_MEDIA_PREVIOUSTRACK: qtKey = Qt::Key_MediaPrevious; break;
                    default: break;
                }
                if (qtKey != 0) {
                    QKeyEvent ev(QEvent::KeyPress, qtKey, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &ev);
                    *result = 1;
                    return true;
                }
                break;
            }
            case WM_HOTKEY: {
                if (!globalMediaKeys) break;
                int qtKey = 0;
                switch (static_cast<int>(msg->wParam)) {
                    case 0x4A01: qtKey = Qt::Key_MediaTogglePlayPause; break;
                    case 0x4A02: qtKey = Qt::Key_MediaStop; break;
                    case 0x4A03: qtKey = Qt::Key_MediaNext; break;
                    case 0x4A04: qtKey = Qt::Key_MediaPrevious; break;
                    default: break;
                }
                if (qtKey != 0) {
                    QKeyEvent ev(QEvent::KeyPress, qtKey, Qt::NoModifier);
                    QCoreApplication::sendEvent(window, &ev);
                    *result = 0;
                    return true;
                }
                break;
            }
            default:
                break;
        }
    }
#else
    Q_UNUSED(window);
    Q_UNUSED(titleBar);
    Q_UNUSED(borderWidth);
    Q_UNUSED(snapEnabled);
    Q_UNUSED(globalMediaKeys);
    Q_UNUSED(eventType);
    Q_UNUSED(message);
    Q_UNUSED(result);
#endif
    return false;
}

} // namespace Jonaki
