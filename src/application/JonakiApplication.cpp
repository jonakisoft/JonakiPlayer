#include "JonakiApplication.h"
#include "SingleInstanceGuard.h"
#include "../ui/MainWindow.h"
#include "../ui/TitleBarWidget.h"
#include "../ui/BottomControlBar.h"
#include "../playlist/PlaylistController.h"
#include "../playback/IPlaybackEngine.h"
#include "../playback/MpvPlaybackEngine.h"
#include "../core/Logger.h"
#include "../core/Constants.h"
#include "../core/AppPaths.h"
#include "../settings/SettingsManager.h"
#include <QStandardPaths>
#include <QDir>
#include <QTimer>
#include <QFileInfo>
#include <QPixmap>
#include <QIcon>
#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QClipboard>
#include <QFileDialog>
#include <algorithm>
#include <clocale>
#include <random>
#include <iostream>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#include <sys/resource.h>
#include <fstream>
#endif

namespace Jonaki {

static void getProcessMemory(qint64& workingSetBytes, qint64& pagefileBytes) {
    workingSetBytes = 0;
    pagefileBytes = 0;
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS_EX pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc))) {
        workingSetBytes = static_cast<qint64>(pmc.WorkingSetSize);
        pagefileBytes = static_cast<qint64>(pmc.PagefileUsage);
    }
#elif defined(Q_OS_LINUX)
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            long kb = 0;
            if (sscanf(line.c_str(), "VmRSS: %ld kB", &kb) == 1) {
                workingSetBytes = kb * 1024;
            }
        } else if (line.rfind("VmSize:", 0) == 0) {
            long kb = 0;
            if (sscanf(line.c_str(), "VmSize: %ld kB", &kb) == 1) {
                pagefileBytes = kb * 1024;
            }
        }
    }
#endif
}

static double getProcessCpuPercent(qint64& lastCpuTimeMs, qint64& lastWallTimeMs) {
    qint64 nowWall = QDateTime::currentMSecsSinceEpoch();
    qint64 currentCpuMs = 0;
#ifdef Q_OS_WIN
    FILETIME createTime, exitTime, kernelTime, userTime;
    if (GetProcessTimes(GetCurrentProcess(), &createTime, &exitTime, &kernelTime, &userTime)) {
        ULARGE_INTEGER k, u;
        k.LowPart = kernelTime.dwLowDateTime;
        k.HighPart = kernelTime.dwHighDateTime;
        u.LowPart = userTime.dwLowDateTime;
        u.HighPart = userTime.dwHighDateTime;
        currentCpuMs = static_cast<qint64>((k.QuadPart + u.QuadPart) / 10000ULL);
    }
#elif defined(Q_OS_LINUX)
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        currentCpuMs = (usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 +
                       (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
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

JonakiApplication::JonakiApplication(int& argc, char** argv)
    : QApplication(argc, argv) {
    // libmpv requires LC_NUMERIC="C"; QApplication initializes locale from the environment.
    std::setlocale(LC_NUMERIC, "C");
    setApplicationName("JonakiPlayer");
    setApplicationDisplayName("JonakiPlayer");
    setApplicationVersion(QString::fromUtf8(APP_VERSION.data()));
    setDesktopFileName(QStringLiteral("org.jonakiplayer.JonakiPlayer"));
    setWindowIcon(QIcon(":/icons/app_icon.png"));
}

JonakiApplication::~JonakiApplication() = default;

void JonakiApplication::initTelemetryLogging() {
    if (m_telemetryFilePath.isEmpty()) return;

    QFileInfo fi(m_telemetryFilePath);
    QDir().mkpath(fi.absolutePath());

    // Write CSV header if file does not exist or is empty
    bool needHeader = !fi.exists() || fi.size() == 0;
    if (needHeader) {
        QFile file(m_telemetryFilePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
            out << "timestamp_ms,wall_time_iso,time_pos,duration,avsync_valid,avsync,"
                << "total_avsync_change_valid,total_avsync_change,audio_pts_valid,audio_pts,"
                << "decoder_drop_frames,vo_drop_frames,mistimed_frames,delayed_frames,"
                << "hwdec_current,video_codec,audio_codec,estimated_vf_fps,audio_delay,"
                << "cpu_percent,rss_bytes,working_set_bytes,pagefile_bytes\n";
            file.flush();
        }
    }

    m_benchmarkStartTimeMs = QDateTime::currentMSecsSinceEpoch();
    m_lastWallTimeMs = m_benchmarkStartTimeMs;
    m_lastCpuTimeMs = 0;

    m_telemetryTimer = std::make_unique<QTimer>(this);
    connect(m_telemetryTimer.get(), &QTimer::timeout, this, &JonakiApplication::recordTelemetrySample);
    m_telemetryTimer->start(m_telemetryIntervalMs);
    Logger::info("Started performance telemetry logging to: " + m_telemetryFilePath.toStdString() +
                 " (interval: " + std::to_string(m_telemetryIntervalMs) + " ms)");
}

void JonakiApplication::recordTelemetrySample() {
    if (m_telemetryFilePath.isEmpty() || !m_mainWindow || !m_mainWindow->engine()) {
        return;
    }

    PlaybackTelemetry t = m_mainWindow->engine()->getTelemetry();

    qint64 nowWall = QDateTime::currentMSecsSinceEpoch();
    qint64 elapsedMs = nowWall - m_benchmarkStartTimeMs;
    QString isoTime = QDateTime::fromMSecsSinceEpoch(nowWall).toUTC().toString(Qt::ISODateWithMs);

    qint64 workingSet = 0;
    qint64 pagefile = 0;
    getProcessMemory(workingSet, pagefile);
    double cpu = getProcessCpuPercent(m_lastCpuTimeMs, m_lastWallTimeMs);

    QFile file(m_telemetryFilePath);
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&file);
        out << elapsedMs << ","
            << isoTime << ","
            << QString::number(t.timePos, 'f', 4) << ","
            << QString::number(t.duration, 'f', 4) << ","
            << (t.avsyncValid ? "1" : "0") << ","
            << (t.avsyncValid ? QString::number(t.avsync, 'f', 6) : "NaN") << ","
            << (t.totalAvsyncChangeValid ? "1" : "0") << ","
            << (t.totalAvsyncChangeValid ? QString::number(t.totalAvsyncChange, 'f', 6) : "NaN") << ","
            << (t.audioPtsValid ? "1" : "0") << ","
            << (t.audioPtsValid ? QString::number(t.audioPts, 'f', 4) : "NaN") << ","
            << t.decoderDropFrameCount << ","
            << t.voDropFrameCount << ","
            << t.mistimedFrameCount << ","
            << t.delayedFrameCount << ","
            << QString::fromStdString(t.hwdecCurrent) << ","
            << QString::fromStdString(t.videoCodec) << ","
            << QString::fromStdString(t.audioCodec) << ","
            << QString::number(t.estimatedVfFps, 'f', 2) << ","
            << QString::number(t.audioDelay, 'f', 4) << ","
            << QString::number(cpu, 'f', 2) << ","
            << workingSet << ","
            << workingSet << ","
            << pagefile << "\n";
        file.flush();
    }
}

static QString stripQuotes(const QString& val) {
    QString s = val.trimmed();
    if (s.startsWith('"') && s.endsWith('"') && s.size() >= 2) {
        return s.mid(1, s.size() - 2);
    }
    return s;
}

static double parseSeekTimeArg(const QString& val) {
    QString s = stripQuotes(val);
    if (s.contains(':')) {
        QStringList parts = s.split(':');
        double total = 0.0;
        for (const QString& part : parts) {
            total = total * 60.0 + part.toDouble();
        }
        return total;
    }
    return s.toDouble();
}

void JonakiApplication::handleForwardedArguments(const QStringList& arguments) {
    if (!m_mainWindow) return;

    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->activateWindow();
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(m_mainWindow->winId());
    SetForegroundWindow(hwnd);
#endif

    bool addOnly = arguments.contains("/add", Qt::CaseInsensitive);
    for (const QString& arg : arguments) {
        if (arg.startsWith('-') || arg.startsWith('/') || arg.isEmpty()) continue;
        if (addOnly && m_mainWindow->playlistController()) {
            m_mainWindow->playlistController()->addPath(arg);
        } else {
            m_mainWindow->openMediaPath(arg);
            break;
        }
    }
}

bool JonakiApplication::init(int* exitCode) {
    if (exitCode) *exitCode = 0;

    const QStringList args = arguments();

    // 1. Early CLI commands: --version / -v
    for (int i = 1; i < args.size(); ++i) {
        if (args[i] == "--version" || args[i] == "-v") {
            std::cout << "JonakiPlayer " << APP_VERSION << " (" << GIT_COMMIT << ")" << std::endl;
            return false;
        }
    }

    // 2. Single-Instance Check & Argument Forwarding
    if (!SingleInstanceGuard::shouldBypass(args)) {
        m_singleInstanceGuard = std::make_unique<SingleInstanceGuard>(QString(), this);
        QStringList forwardedArgs;
        for (int i = 1; i < args.size(); ++i) {
            forwardedArgs.append(args[i]);
        }
        if (!m_singleInstanceGuard->tryAcquire(forwardedArgs)) {
            // Forwarded arguments to existing primary instance; exit secondary cleanly
            return false;
        }
        connect(m_singleInstanceGuard.get(), &SingleInstanceGuard::argumentsReceived,
                this, &JonakiApplication::handleForwardedArguments);
    }

    // 3. Centralized path resolution & portable mode routing
    QString appDataDir = AppPaths::appDataDir();
    Logger::init(AppPaths::logFilePath().toStdString());

    Logger::info("Starting JonakiPlayer...");
    if (AppPaths::isPortableMode()) {
        Logger::info("Running in PORTABLE mode (data directory: " + appDataDir.toStdString() + ")");
    }

    // Load Settings
    SettingsManager::instance().loadFromFile(AppPaths::configFilePath().toStdString());

    // Create & Show Main Window
    m_mainWindow = std::make_unique<MainWindow>();
    m_mainWindow->show();

    // Check command line arguments
    QStringList mediaPaths;
    QString captureFile;
    int exitAfterSeconds = -1;
    QString hwdecProfile;
    bool startMuted = false;
    bool addOnly = false;
    bool insertAfterCurrent = false;
    bool autoPlayLast = false;
    bool sortArgs = false;
    bool randomizeArgs = false;
    bool useClipboard = false;
    bool openFileDlg = false;
    bool openFolderDlg = false;
    bool openUrlDlg = false;
    QString externalSubPath;
    QString externalAudPath;
    QString userAgent;
    QString referer;
    QString extraHeaders;
    QString customTitle;
    int initialVolume = -1;
    double initialSeekSec = -1.0;

    for (int i = 1; i < args.size(); ++i) {
        const QString& a = args[i];
        if (a == "--capture" && i + 1 < args.size()) {
            captureFile = args[++i];
        } else if (a == "--telemetry-file" && i + 1 < args.size()) {
            m_telemetryFilePath = args[++i];
        } else if (a == "--telemetry-interval-ms" && i + 1 < args.size()) {
            m_telemetryIntervalMs = args[++i].toInt();
            if (m_telemetryIntervalMs <= 0) m_telemetryIntervalMs = 250;
        } else if (a == "--exit-after" && i + 1 < args.size()) {
            exitAfterSeconds = args[++i].toInt();
        } else if (a == "--loop") {
            m_loopMedia = true;
        } else if (a == "--hwdec" && i + 1 < args.size()) {
            hwdecProfile = args[++i];
        } else if (a == "--start-muted") {
            startMuted = true;
        } else if (a == "--new-instance" || a.compare("/new", Qt::CaseInsensitive) == 0 ||
                   a.compare("/current", Qt::CaseInsensitive) == 0) {
            // Single-instance / new-instance already resolved
        } else if (a.compare("/add", Qt::CaseInsensitive) == 0) {
            addOnly = true;
        } else if (a.compare("/insert", Qt::CaseInsensitive) == 0) {
            insertAfterCurrent = true;
        } else if (a.compare("/autoplay", Qt::CaseInsensitive) == 0) {
            autoPlayLast = true;
        } else if (a.compare("/sort", Qt::CaseInsensitive) == 0) {
            sortArgs = true;
        } else if (a.compare("/randomize", Qt::CaseInsensitive) == 0) {
            randomizeArgs = true;
        } else if (a.compare("/clipboard", Qt::CaseInsensitive) == 0) {
            useClipboard = true;
        } else if (a.compare("/filedlg", Qt::CaseInsensitive) == 0) {
            openFileDlg = true;
        } else if (a.compare("/folderdlg", Qt::CaseInsensitive) == 0) {
            openFolderDlg = true;
        } else if (a.compare("/urldlg", Qt::CaseInsensitive) == 0) {
            openUrlDlg = true;
        } else if (a.startsWith("/sub=", Qt::CaseInsensitive)) {
            externalSubPath = stripQuotes(a.mid(5));
        } else if (a.startsWith("/aud=", Qt::CaseInsensitive)) {
            externalAudPath = stripQuotes(a.mid(5));
        } else if (a.startsWith("/user_agent=", Qt::CaseInsensitive)) {
            userAgent = stripQuotes(a.mid(12));
        } else if (a.startsWith("/referer=", Qt::CaseInsensitive)) {
            referer = stripQuotes(a.mid(9));
        } else if (a.startsWith("/headers=", Qt::CaseInsensitive)) {
            extraHeaders = stripQuotes(a.mid(9));
        } else if (a.startsWith("/title=", Qt::CaseInsensitive)) {
            customTitle = stripQuotes(a.mid(7));
        } else if (a.startsWith("/volume=", Qt::CaseInsensitive)) {
            bool ok = false;
            int v = stripQuotes(a.mid(8)).toInt(&ok);
            if (ok) initialVolume = std::clamp(v, 0, 200);
        } else if (a.startsWith("/seek=", Qt::CaseInsensitive)) {
            initialSeekSec = parseSeekTimeArg(a.mid(6));
        } else if (a == "-platform" && i + 1 < args.size()) {
            ++i;
        } else if (a == "-") {
            mediaPaths.append("-");
        } else if (!a.startsWith("-") && !a.startsWith("/") && !a.isEmpty()) {
            mediaPaths.append(a);
        }
    }

    if (useClipboard && clipboard()) {
        QString clip = clipboard()->text().trimmed();
        if (!clip.isEmpty()) mediaPaths.append(clip);
    }
    if (autoPlayLast && mediaPaths.isEmpty() && m_mainWindow) {
        QStringList recents = m_mainWindow->recentFiles();
        if (!recents.isEmpty()) mediaPaths.append(recents.first());
    }
    if (sortArgs && mediaPaths.size() > 1) {
        std::sort(mediaPaths.begin(), mediaPaths.end(), [](const QString& x, const QString& y) {
            return x.compare(y, Qt::CaseInsensitive) < 0;
        });
    } else if (randomizeArgs && mediaPaths.size() > 1) {
        std::random_device rd;
        std::mt19937 g(rd());
        std::shuffle(mediaPaths.begin(), mediaPaths.end(), g);
    }
    const QString mediaToOpen = mediaPaths.isEmpty() ? QString() : mediaPaths.first();

    if (m_mainWindow && m_mainWindow->engine()) {
        if (!userAgent.isEmpty() || !referer.isEmpty() || !extraHeaders.isEmpty()) {
            m_mainWindow->engine()->setHttpOptions(
                userAgent.toStdString(), referer.toStdString(), extraHeaders.toStdString());
        }
        if (!hwdecProfile.isEmpty()) {
            m_mainWindow->engine()->setHwdecProfile(hwdecProfile.toStdString());
        }
        if (initialVolume >= 0) {
            m_mainWindow->engine()->setVolume(initialVolume);
            if (m_mainWindow->controlBar()) m_mainWindow->controlBar()->setVolume(initialVolume);
        }
        if (startMuted) {
            m_mainWindow->engine()->setMute(true);
        }

        if (m_loopMedia) {
            if (auto* mpvEngine = dynamic_cast<MpvPlaybackEngine*>(m_mainWindow->engine())) {
#if defined(HAVE_MPV)
                if (mpvEngine->rawHandle()) {
                    mpv_set_property_string(mpvEngine->rawHandle(), "loop-file", "inf");
                }
#endif
            }
            // Also install a fallback loop observer
            QString loopTarget = mediaToOpen;
            m_mainWindow->engine()->addOnStateChanged([this, loopTarget](PlaybackState st) {
                if (st == PlaybackState::Stopped && m_loopMedia && !loopTarget.isEmpty()) {
                    QTimer::singleShot(50, [this, loopTarget]() {
                        if (m_mainWindow && m_mainWindow->engine()) {
                            m_mainWindow->engine()->loadMedia(loopTarget.toStdString());
                        }
                    });
                }
            });
        }

        if (!mediaPaths.isEmpty()) {
            if (insertAfterCurrent && m_mainWindow->playlistController()) {
                m_mainWindow->playlistController()->insertPathsAfterCurrent(mediaPaths);
            } else if (addOnly && m_mainWindow->playlistController()) {
                m_mainWindow->playlistController()->addPaths(mediaPaths);
            } else if (mediaPaths.first() == "-") {
                m_mainWindow->engine()->loadMedia("-");
            } else {
                m_mainWindow->openMediaPath(mediaPaths.first());
                if (mediaPaths.size() > 1 && m_mainWindow->playlistController()) {
                    m_mainWindow->playlistController()->addPaths(mediaPaths.mid(1));
                }
            }
            if (!externalSubPath.isEmpty()) {
                m_mainWindow->engine()->loadExternalSubtitle(externalSubPath.toStdString());
            }
            if (!externalAudPath.isEmpty()) {
                m_mainWindow->engine()->loadExternalAudio(externalAudPath.toStdString());
            }
            if (initialSeekSec > 0.0) {
                m_mainWindow->engine()->seek(initialSeekSec, true);
            }
            if (!customTitle.isEmpty() && m_mainWindow->titleBar()) {
                m_mainWindow->titleBar()->setTitleText(customTitle);
            }
        }
    }

    if (openFileDlg && m_mainWindow) {
        QTimer::singleShot(0, m_mainWindow.get(), &MainWindow::openFileDialog);
    } else if (openFolderDlg && m_mainWindow) {
        QTimer::singleShot(0, m_mainWindow.get(), [this]() {
            QString dir = QFileDialog::getExistingDirectory(m_mainWindow.get(), "Open Media Folder");
            if (!dir.isEmpty() && m_mainWindow->playlistController()) {
                m_mainWindow->playlistController()->addPath(dir);
                if (m_mainWindow->playlistController()->model()->rowCount() > 0) {
                    m_mainWindow->playlistController()->playIndex(0);
                }
            }
        });
    } else if (openUrlDlg && m_mainWindow) {
        QTimer::singleShot(0, m_mainWindow.get(), &MainWindow::openUrlDialog);
    }

    // Start telemetry if requested
    if (!m_telemetryFilePath.isEmpty()) {
        initTelemetryLogging();
    }

    // Automated exit timer if specified
    if (exitAfterSeconds > 0) {
        QTimer::singleShot(exitAfterSeconds * 1000, [this]() {
            Logger::info("Exiting JonakiPlayer due to --exit-after timeout");
            if (m_telemetryTimer) {
                m_telemetryTimer->stop();
            }
            if (m_mainWindow) {
                m_mainWindow->close();
            }
            quit();
        });
    }

    if (!captureFile.isEmpty()) {
        QTimer::singleShot(2000, [this, captureFile]() {
            if (m_mainWindow) {
                QPixmap pix = m_mainWindow->grab();
                QDir().mkpath(QFileInfo(captureFile).absolutePath());
                pix.save(captureFile, "PNG");
                Logger::info("Captured window pixmap to " + captureFile.toStdString());
                m_mainWindow->close();
            }
            quit();
        });
    }

    return true;
}

} // namespace Jonaki
