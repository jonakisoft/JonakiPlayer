#include "PlatformScreensaver.h"

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__) && defined(HAVE_QT_DBUS)
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <cstdint>
#include <mutex>
#endif

namespace Jonaki {

void PlatformScreensaver::setDisplaySleepInhibited(bool inhibit) {
#if defined(_WIN32)
    SetThreadExecutionState(inhibit ? (ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED)
                                    : ES_CONTINUOUS);
#elif defined(__linux__) && defined(HAVE_QT_DBUS)
    static std::mutex s_dbusMtx;
    static bool s_hasCookie = false;
    static uint32_t s_cookie = 0;

    std::lock_guard<std::mutex> lock(s_dbusMtx);
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) return;

    QDBusInterface iface(
        QStringLiteral("org.freedesktop.ScreenSaver"),
        QStringLiteral("/org/freedesktop/ScreenSaver"),
        QStringLiteral("org.freedesktop.ScreenSaver"),
        bus);
    if (!iface.isValid()) return;

    if (inhibit && !s_hasCookie) {
        QDBusReply<uint32_t> reply = iface.call(
            QStringLiteral("Inhibit"),
            QStringLiteral("JonakiPlayer"),
            QStringLiteral("Playing media"));
        if (reply.isValid()) {
            s_cookie = reply.value();
            s_hasCookie = true;
        }
    } else if (!inhibit && s_hasCookie) {
        iface.call(QStringLiteral("UnInhibit"), s_cookie);
        s_hasCookie = false;
        s_cookie = 0;
    }
#else
    (void)inhibit;
#endif
}

} // namespace Jonaki
