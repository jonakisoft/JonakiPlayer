#include "PlatformSystemInfo.h"
#include <QDateTime>
#include <cstdio>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#include <sys/resource.h>
#include <fstream>
#include <string>
#endif

namespace Jonaki {

void PlatformSystemInfo::getProcessMemory(qint64& workingSetBytes, qint64& pagefileBytes) {
    workingSetBytes = 0;
    pagefileBytes = 0;
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        workingSetBytes = static_cast<qint64>(pmc.WorkingSetSize);
        pagefileBytes = static_cast<qint64>(pmc.PagefileUsage);
    }
#elif defined(Q_OS_LINUX)
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            long kb = 0;
            if (std::sscanf(line.c_str(), "VmRSS: %ld kB", &kb) == 1) {
                workingSetBytes = static_cast<qint64>(kb) * 1024;
            }
        } else if (line.rfind("VmSize:", 0) == 0) {
            long kb = 0;
            if (std::sscanf(line.c_str(), "VmSize: %ld kB", &kb) == 1) {
                pagefileBytes = static_cast<qint64>(kb) * 1024;
            }
        }
    }
#endif
}

double PlatformSystemInfo::getProcessCpuPercent(qint64& lastCpuTimeMs, qint64& lastWallTimeMs) {
    qint64 nowWall = QDateTime::currentMSecsSinceEpoch();
    qint64 currentCpuMs = 0;
#ifdef Q_OS_WIN
    FILETIME createTime{}, exitTime{}, kernelTime{}, userTime{};
    if (GetProcessTimes(GetCurrentProcess(), &createTime, &exitTime, &kernelTime, &userTime)) {
        ULARGE_INTEGER k{}, u{};
        k.LowPart = kernelTime.dwLowDateTime;
        k.HighPart = kernelTime.dwHighDateTime;
        u.LowPart = userTime.dwLowDateTime;
        u.HighPart = userTime.dwHighDateTime;
        currentCpuMs = static_cast<qint64>((k.QuadPart + u.QuadPart) / 10000ULL);
    }
#elif defined(Q_OS_LINUX)
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        currentCpuMs = static_cast<qint64>(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 +
                       static_cast<qint64>(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
    }
#endif

    double cpuPercent = 0.0;
    if (lastWallTimeMs > 0 && nowWall > lastWallTimeMs) {
        qint64 wallDelta = nowWall - lastWallTimeMs;
        qint64 cpuDelta = currentCpuMs - lastCpuTimeMs;
        if (wallDelta > 0 && cpuDelta >= 0) {
            cpuPercent = (static_cast<double>(cpuDelta) / static_cast<double>(wallDelta)) * 100.0;
        }
    }
    lastCpuTimeMs = currentCpuMs;
    lastWallTimeMs = nowWall;
    return cpuPercent;
}

QStringList PlatformSystemInfo::supportedHwDecoders() {
#if defined(Q_OS_WIN)
    return {
        "auto-safe (Default Safe Auto)",
        "d3d11va-copy (Direct3D11 Copy-Back)",
        "d3d11va (Direct3D11 Native)",
        "dxva2-copy (DXVA2 Copy-Back)",
        "dxva2 (DXVA2 Native)",
        "no (Software Decoding)"
    };
#else
    return {
        "auto-safe (Default Safe Auto)",
        "vaapi-copy (VA-API Copy-Back)",
        "vaapi (VA-API Native)",
        "nvdec-copy (NVIDIA NVDEC Copy-Back)",
        "nvdec (NVIDIA NVDEC Native)",
        "no (Software Decoding)"
    };
#endif
}

QStringList PlatformSystemInfo::supportedDecoderPriorities() {
#if defined(Q_OS_WIN)
    return {
        "Hardware DXVA/D3D11 First (Auto Fallback)",
        "Direct3D 11 Video Acceleration Native",
        "DirectX Video Acceleration (DXVA2) Native",
        "Software FFmpeg Multi-Threaded Only"
    };
#else
    return {
        "Hardware VA-API/NVDEC First (Auto Fallback)",
        "VA-API Hardware Decoding Native",
        "NVIDIA NVDEC Hardware Decoding Native",
        "Software FFmpeg Multi-Threaded Only"
    };
#endif
}

QString PlatformSystemInfo::defaultDecoderPriority() {
#if defined(Q_OS_WIN)
    return QStringLiteral("Hardware DXVA/D3D11 First (Auto Fallback)");
#else
    return QStringLiteral("Hardware VA-API/NVDEC First (Auto Fallback)");
#endif
}

} // namespace Jonaki
