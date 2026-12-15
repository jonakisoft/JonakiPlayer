#pragma once

#include <QWidget>
#include <QPoint>

namespace Jonaki {

/**
 * @brief Cross-platform windowing helpers for frameless edge resizing,
 * screen-edge snapping, and always-on-top window flags.
 */
class PlatformWindowHelper {
public:
    static void setAlwaysOnTop(QWidget* window, bool onTop);
    static void bringToFront(QWidget* window);
    static void setGlobalMediaHotkeys(QWidget* window, bool enabled);
    static bool startSystemMove(QWidget* window);
    static Qt::Edges hitTestResizeEdges(QWidget* window, const QPoint& localPos, int borderWidth);
    static bool startSystemResizeIfOnEdge(QWidget* window, const QPoint& localPos, int borderWidth);
    static void snapToScreenEdges(QWidget* window, int snapPx = 12);
    static bool handleFramelessNativeEvent(QWidget* window,
                                         QWidget* titleBar,
                                         int borderWidth,
                                         bool snapEnabled,
                                         bool globalMediaKeys,
                                         const QByteArray& eventType,
                                         void* message,
                                         qintptr* result);
    static bool usesNativeEdgeResize();
};

} // namespace Jonaki
