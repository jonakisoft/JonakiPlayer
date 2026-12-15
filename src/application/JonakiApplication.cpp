#include "JonakiApplication.h"
#include "SingleInstanceGuard.h"
#include "../ui/MainWindow.h"
#include "../ui/TitleBarWidget.h"
#include "../ui/BottomControlBar.h"
#include "../platform/PlatformWindowHelper.h"
#include "../platform/PlatformSystemInfo.h"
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

namespace Jonaki {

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
    PlatformSystemInfo::getProcessMemory(workingSet, pagefile);
    double cpu = PlatformSystemInfo::getProcessCpuPercent(m_lastCpuTimeMs, m_lastWallTimeMs);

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

struct ParsedCliArgs {
    QStringList mediaPaths;
    QHash<QString, QString> customTitlesByMedia;
    QString captureFile;
    QString telemetryFile;
    int telemetryIntervalMs = 250;
    int exitAfterSeconds = -1;
    QString hwdecProfile;
    bool loopMedia = false;
    bool startMuted = false;
    bool forceCurrentInstance = false;
    bool addOnly = false;
    bool insertAfterCurrent = false;
    bool autoPlayLast = false;
    bool sameMode = false;
    bool sortArgs = false;
    bool randomizeArgs = false;
    bool useClipboard = false;
    bool openFileDlg = false;
    bool openFolderDlg = false;
    bool openUrlDlg = false;
    bool simpleNavigator = false;
    bool capAutoTrigger = false;
    QString externalSubPath;
    QString externalAudPath;
    QString userAgent;
    QString referer;
    QString extraHeaders;
    QString customTitle;
    QString configProfile;
    int initialVolume = -1;
    double initialSeekSec = -1.0;
};

static ParsedCliArgs parseCliArgs(const QStringList& args, int startIndex) {
    ParsedCliArgs p;
    for (int i = startIndex; i < args.size(); ++i) {
        const QString& a = args[i];
        if (a == "--capture" && i + 1 < args.size()) {
            p.captureFile = args[++i];
        } else if (a == "--telemetry-file" && i + 1 < args.size()) {
            p.telemetryFile = args[++i];
        } else if (a == "--telemetry-interval-ms" && i + 1 < args.size()) {
            p.telemetryIntervalMs = std::max(1, args[++i].toInt());
        } else if (a == "--exit-after" && i + 1 < args.size()) {
            p.exitAfterSeconds = args[++i].toInt();
        } else if (a == "--loop") {
            p.loopMedia = true;
        } else if (a == "--hwdec" && i + 1 < args.size()) {
            p.hwdecProfile = args[++i];
        } else if (a == "--start-muted") {
            p.startMuted = true;
        } else if (a == "--new-instance" || a.compare("/new", Qt::CaseInsensitive) == 0) {
            // Resolved prior to window initialization
        } else if (a.compare("/current", Qt::CaseInsensitive) == 0) {
            p.forceCurrentInstance = true;
        } else if (a.compare("/add", Qt::CaseInsensitive) == 0) {
            p.addOnly = true;
        } else if (a.compare("/insert", Qt::CaseInsensitive) == 0) {
            p.insertAfterCurrent = true;
        } else if (a.compare("/autoplay", Qt::CaseInsensitive) == 0) {
            p.autoPlayLast = true;
        } else if (a.compare("/same", Qt::CaseInsensitive) == 0) {
            p.sameMode = true;
        } else if (a.compare("/sort", Qt::CaseInsensitive) == 0) {
            p.sortArgs = true;
        } else if (a.compare("/randomize", Qt::CaseInsensitive) == 0) {
            p.randomizeArgs = true;
        } else if (a.compare("/clipboard", Qt::CaseInsensitive) == 0) {
            p.useClipboard = true;
        } else if (a.compare("/filedlg", Qt::CaseInsensitive) == 0) {
            p.openFileDlg = true;
        } else if (a.compare("/folderdlg", Qt::CaseInsensitive) == 0) {
            p.openFolderDlg = true;
        } else if (a.compare("/urldlg", Qt::CaseInsensitive) == 0) {
            p.openUrlDlg = true;
        } else if (a.compare("/simple", Qt::CaseInsensitive) == 0) {
            p.simpleNavigator = true;
        } else if (a.compare("/cap", Qt::CaseInsensitive) == 0) {
            p.capAutoTrigger = true;
        } else if (a.startsWith("/sub=", Qt::CaseInsensitive)) {
            p.externalSubPath = stripQuotes(a.mid(5));
        } else if (a.startsWith("/aud=", Qt::CaseInsensitive)) {
            p.externalAudPath = stripQuotes(a.mid(5));
        } else if (a.startsWith("/user_agent=", Qt::CaseInsensitive)) {
            p.userAgent = stripQuotes(a.mid(12));
        } else if (a.startsWith("/referer=", Qt::CaseInsensitive)) {
            p.referer = stripQuotes(a.mid(9));
        } else if (a.startsWith("/headers=", Qt::CaseInsensitive)) {
            p.extraHeaders = stripQuotes(a.mid(9));
        } else if (a.startsWith("/title=", Qt::CaseInsensitive)) {
            p.customTitle = stripQuotes(a.mid(7));
        } else if (a.startsWith("/volume=", Qt::CaseInsensitive)) {
            bool ok = false;
            int v = stripQuotes(a.mid(8)).toInt(&ok);
            if (ok) p.initialVolume = std::clamp(v, 0, 200);
        } else if (a.startsWith("/seek=", Qt::CaseInsensitive)) {
            p.initialSeekSec = parseSeekTimeArg(a.mid(6));
        } else if (a.startsWith("config=", Qt::CaseInsensitive)) {
            p.configProfile = stripQuotes(a.mid(7));
        } else if (a == "-platform" && i + 1 < args.size()) {
            ++i;
        } else if (a == "-") {
            p.mediaPaths.append("-");
        } else if (!a.startsWith("-") && !a.isEmpty()) {
            const bool looksLikePosixPath = !a.startsWith("/") || a.indexOf('/', 1) > 0 || QFileInfo::exists(a);
            if (!looksLikePosixPath) continue;
            const int slashSep = a.indexOf('\\');
            if (slashSep > 0 && a.contains("://") && slashSep > a.indexOf("://") + 2) {
                const QString cleanUrl = a.left(slashSep);
                const QString inlineTitle = a.mid(slashSep + 1).trimmed();
                p.mediaPaths.append(cleanUrl);
                if (!inlineTitle.isEmpty()) {
                    p.customTitlesByMedia.insert(cleanUrl, inlineTitle);
                }
            } else {
                p.mediaPaths.append(a);
            }
        }
    }
    return p;
}

void JonakiApplication::handleForwardedArguments(const QStringList& arguments) {
    if (!m_mainWindow) return;
    PlatformWindowHelper::bringToFront(m_mainWindow.get());
    applyCliMediaAndOptions(arguments, false);
}

void JonakiApplication::applyCliMediaAndOptions(const QStringList& rawArgs, bool isStartup) {
    if (!m_mainWindow) return;
    ParsedCliArgs p = parseCliArgs(rawArgs, isStartup ? 1 : 0);

    if (p.useClipboard && clipboard()) {
        QString clip = clipboard()->text().trimmed();
        if (!clip.isEmpty()) p.mediaPaths.append(clip);
    }
    const bool startupPlayLast = isStartup && !p.openFileDlg && !p.openFolderDlg &&
                                 !p.openUrlDlg && !p.simpleNavigator &&
                                 SettingsManager::instance().getBool("Startup", "PlayLastPlayed", false);
    if ((p.autoPlayLast || startupPlayLast) && p.mediaPaths.isEmpty()) {
        QStringList recents = m_mainWindow->recentFiles();
        if (!recents.isEmpty()) {
            p.mediaPaths.append(recents.first());
        } else if (auto* pc = m_mainWindow->playlistController(); pc && pc->model()->rowCount() > 0) {
            int idx = std::clamp(pc->currentIndex(), 0, pc->model()->rowCount() - 1);
            if (const auto* it = pc->model()->getItem(idx)) {
                p.mediaPaths.append(QString::fromStdString(it->filePath));
            }
        }
    }
    if (p.sortArgs && p.mediaPaths.size() > 1) {
        std::sort(p.mediaPaths.begin(), p.mediaPaths.end(), [](const QString& x, const QString& y) {
            return x.compare(y, Qt::CaseInsensitive) < 0;
        });
    } else if (p.randomizeArgs && p.mediaPaths.size() > 1) {
        std::random_device rd;
        std::mt19937 g(rd());
        std::shuffle(p.mediaPaths.begin(), p.mediaPaths.end(), g);
    }

    const QString mediaToOpen = p.mediaPaths.isEmpty() ? QString() : p.mediaPaths.first();

    if (auto* eng = m_mainWindow->engine()) {
        if (!p.userAgent.isEmpty() || !p.referer.isEmpty() || !p.extraHeaders.isEmpty()) {
            eng->setHttpOptions(
                p.userAgent.toStdString(), p.referer.toStdString(), p.extraHeaders.toStdString());
        }
        if (!p.hwdecProfile.isEmpty()) {
            eng->setHwdecProfile(p.hwdecProfile.toStdString());
        }
        if (p.initialVolume >= 0) {
            eng->setVolume(p.initialVolume);
            if (m_mainWindow->controlBar()) m_mainWindow->controlBar()->setVolume(p.initialVolume);
        }
        if (p.startMuted) {
            eng->setMute(true);
        }
        if (p.loopMedia) {
            m_loopMedia = true;
            if (auto* mpvEngine = dynamic_cast<MpvPlaybackEngine*>(eng)) {
#if defined(HAVE_MPV)
                if (mpvEngine->rawHandle()) {
                    mpv_set_property_string(mpvEngine->rawHandle(), "loop-file", "inf");
                }
#endif
            }
            if (isStartup) {
                QString loopTarget = mediaToOpen;
                eng->addOnStateChanged([this, loopTarget](PlaybackState st) {
                    if (st == PlaybackState::Stopped && m_loopMedia && !loopTarget.isEmpty()) {
                        QTimer::singleShot(50, [this, loopTarget]() {
                            if (m_mainWindow && m_mainWindow->engine()) {
                                m_mainWindow->engine()->loadMedia(loopTarget.toStdString());
                            }
                        });
                    }
                });
            }
        }

        if (!p.mediaPaths.isEmpty()) {
            if (p.insertAfterCurrent && m_mainWindow->playlistController()) {
                m_mainWindow->playlistController()->insertPathsAfterCurrent(p.mediaPaths);
            } else if (p.addOnly && m_mainWindow->playlistController()) {
                m_mainWindow->playlistController()->addPaths(p.mediaPaths);
            } else if (p.mediaPaths.first() == "-") {
                eng->loadMedia("-");
            } else {
                m_mainWindow->openMediaPath(p.mediaPaths.first());
                if (p.sameMode && p.mediaPaths.size() > 1) {
                    static const QStringList subExts = {"srt", "ass", "ssa", "vtt", "sub", "smi", "idx"};
                    static const QStringList audExts = {"mp3", "aac", "ac3", "dts", "flac", "ogg", "opus", "m4a", "wav", "mka"};
                    for (int k = 1; k < p.mediaPaths.size(); ++k) {
                        const QString ext = QFileInfo(p.mediaPaths[k]).suffix().toLower();
                        if (subExts.contains(ext)) {
                            eng->loadExternalSubtitle(p.mediaPaths[k].toStdString());
                        } else if (audExts.contains(ext)) {
                            eng->loadExternalAudio(p.mediaPaths[k].toStdString());
                        }
                    }
                } else if (p.mediaPaths.size() > 1 && m_mainWindow->playlistController()) {
                    m_mainWindow->playlistController()->addPaths(p.mediaPaths.mid(1));
                }
            }
            if (!p.externalSubPath.isEmpty()) {
                eng->loadExternalSubtitle(p.externalSubPath.toStdString());
            }
            if (!p.externalAudPath.isEmpty()) {
                eng->loadExternalAudio(p.externalAudPath.toStdString());
            }
            if (p.initialSeekSec > 0.0) {
                eng->seek(p.initialSeekSec, true);
            }
            if (!p.customTitlesByMedia.isEmpty() && m_mainWindow->playlistController()) {
                auto* mdl = m_mainWindow->playlistController()->model();
                auto items = mdl->items();
                bool changed = false;
                for (auto& it : items) {
                    const QString key = QString::fromStdString(it.filePath);
                    if (p.customTitlesByMedia.contains(key)) {
                        it.title = p.customTitlesByMedia.value(key).toStdString();
                        changed = true;
                    }
                }
                if (changed) mdl->setItems(items);
            }
            const QString activeCustom = !p.customTitle.isEmpty()
                                             ? p.customTitle
                                             : p.customTitlesByMedia.value(p.mediaPaths.first());
            if (!activeCustom.isEmpty() && m_mainWindow->titleBar()) {
                m_mainWindow->titleBar()->setTitleText(activeCustom);
            }
        }
    }

    if (p.openFileDlg) {
        QTimer::singleShot(0, m_mainWindow.get(), &MainWindow::openFileDialog);
    } else if (p.openFolderDlg) {
        QTimer::singleShot(0, m_mainWindow.get(), [this]() {
            QString dir = QFileDialog::getExistingDirectory(m_mainWindow.get(), "Open Media Folder");
            if (!dir.isEmpty() && m_mainWindow->playlistController()) {
                const int before = m_mainWindow->playlistController()->model()->rowCount();
                m_mainWindow->playlistController()->addPath(dir);
                const int after = m_mainWindow->playlistController()->model()->rowCount();
                if (after > before) {
                    m_mainWindow->playlistController()->playIndex(before);
                }
            }
        });
    } else if (p.openUrlDlg) {
        QTimer::singleShot(0, m_mainWindow.get(), &MainWindow::openUrlDialog);
    } else if (p.simpleNavigator) {
        QTimer::singleShot(0, m_mainWindow.get(), &MainWindow::openFileNavigatorDialog);
    }
    if (p.capAutoTrigger) {
        auto captured = std::make_shared<bool>(false);
        auto tryCap = [this, captured]() {
            if (*captured || !m_mainWindow) return;
            *captured = true;
            m_mainWindow->triggerPlayerAction(PlayerAction::CaptureScreenFrame);
        };
        if (auto* eng = m_mainWindow->engine()) {
            eng->addOnStateChanged([this, captured, tryCap](PlaybackState st) {
                if (st == PlaybackState::Playing && !*captured && m_mainWindow) {
                    QTimer::singleShot(250, m_mainWindow.get(), tryCap);
                }
            });
        }
        QTimer::singleShot(4000, m_mainWindow.get(), tryCap);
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

    // 2. Centralized path resolution & early settings load (for MultipleInstances)
    QString appDataDir = AppPaths::appDataDir();
    const ParsedCliArgs startupArgs = parseCliArgs(args, 1);
    QString cfgPath = AppPaths::configFilePath();
    if (!startupArgs.configProfile.isEmpty() &&
        !startupArgs.configProfile.contains("..") &&
        !startupArgs.configProfile.contains('/') &&
        !startupArgs.configProfile.contains('\\')) {
        QString profileName = startupArgs.configProfile;
        if (!profileName.endsWith(".ini", Qt::CaseInsensitive)) {
            profileName += ".ini";
        }
        cfgPath = appDataDir + "/" + profileName;
        AppPaths::setConfigFilePathOverride(cfgPath);
    }
    SettingsManager::instance().loadFromFile(cfgPath.toStdString());

    // 3. Single-Instance Check & Argument Forwarding (/current overrides MultipleInstances)
    const bool allowMultiple = SettingsManager::instance().getBool("General", "MultipleInstances", false);
    if ((!allowMultiple || startupArgs.forceCurrentInstance) && !SingleInstanceGuard::shouldBypass(args)) {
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

    Logger::init(AppPaths::logFilePath().toStdString());

    Logger::info("Starting JonakiPlayer...");
    if (AppPaths::isPortableMode()) {
        Logger::info("Running in PORTABLE mode (data directory: " + appDataDir.toStdString() + ")");
    }

    // Create & Show Main Window
    m_mainWindow = std::make_unique<MainWindow>();
    m_mainWindow->show();
    if (SettingsManager::instance().getBool("Startup", "RestoreWindowState", false)) {
        const int st = SettingsManager::instance().getInt("Window", "LastWindowState", 0);
        if (st == 1) m_mainWindow->showMaximized();
        else if (st == 2) m_mainWindow->showMinimized();
    }

    applyCliMediaAndOptions(args, true);

    m_telemetryFilePath = startupArgs.telemetryFile;
    m_telemetryIntervalMs = startupArgs.telemetryIntervalMs;
    const QString captureFile = startupArgs.captureFile;
    const int exitAfterSeconds = startupArgs.exitAfterSeconds;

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
