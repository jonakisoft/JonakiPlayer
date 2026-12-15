#pragma once

namespace Jonaki {

/**
 * @brief Cross-platform display/screensaver inhibition abstraction.
 * Windows: SetThreadExecutionState.
 * Linux: org.freedesktop.ScreenSaver D-Bus interface (when session bus is active).
 */
class PlatformScreensaver {
public:
    static void setDisplaySleepInhibited(bool inhibit);
};

} // namespace Jonaki
