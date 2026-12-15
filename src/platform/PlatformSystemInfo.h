#pragma once

#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace Jonaki {

/**
 * @brief Cross-platform telemetry metrics and hardware capability queries.
 */
class PlatformSystemInfo {
public:
    static void getProcessMemory(qint64& workingSetBytes, qint64& pagefileBytes);
    static double getProcessCpuPercent(qint64& lastCpuTimeMs, qint64& lastWallTimeMs);

    static QStringList supportedHwDecoders();
    static QStringList supportedDecoderPriorities();
    static QString defaultDecoderPriority();
};

} // namespace Jonaki
