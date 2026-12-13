#include "MpvPlaybackEngine.h"
#include "../core/Logger.h"
#include "../network/UrlValidator.h"
#include <sstream>
#include <iomanip>
#include <locale>
#include <cstring>
#include <algorithm>
#include <filesystem>
#include <cmath>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Jonaki {

MpvPlaybackEngine::MpvPlaybackEngine() = default;

MpvPlaybackEngine::~MpvPlaybackEngine() {
    shutdown();
}

bool MpvPlaybackEngine::isInitialized() const {
    return m_initialized.load();
}

bool MpvPlaybackEngine::initialize() {
    if (m_initialized.load()) {
        return true;
    }

#if defined(HAVE_MPV)
    m_mpv = mpv_create();
    if (!m_mpv) {
        Logger::error("Failed to create libmpv instance.");
        notifyError(PlaybackError::DecoderInitializationFailed, "Failed to create mpv context");
        return false;
    }

    // Configure core options
    mpv_set_option_string(m_mpv, "terminal", "no");
    mpv_set_option_string(m_mpv, "msg-level", "all=warn");
    if (m_embeddedVideoOutput) {
        mpv_set_option_string(m_mpv, "vo", "libmpv");
    }
    mpv_set_option_string(m_mpv, "keep-open", "always");
    mpv_set_option_string(m_mpv, "hwdec", "auto-safe");
    mpv_set_option_string(m_mpv, "audio-pitch-correction", "yes");
    mpv_set_option_string(m_mpv, "sub-auto", "exact");
    mpv_set_option_string(m_mpv, "sub-font", "sans-serif");
    mpv_set_option_string(m_mpv, "sub-font-size", "38");
    mpv_set_option_string(m_mpv, "sub-color", "#FFFFFFFF");
    mpv_set_option_string(m_mpv, "sub-border-color", "#FF000000");
    mpv_set_option_string(m_mpv, "sub-border-size", "2.0");
    mpv_set_option_string(m_mpv, "osd-font", "Segoe UI");
    mpv_set_option_string(m_mpv, "osd-font-size", "20");
    mpv_set_option_string(m_mpv, "osd-border-size", "1.5");
    mpv_set_option_string(m_mpv, "osd-shadow-offset", "1");
    mpv_set_option_string(m_mpv, "osd-margin-x", "16");
    mpv_set_option_string(m_mpv, "osd-margin-y", "14");
    mpv_set_option_string(m_mpv, "osd-color", "#FFFFFFFF");
    mpv_set_option_string(m_mpv, "osd-border-color", "#C8000000");

    // Observe properties
    mpv_observe_property(m_mpv, 1, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 2, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 3, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 4, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, 5, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 6, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 7, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 8, "hwdec-current", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 9, "video-codec", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 10, "ab-loop-a", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 11, "ab-loop-b", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 12, "eof-reached", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 13, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, 14, "chapter", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 15, "demuxer-cache-duration", MPV_FORMAT_DOUBLE);

    int status = mpv_initialize(m_mpv);
    if (status < 0) {
        std::string errStr = mpv_error_string(status);
        Logger::error("Failed to initialize libmpv engine: " + errStr);
        notifyError(PlaybackError::DecoderInitializationFailed, errStr);
        mpv_destroy(m_mpv);
        m_mpv = nullptr;
        return false;
    }

    m_shuttingDown.store(false);
    m_stopRequested.store(false);
    m_eventThreadFinished.store(false);
    m_shutdownStopAcknowledged.store(false);

    m_initialized.store(true);
    m_running.store(true);
    m_eventThread = std::thread(&MpvPlaybackEngine::eventLoopWorker, this);

    Logger::info("libmpv engine initialized successfully with async event thread.");
    return true;
#else
    m_shuttingDown.store(false);
    m_stopRequested.store(false);
    m_eventThreadFinished.store(false);
    m_shutdownStopAcknowledged.store(false);

    m_initialized.store(true);
    Logger::info("MpvPlaybackEngine initialized in stub mode (HAVE_MPV not defined).");
    return true;
#endif
}

void MpvPlaybackEngine::shutdown() {
    if (!m_initialized.exchange(false)) {
        return;
    }

    m_shuttingDown.store(true, std::memory_order_release);
    cancelPendingCaptures();

#if defined(HAVE_MPV)
    if (m_mpv) {
        // Asynchronous stop submission with CMD_REPLY_SHUTDOWN_STOP
        const char* cmdArgs[] = {"stop", nullptr};
        int ret = mpv_command_async(m_mpv, CMD_REPLY_SHUTDOWN_STOP, cmdArgs);
        if (ret < 0) {
            Logger::warning("mpv_command_async stop submission failed during shutdown: " + std::string(mpv_error_string(ret)));
            m_shutdownStopAcknowledged.store(true, std::memory_order_release);
        } else {
            // Wait cooperatively for stop confirmation (up to 500 ms)
            std::unique_lock<std::mutex> stopLock(m_shutdownStopMutex);
            m_shutdownStopCv.wait_for(stopLock, std::chrono::milliseconds(500), [&]() {
                return m_shutdownStopAcknowledged.load(std::memory_order_acquire);
            });
        }

        // Cooperative cancellation request for event loop worker
        m_stopRequested.store(true, std::memory_order_release);
        m_running.store(false, std::memory_order_release);
        mpv_wakeup(m_mpv);
    } else {
        m_stopRequested.store(true, std::memory_order_release);
        m_running.store(false, std::memory_order_release);
    }
#else
    m_stopRequested.store(true, std::memory_order_release);
    m_running.store(false, std::memory_order_release);
#endif

    // Timed join for event worker thread (500ms diagnostic threshold, 3000ms fail-fast limit)
    if (m_eventThread.joinable()) {
        std::unique_lock<std::mutex> workerLock(m_workerMutex);
        bool finished = m_workerCv.wait_for(workerLock, std::chrono::milliseconds(500), [&]() {
            return m_eventThreadFinished.load(std::memory_order_acquire);
        });

        if (finished) {
            m_eventThread.join();
        } else {
            Logger::warning("[SHUTDOWN-TIMEOUT] MpvPlaybackEngine event worker thread unjoined after 500ms. Awaiting fail-fast deadline...");
            bool panic = !m_workerCv.wait_for(workerLock, std::chrono::milliseconds(2500), [&]() {
                return m_eventThreadFinished.load(std::memory_order_acquire);
            });
            if (panic) {
                Logger::error("[FATAL-SHUTDOWN-DEADLOCK] Event worker thread deadlocked after 3000ms. Initiating abnormal termination.");
                std::terminate();
            }
            m_eventThread.join();
        }
    }

#if defined(HAVE_MPV)
    {
        std::lock_guard<std::mutex> lock(m_captureMutex);
        if (m_mpv) {
            mpv_set_property_string(m_mpv, "ab-loop-a", "no");
            mpv_set_property_string(m_mpv, "ab-loop-b", "no");
            mpv_terminate_destroy(m_mpv);
            m_mpv = nullptr;
        }
    }
#endif

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_state = PlaybackState::Stopped;
        m_currentTime = 0.0;
        m_duration = 0.0;
        m_loopA = -1.0;
        m_loopB = -1.0;
        m_loopActive = false;
        m_tracks.clear();
    }

    // Detach all user callbacks to guarantee no invocations on dead listener objects
    {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        m_stateChangedListeners.clear();
        m_timeChangedListeners.clear();
        m_endOfFileListeners.clear();
        m_onTrackListChanged = nullptr;
        m_onError = nullptr;
    }

    Logger::info("libmpv engine shut down cleanly.");
    updateScreenSaverInhibit(PlaybackState::Stopped);
}

void MpvPlaybackEngine::eventLoopWorker() {
#if defined(HAVE_MPV)
    while (!m_stopRequested.load(std::memory_order_acquire) && m_running.load(std::memory_order_acquire) && m_mpv) {
        mpv_event* event = mpv_wait_event(m_mpv, 0.05);
        if (!event) continue;

        if (event->event_id == MPV_EVENT_SHUTDOWN || m_stopRequested.load(std::memory_order_acquire)) {
            break;
        }

        handleMpvEvent(event);
    }
    m_eventThreadFinished.store(true, std::memory_order_release);
    m_workerCv.notify_all();
#endif
}

void MpvPlaybackEngine::handleMpvEvent(void* eventPtr) {
#if defined(HAVE_MPV)
    mpv_event* event = static_cast<mpv_event*>(eventPtr);
    if (!event) return;

    switch (event->event_id) {
        case MPV_EVENT_START_FILE: {
            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_state = PlaybackState::Playing;
                m_eofNotified = false;
            }
            if (!m_shuttingDown.load(std::memory_order_acquire)) {
                notifyStateChanged(PlaybackState::Playing);
            }
            break;
        }
        case MPV_EVENT_FILE_LOADED: {
            Logger::info("Media file loaded and demuxed successfully.");
            if (!m_shuttingDown.load(std::memory_order_acquire)) {
                updateTracks();
                updateChapters();
            }
            break;
        }
        case MPV_EVENT_END_FILE: {
            mpv_event_end_file* endEvent = static_cast<mpv_event_end_file*>(event->data);
            if (m_shuttingDown.load(std::memory_order_acquire)) {
                m_shutdownStopAcknowledged.store(true, std::memory_order_release);
                m_shutdownStopCv.notify_all();
            }

            if (endEvent && endEvent->reason == 5 /* MPV_END_FILE_REASON_REDIRECT */) {
                Logger::info("Playback redirected to new playlist entry or stream.");
                break;
            }

            if (endEvent && endEvent->reason == MPV_END_FILE_REASON_ERROR) {
                int errorCode = endEvent->error;
                std::string errStr = mpv_error_string(errorCode);
                PlaybackError errorType = PlaybackError::InvalidMedia;

                std::string uriCopy;
                {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    uriCopy = m_currentMediaUri;
                }

                bool isNetwork = (uriCopy.rfind("http://", 0) == 0 ||
                                  uriCopy.rfind("https://", 0) == 0 ||
                                  uriCopy.rfind("rtsp://", 0) == 0 ||
                                  uriCopy.rfind("rtmp://", 0) == 0 ||
                                  uriCopy.rfind("mms://", 0) == 0);

                if (isNetwork) {
                    if (errorCode == MPV_ERROR_UNSUPPORTED) {
                        errorType = PlaybackError::UnsupportedFormat;
                    } else {
                        errorType = PlaybackError::NetworkError;
                    }
                } else {
                    std::error_code ec;
                    bool fileExists = !uriCopy.empty() && std::filesystem::exists(uriCopy, ec);
                    if (!fileExists && !uriCopy.empty() && uriCopy.find("://") == std::string::npos) {
                        errorType = PlaybackError::FileNotFound;
                    } else if (errorCode == MPV_ERROR_UNKNOWN_FORMAT || errorCode == MPV_ERROR_UNSUPPORTED) {
                        errorType = PlaybackError::UnsupportedFormat;
                    } else if (errorCode == MPV_ERROR_AO_INIT_FAILED || errorCode == MPV_ERROR_VO_INIT_FAILED) {
                        errorType = PlaybackError::DecoderInitializationFailed;
                    } else if (errorCode == MPV_ERROR_NOTHING_TO_PLAY) {
                        errorType = PlaybackError::InvalidMedia;
                    } else if (errorCode == MPV_ERROR_LOADING_FAILED) {
                        errorType = fileExists ? PlaybackError::CorruptedMedia : PlaybackError::FileNotFound;
                    } else {
                        errorType = PlaybackError::CorruptedMedia;
                    }
                }

                {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_state = PlaybackState::Stopped;
                    m_currentTime = 0.0;
                }
                Logger::error("Playback end with error (" + std::to_string(errorCode) + "): " + errStr +
                              " [classification=" + std::to_string(static_cast<int>(errorType)) + "]");
                if (!m_shuttingDown.load(std::memory_order_acquire)) {
                    notifyError(errorType, errStr);
                    notifyStateChanged(PlaybackState::Stopped);
                }
                break;
            }

            if (endEvent && endEvent->reason == MPV_END_FILE_REASON_EOF) {
                double dur = 0.0;
                double cur = 0.0;
                bool shouldNotifyEof = false;
                {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    dur = m_duration;
                    cur = m_currentTime;
                    m_state = PlaybackState::Stopped;
                    m_currentTime = 0.0;
                    if (!m_eofNotified) {
                        m_eofNotified = true;
                        shouldNotifyEof = true;
                    }
                }

                bool isPremature = (dur > 0.0 && (dur - cur) > 1.0);
                if (isPremature) {
                    std::string msg = "Premature EOF: media ended unexpectedly at " +
                                      std::to_string(cur) + "s of " + std::to_string(dur) + "s";
                    Logger::warning(msg);
                    if (!m_shuttingDown.load(std::memory_order_acquire)) {
                        notifyError(PlaybackError::PrematureEof, msg);
                    }
                }
                if (!m_shuttingDown.load(std::memory_order_acquire)) {
                    notifyStateChanged(PlaybackState::Stopped);
                    if (shouldNotifyEof && !isPremature) {
                        notifyEndOfFile();
                    }
                }
                break;
            }

            // MPV_END_FILE_REASON_STOP (2), MPV_END_FILE_REASON_QUIT (3), or other
            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_state = PlaybackState::Stopped;
                m_currentTime = 0.0;
            }
            if (!m_shuttingDown.load(std::memory_order_acquire)) {
                notifyStateChanged(PlaybackState::Stopped);
            }
            break;
        }
        case MPV_EVENT_COMMAND_REPLY: {
            uint64_t replyId = event->reply_userdata;
            if (replyId == CMD_REPLY_SHUTDOWN_STOP) {
                m_shutdownStopAcknowledged.store(true, std::memory_order_release);
                m_shutdownStopCv.notify_all();
                return;
            }
            PendingCapture cap;
            bool found = false;
            {
                std::lock_guard<std::mutex> lock(m_captureMutex);
                auto it = m_pendingCaptures.find(replyId);
                if (it != m_pendingCaptures.end()) {
                    cap = std::move(it->second);
                    m_pendingCaptures.erase(it);
                    found = true;
                }
            }
            if (found && cap.callback) {
                bool ok = (event->error >= 0);
                std::string msg = ok ? "" : mpv_error_string(event->error);
                cap.callback(ok, msg);
            }
            break;
        }
        case MPV_EVENT_PROPERTY_CHANGE: {
            if (m_shuttingDown.load(std::memory_order_acquire)) {
                break;
            }
            mpv_event_property* prop = static_cast<mpv_event_property*>(event->data);
            if (!prop) break;

            if (std::strcmp(prop->name, "time-pos") == 0) {
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    double t = *static_cast<double*>(prop->data);
                    double d = 0.0;
                    {
                        std::lock_guard<std::mutex> lock(m_stateMutex);
                        m_currentTime = t;
                        d = m_duration;
                    }
                    notifyTimeChanged(t, d);
                }
            } else if (std::strcmp(prop->name, "duration") == 0) {
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    double d = *static_cast<double*>(prop->data);
                    double t = 0.0;
                    {
                        std::lock_guard<std::mutex> lock(m_stateMutex);
                        m_duration = d;
                        t = m_currentTime;
                    }
                    notifyTimeChanged(t, d);
                }
            } else if (std::strcmp(prop->name, "pause") == 0) {
                if (prop->format == MPV_FORMAT_FLAG) {
                    int paused = *static_cast<int*>(prop->data);
                    PlaybackState newState = paused ? PlaybackState::Paused : PlaybackState::Playing;
                    {
                        std::lock_guard<std::mutex> lock(m_stateMutex);
                        m_state = newState;
                    }
                    notifyStateChanged(newState);
                }
            } else if (std::strcmp(prop->name, "track-list") == 0) {
                updateTracks();
            } else if (std::strcmp(prop->name, "volume") == 0) {
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_volume = static_cast<int>(*static_cast<double*>(prop->data));
                }
            } else if (std::strcmp(prop->name, "mute") == 0) {
                if (prop->format == MPV_FORMAT_FLAG) {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_mute = (*static_cast<int*>(prop->data) != 0);
                }
            } else if (std::strcmp(prop->name, "speed") == 0) {
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_speed = *static_cast<double*>(prop->data);
                }
            } else if (std::strcmp(prop->name, "hwdec-current") == 0) {
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* hw = *static_cast<char**>(prop->data);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_hwdecActive = hw ? hw : "no";
                }
            } else if (std::strcmp(prop->name, "video-codec") == 0) {
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* vc = *static_cast<char**>(prop->data);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_videoCodec = vc ? vc : "";
                }
            } else if (std::strcmp(prop->name, "ab-loop-a") == 0) {
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* aVal = *static_cast<char**>(prop->data);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    if (aVal && std::strcmp(aVal, "no") != 0 && std::strlen(aVal) > 0) {
                        try {
                            m_loopA = std::stod(aVal);
                        } catch (...) {
                            m_loopA = -1.0;
                        }
                    } else {
                        m_loopA = -1.0;
                    }
                    m_loopActive = (m_loopA >= 0.0 && m_loopB >= 0.0 && m_loopB > m_loopA);
                }
            } else if (std::strcmp(prop->name, "ab-loop-b") == 0) {
                if (prop->format == MPV_FORMAT_STRING) {
                    const char* bVal = *static_cast<char**>(prop->data);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    if (bVal && std::strcmp(bVal, "no") != 0 && std::strlen(bVal) > 0) {
                        try {
                            m_loopB = std::stod(bVal);
                        } catch (...) {
                            m_loopB = -1.0;
                        }
                    } else {
                        m_loopB = -1.0;
                    }
                    m_loopActive = (m_loopA >= 0.0 && m_loopB >= 0.0 && m_loopB > m_loopA);
                }
            } else if (std::strcmp(prop->name, "eof-reached") == 0) {
                if (prop->format == MPV_FORMAT_FLAG) {
                    int eof = *static_cast<int*>(prop->data);
                    if (eof != 0) {
                        bool shouldNotifyEof = false;
                        {
                            std::lock_guard<std::mutex> lock(m_stateMutex);
                            if (!m_eofNotified) {
                                m_eofNotified = true;
                                shouldNotifyEof = true;
                            }
                        }
                        if (shouldNotifyEof && !m_shuttingDown.load(std::memory_order_acquire)) {
                            notifyEndOfFile();
                        }
                    }
                }
            } else if (std::strcmp(prop->name, "chapter-list") == 0) {
                updateChapters();
            } else if (std::strcmp(prop->name, "chapter") == 0) {
                if (prop->format == MPV_FORMAT_INT64) {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_currentChapter = static_cast<int>(*static_cast<int64_t*>(prop->data));
                }
            } else if (std::strcmp(prop->name, "demuxer-cache-duration") == 0) {
                if (prop->format == MPV_FORMAT_DOUBLE) {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_bufferedDuration = *static_cast<double*>(prop->data);
                }
            }
            break;
        }
        default:
            break;
    }
#else
    (void)eventPtr;
#endif
}

void MpvPlaybackEngine::updateTracks() {
#if defined(HAVE_MPV)
    if (!m_mpv) return;

    mpv_node node;
    if (mpv_get_property(m_mpv, "track-list", MPV_FORMAT_NODE, &node) >= 0) {
        if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
            std::vector<TrackInfo> newTracks;
            for (int i = 0; i < node.u.list->num; i++) {
                mpv_node* item = &node.u.list->values[i];
                if (item->format == MPV_FORMAT_NODE_MAP && item->u.list) {
                    TrackInfo info;
                    for (int j = 0; j < item->u.list->num; j++) {
                        const char* key = item->u.list->keys[j];
                        mpv_node* val = &item->u.list->values[j];
                        if (std::strcmp(key, "id") == 0 && val->format == MPV_FORMAT_INT64) {
                            info.id = static_cast<int>(val->u.int64);
                        } else if (std::strcmp(key, "type") == 0 && val->format == MPV_FORMAT_STRING) {
                            info.type = val->u.string;
                        } else if (std::strcmp(key, "title") == 0 && val->format == MPV_FORMAT_STRING) {
                            info.title = val->u.string;
                        } else if (std::strcmp(key, "lang") == 0 && val->format == MPV_FORMAT_STRING) {
                            info.language = val->u.string;
                        } else if (std::strcmp(key, "codec") == 0 && val->format == MPV_FORMAT_STRING) {
                            info.codec = val->u.string;
                        } else if (std::strcmp(key, "selected") == 0 && val->format == MPV_FORMAT_FLAG) {
                            info.selected = (val->u.flag != 0);
                        }
                    }
                    newTracks.push_back(info);
                }
            }
            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_tracks = newTracks;
            }
            Logger::info("Tracks updated, total: " + std::to_string(newTracks.size()));
            TrackListChangedCallback trackCb;
            {
                std::lock_guard<std::mutex> lock(m_callbackMutex);
                trackCb = m_onTrackListChanged;
            }
            if (trackCb) trackCb(newTracks);
        }
        mpv_free_node_contents(&node);
    }
#endif
}

void MpvPlaybackEngine::updateChapters() {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    mpv_node node;
    if (mpv_get_property(m_mpv, "chapter-list", MPV_FORMAT_NODE, &node) >= 0) {
        std::vector<ChapterInfo> chapters;
        if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
            for (int i = 0; i < node.u.list->num; ++i) {
                mpv_node* item = &node.u.list->values[i];
                if (item->format == MPV_FORMAT_NODE_MAP && item->u.list) {
                    ChapterInfo ch;
                    ch.index = i;
                    for (int j = 0; j < item->u.list->num; ++j) {
                        const char* key = item->u.list->keys[j];
                        mpv_node* val = &item->u.list->values[j];
                        if (std::strcmp(key, "title") == 0 && val->format == MPV_FORMAT_STRING) {
                            ch.title = val->u.string;
                        } else if (std::strcmp(key, "time") == 0 && val->format == MPV_FORMAT_DOUBLE) {
                            ch.timeSec = val->u.double_;
                        }
                    }
                    if (ch.title.empty()) {
                        ch.title = "Chapter " + std::to_string(i + 1);
                    }
                    chapters.push_back(std::move(ch));
                }
            }
        }
        mpv_free_node_contents(&node);
        {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            m_chapters = chapters;
        }
        ChaptersChangedCallback cb;
        {
            std::lock_guard<std::mutex> lock(m_callbackMutex);
            cb = m_onChaptersChanged;
        }
        if (cb) cb(chapters);
    }
#endif
}

bool MpvPlaybackEngine::loadMedia(const std::string& pathOrUrl) {
    if (!m_initialized.load()) {
        if (!initialize()) {
            return false;
        }
    }

    std::string sanitizedUrl = UrlValidator::sanitizeForLogging(QString::fromStdString(pathOrUrl)).toStdString();
    Logger::info("MpvPlaybackEngine loading media: " + sanitizedUrl);

#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "ab-loop-a", "no");
        mpv_set_property_string(m_mpv, "ab-loop-b", "no");
        mpv_set_property_string(m_mpv, "secondary-sid", "no");
    }
#endif

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_currentMediaUri = pathOrUrl;
        m_loopA = -1.0;
        m_loopB = -1.0;
        m_loopActive = false;
        m_chapters.clear();
        m_currentChapter = -1;
        m_bufferedDuration = 0.0;
        m_secondarySubId = -1;
    }

#if defined(HAVE_MPV)
    if (!m_mpv) return false;

    const char* cmd[] = {"loadfile", pathOrUrl.c_str(), "replace", nullptr};
    int err = mpv_command_async(m_mpv, 0, cmd);
    if (err < 0) {
        std::string errStr = mpv_error_string(err);
        Logger::error("Failed to load media file: " + errStr);
        notifyError(PlaybackError::FileNotFound, errStr);
        return false;
    }
#endif

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_state = PlaybackState::Playing;
        m_currentTime = 0.0;
        m_duration = 0.0;
        m_eofNotified = false;
    }

    notifyStateChanged(PlaybackState::Playing);
    return true;
}

void MpvPlaybackEngine::play() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        int flag = 0;
        mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
    }
#endif
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_state = PlaybackState::Playing;
    }
    notifyStateChanged(PlaybackState::Playing);
}

void MpvPlaybackEngine::pause() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        int flag = 1;
        mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
    }
#endif
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_state = PlaybackState::Paused;
    }
    notifyStateChanged(PlaybackState::Paused);
}

void MpvPlaybackEngine::togglePlayPause() {
    PlaybackState cur;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        cur = m_state;
    }
    if (cur == PlaybackState::Playing) {
        pause();
    } else {
        play();
    }
}

void MpvPlaybackEngine::stop() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "ab-loop-a", "no");
        mpv_set_property_string(m_mpv, "ab-loop-b", "no");
        const char* cmd[] = {"stop", nullptr};
        mpv_command_async(m_mpv, 0, cmd);
    }
#endif
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_state = PlaybackState::Stopped;
        m_currentTime = 0.0;
        m_loopA = -1.0;
        m_loopB = -1.0;
        m_loopActive = false;
    }
    notifyStateChanged(PlaybackState::Stopped);
}

void MpvPlaybackEngine::seek(double seconds, bool exact) {
    seconds = std::max(0.0, seconds);
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::ostringstream oss;
        oss.imbue(std::locale::classic());
        oss << std::fixed << std::setprecision(3) << seconds;
        const std::string secStr = oss.str();
        // mpv defaults to "relative" if "absolute" is omitted; "exact" alone means relative+exact.
        const char* cmd[] = {"seek", secStr.c_str(), exact ? "absolute+exact" : "absolute", nullptr};
        mpv_command_async(m_mpv, 0, cmd);
    }
#else
    (void)exact;
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_currentTime = seconds;
}

void MpvPlaybackEngine::seekRelative(double seconds) {
    seekRelativeWithMode(seconds, true);
}

void MpvPlaybackEngine::seekRelativeWithMode(double seconds, bool keyframe) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::ostringstream oss;
        oss.imbue(std::locale::classic());
        oss << std::fixed << std::setprecision(3) << seconds;
        const std::string secStr = oss.str();
        const char* flags = keyframe ? "relative+keyframes" : "relative+exact";
        const char* cmd[] = {"seek", secStr.c_str(), flags, nullptr};
        mpv_command_async(m_mpv, 0, cmd);
    }
#else
    (void)keyframe;
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_currentTime += seconds;
    if (m_currentTime < 0.0) m_currentTime = 0.0;
}

void MpvPlaybackEngine::stepFrame(int direction) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        const char* cmd[] = {direction >= 0 ? "frame-step" : "frame-back-step", nullptr};
        mpv_command_async(m_mpv, 0, cmd);
    }
#else
    (void)direction;
#endif
}

double MpvPlaybackEngine::getCurrentTime() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_currentTime;
}

double MpvPlaybackEngine::getDuration() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_duration;
}

PlaybackState MpvPlaybackEngine::getState() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_state;
}

void MpvPlaybackEngine::setSpeed(double speed) {
    if (speed < 0.1) speed = 0.1;
    if (speed > 5.0) speed = 5.0;

#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_async(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &speed);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_speed = speed;
}

double MpvPlaybackEngine::getSpeed() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_speed;
}

void MpvPlaybackEngine::setVolume(int volume) {
    if (volume < 0) volume = 0;
    if (volume > 200) volume = 200;

#if defined(HAVE_MPV)
    if (m_mpv) {
        double volDbl = static_cast<double>(volume);
        mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &volDbl);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_volume = volume;
}

int MpvPlaybackEngine::getVolume() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_volume;
}

void MpvPlaybackEngine::setMute(bool mute) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        int flag = mute ? 1 : 0;
        mpv_set_property_async(m_mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_mute = mute;
}

bool MpvPlaybackEngine::isMute() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_mute;
}

std::vector<TrackInfo> MpvPlaybackEngine::getTracks() const {
#if defined(HAVE_MPV)
    if (m_mpv) {
        const_cast<MpvPlaybackEngine*>(this)->updateTracks();
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_tracks;
}

bool MpvPlaybackEngine::selectTrack(const std::string& type, int trackId) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::string prop = (type == "audio" ? "aid" : (type == "sub" ? "sid" : "vid"));
        if (trackId <= 0) {
            mpv_set_property_string(m_mpv, prop.c_str(), "no");
        } else {
            int64_t tid = trackId;
            mpv_set_property_async(m_mpv, 0, prop.c_str(), MPV_FORMAT_INT64, &tid);
        }
        return true;
    }
#else
    (void)type;
    (void)trackId;
#endif
    return false;
}

void MpvPlaybackEngine::setSubtitleDelay(double seconds) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_async(m_mpv, 0, "sub-delay", MPV_FORMAT_DOUBLE, &seconds);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_subDelay = seconds;
}

double MpvPlaybackEngine::getSubtitleDelay() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_subDelay;
}

void MpvPlaybackEngine::loadExternalSubtitle(const std::string& subPath) {
    Logger::info("Loading external subtitle track: " + subPath);
#if defined(HAVE_MPV)
    if (m_mpv) {
        const char* cmd[] = {"sub-add", subPath.c_str(), "select", nullptr};
        int err = mpv_command(m_mpv, cmd);
        if (err < 0) {
            Logger::error("Failed to load subtitle: " + std::string(mpv_error_string(err)));
        } else {
            updateTracks();
        }
    }
#endif
}

void MpvPlaybackEngine::setSubtitleVisibility(bool visible) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        int flag = visible ? 1 : 0;
        mpv_set_property_async(m_mpv, 0, "sub-visibility", MPV_FORMAT_FLAG, &flag);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_subVisibility = visible;
}

bool MpvPlaybackEngine::isSubtitleVisible() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_subVisibility;
}

void MpvPlaybackEngine::showOsdMessage(const std::string& text, int durationMs) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::string durStr = std::to_string(durationMs);
        const char* cmd[] = {"show-text", text.c_str(), durStr.c_str(), nullptr};
        mpv_command_async(m_mpv, 0, cmd);
    }
#else
    (void)text;
    (void)durationMs;
#endif
}

void MpvPlaybackEngine::setOsdColors(const std::string& osdColor, const std::string& osdBorderColor) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        if (!osdColor.empty()) {
            mpv_set_property_string(m_mpv, "osd-color", osdColor.c_str());
        }
        if (!osdBorderColor.empty()) {
            mpv_set_property_string(m_mpv, "osd-border-color", osdBorderColor.c_str());
        }
    }
#else
    (void)osdColor;
    (void)osdBorderColor;
#endif
}

void MpvPlaybackEngine::configureOsdStyle(const std::string& fontName, int fontSize) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    if (!fontName.empty()) {
        mpv_set_property_string(m_mpv, "osd-font", fontName.c_str());
    }
    if (fontSize > 0) {
        double sz = static_cast<double>(std::clamp(fontSize, 10, 48));
        mpv_set_property_async(m_mpv, 0, "osd-font-size", MPV_FORMAT_DOUBLE, &sz);
    }
#else
    (void)fontName;
    (void)fontSize;
#endif
}

void MpvPlaybackEngine::setAudioDelay(double seconds) {
    double clamped = std::clamp(seconds, -10.0, 10.0);
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property(m_mpv, "audio-delay", MPV_FORMAT_DOUBLE, &clamped);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_audioDelay = clamped;
}

double MpvPlaybackEngine::getAudioDelay() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_audioDelay;
}

void MpvPlaybackEngine::applyAudioFilters() {
    std::string eqStr;
    if (m_equalizerEnabled) {
        static const int centerFreqs[10] = {31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
        std::ostringstream ss;
        ss << "lavfi=[";
        for (int i = 0; i < 10; ++i) {
            if (i > 0) ss << ",";
            ss << "equalizer=f=" << centerFreqs[i] << ":width_type=o:w=1:g=" << m_equalizerBands[i];
        }
        ss << "]";
        eqStr = ss.str();
    }

    std::string normStr;
    if (m_audioNormalizationEnabled) {
        std::ostringstream ns;
        ns << "lavfi=[dynaudnorm=f=500:g=31:p=" << m_normTargetPeak << ":m=" << m_normMaxGainDb << "]";
        normStr = ns.str();
    }

    std::string combinedFilter;
    if (!eqStr.empty() && !normStr.empty()) {
        combinedFilter = eqStr + "," + normStr;
    } else if (!eqStr.empty()) {
        combinedFilter = eqStr;
    } else if (!normStr.empty()) {
        combinedFilter = normStr;
    }

#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "af", combinedFilter.c_str());
        Logger::info("Applied audio filter graph: " + (combinedFilter.empty() ? "(cleared)" : combinedFilter));
    }
#endif
}

void MpvPlaybackEngine::setEqualizerBand(int bandIndex, double gainDb) {
    if (bandIndex < 0 || bandIndex >= 10) return;
    double clamped = std::clamp(gainDb, -12.0, 12.0);
    bool enabled = false;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_equalizerBands[bandIndex] = clamped;
        enabled = m_equalizerEnabled;
    }
    if (enabled) {
        applyAudioFilters();
    }
}

double MpvPlaybackEngine::getEqualizerBand(int bandIndex) const {
    if (bandIndex < 0 || bandIndex >= 10) return 0.0;
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_equalizerBands[bandIndex];
}

void MpvPlaybackEngine::setEqualizerEnabled(bool enabled) {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_equalizerEnabled = enabled;
    }
    applyAudioFilters();
}

bool MpvPlaybackEngine::isEqualizerEnabled() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_equalizerEnabled;
}

void MpvPlaybackEngine::resetEqualizer() {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_equalizerBands = std::vector<double>(10, 0.0);
    }
    applyAudioFilters();
}

void MpvPlaybackEngine::setAudioNormalization(bool enabled) {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_audioNormalizationEnabled = enabled;
    }
    applyAudioFilters();
}

bool MpvPlaybackEngine::isAudioNormalizationEnabled() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_audioNormalizationEnabled;
}

void MpvPlaybackEngine::setDeinterlacing(const std::string& mode) {
    std::string mpvMode = "no";
    if (mode == "on" || mode == "yes") {
        mpvMode = "yes";
    } else if (mode == "auto") {
        mpvMode = "auto";
    } else {
        mpvMode = "no";
    }

#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "deinterlace", mpvMode.c_str());
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_deinterlaceMode = mode;
}

std::string MpvPlaybackEngine::getDeinterlacing() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_deinterlaceMode;
}

void MpvPlaybackEngine::setAspectRatio(const std::string& ratio) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::string val = (ratio == "default" || ratio.empty()) ? "-1" : ratio;
        mpv_set_property_string(m_mpv, "video-aspect-override", val.c_str());
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_aspectRatio = ratio;
}

std::string MpvPlaybackEngine::getAspectRatio() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_aspectRatio;
}

std::string MpvPlaybackEngine::getHwdecActive() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_hwdecActive;
}

std::string MpvPlaybackEngine::getVideoCodec() const {
#if defined(HAVE_MPV)
    if (m_mpv) {
        char* vc = mpv_get_property_string(m_mpv, "video-codec");
        if (vc) {
            std::string res(vc);
            mpv_free(vc);
            std::lock_guard<std::mutex> lock(m_stateMutex);
            m_videoCodec = res;
            return res;
        }
        char* vf = mpv_get_property_string(m_mpv, "video-format");
        if (vf) {
            std::string res(vf);
            mpv_free(vf);
            std::lock_guard<std::mutex> lock(m_stateMutex);
            m_videoCodec = res;
            return res;
        }
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    if (!m_videoCodec.empty()) {
        return m_videoCodec;
    }
    for (const auto& track : m_tracks) {
        if (track.type == "video" && !track.codec.empty()) {
            m_videoCodec = track.codec;
            return m_videoCodec;
        }
    }
    return m_videoCodec;
}

void MpvPlaybackEngine::setHwdecProfile(const std::string& profile) {
    Logger::info("Requesting hwdec profile change: " + profile);
#if defined(HAVE_MPV)
    if (m_mpv) {
        int err = mpv_set_property_string(m_mpv, "hwdec", profile.c_str());
        if (err < 0) {
            Logger::warning("Failed to set hwdec property: " + std::string(mpv_error_string(err)));
        }
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_requestedHwdec = profile;
}

std::string MpvPlaybackEngine::getRequestedHwdecProfile() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_requestedHwdec;
}

std::string MpvPlaybackEngine::getActiveHwdecDecoder() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_hwdecActive;
}

void MpvPlaybackEngine::setTlsCaFile(const std::string& path) {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_tlsCaFile = path;
    }
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "tls-ca-file", path.c_str());
        mpv_set_property_string(m_mpv, "tls-verify", "yes");
    }
#endif
    Logger::info("Configured TLS CA certificate bundle: " + path);
}

std::string MpvPlaybackEngine::getTlsCaFile() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_tlsCaFile;
}

void MpvPlaybackEngine::setLoopPointA(double seconds) {
    double clamped = std::max(0.0, seconds);
    std::string secStr = std::to_string(clamped);
    bool shouldActivate = false;
    double currentA = clamped;
    double currentB = -1.0;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_loopA = clamped;
        currentB = m_loopB;
        shouldActivate = (m_loopA >= 0.0 && m_loopB >= 0.0 && m_loopB > m_loopA);
        m_loopActive = shouldActivate;
    }
#if defined(HAVE_MPV)
    if (m_mpv) {
        if (shouldActivate) {
            mpv_set_property_string(m_mpv, "ab-loop-a", std::to_string(currentA).c_str());
            mpv_set_property_string(m_mpv, "ab-loop-b", std::to_string(currentB).c_str());
        } else {
            mpv_set_property_string(m_mpv, "ab-loop-a", secStr.c_str());
            mpv_set_property_string(m_mpv, "ab-loop-b", "no");
        }
    }
#endif
    showOsdMessage("Point A: " + secStr.substr(0, secStr.find('.') + 3) + "s", 1500);
}

void MpvPlaybackEngine::setLoopPointB(double seconds) {
    double clamped = std::max(0.0, seconds);
    std::string secStr = std::to_string(clamped);
    bool shouldActivate = false;
    double currentA = -1.0;
    double currentB = clamped;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_loopB = clamped;
        currentA = m_loopA;
        shouldActivate = (m_loopA >= 0.0 && m_loopB >= 0.0 && m_loopB > m_loopA);
        m_loopActive = shouldActivate;
    }
#if defined(HAVE_MPV)
    if (m_mpv) {
        if (shouldActivate) {
            mpv_set_property_string(m_mpv, "ab-loop-a", std::to_string(currentA).c_str());
            mpv_set_property_string(m_mpv, "ab-loop-b", std::to_string(currentB).c_str());
        } else {
            mpv_set_property_string(m_mpv, "ab-loop-a", "no");
            mpv_set_property_string(m_mpv, "ab-loop-b", "no");
        }
    }
#endif
    showOsdMessage("Point B: " + secStr.substr(0, secStr.find('.') + 3) + "s", 1500);
}

void MpvPlaybackEngine::clearLoopPointA() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "ab-loop-a", "no");
        mpv_set_property_string(m_mpv, "ab-loop-b", "no");
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_loopA = -1.0;
    m_loopActive = false;
    showOsdMessage("Point A cleared", 1500);
}

void MpvPlaybackEngine::clearLoopPointB() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "ab-loop-a", "no");
        mpv_set_property_string(m_mpv, "ab-loop-b", "no");
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_loopB = -1.0;
    m_loopActive = false;
    showOsdMessage("Point B cleared", 1500);
}

void MpvPlaybackEngine::clearLoop() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "ab-loop-a", "no");
        mpv_set_property_string(m_mpv, "ab-loop-b", "no");
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_loopA = -1.0;
    m_loopB = -1.0;
    m_loopActive = false;
    showOsdMessage("A-B repeat cleared", 1500);
}

double MpvPlaybackEngine::getLoopPointA() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_loopA;
}

double MpvPlaybackEngine::getLoopPointB() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_loopB;
}

bool MpvPlaybackEngine::isLoopActive() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_loopActive;
}

void MpvPlaybackEngine::toggleLoop() {
    bool hasBoth = false;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        hasBoth = (m_loopA >= 0.0 && m_loopB >= 0.0 && m_loopB > m_loopA);
    }

    if (hasBoth) {
        bool nowActive = false;
        double aVal = -1.0;
        double bVal = -1.0;
        {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            m_loopActive = !m_loopActive;
            nowActive = m_loopActive;
            aVal = m_loopA;
            bVal = m_loopB;
        }
#if defined(HAVE_MPV)
        if (m_mpv) {
            if (nowActive) {
                mpv_set_property_string(m_mpv, "ab-loop-a", std::to_string(aVal).c_str());
                mpv_set_property_string(m_mpv, "ab-loop-b", std::to_string(bVal).c_str());
            } else {
                mpv_set_property_string(m_mpv, "ab-loop-a", "no");
                mpv_set_property_string(m_mpv, "ab-loop-b", "no");
            }
        }
#endif
        showOsdMessage(nowActive ? "A-B repeat: Started" : "A-B repeat: Stopped", 1500);
    } else {
        clearLoop();
    }
}

bool MpvPlaybackEngine::captureFrame(const std::string& outputPath, CaptureMode mode) {
    if (!m_initialized.load() || !m_running.load()) {
        Logger::warning("Cannot capture frame: engine not initialized.");
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        if (m_state == PlaybackState::Stopped) {
            Logger::warning("Cannot capture frame: playback is stopped.");
            return false;
        }
    }

#if defined(HAVE_MPV)
    std::lock_guard<std::mutex> lock(m_captureMutex);
    if (!m_mpv) return false;

    const char* flag = "subtitles";
    switch (mode) {
        case CaptureMode::Video: flag = "video"; break;
        case CaptureMode::Subtitles: flag = "subtitles"; break;
        case CaptureMode::Window: flag = "window"; break;
    }

    const char* cmd[] = {"screenshot-to-file", outputPath.c_str(), flag, nullptr};
    int err = mpv_command(m_mpv, cmd);
    if (err < 0) {
        std::string errStr = mpv_error_string(err);
        Logger::warning("mpv screenshot-to-file failed: " + errStr + " (path: " + outputPath + ")");
        return false;
    }

    Logger::info("Frame captured successfully: " + outputPath + " [mode=" + std::string(flag) + "]");
    return true;
#else
    (void)outputPath;
    (void)mode;
    return true;
#endif
}

bool MpvPlaybackEngine::captureFrameAsync(const std::string& outputPath, CaptureMode mode, CaptureCallback callback) {
    if (!m_initialized.load() || !m_running.load()) {
        Logger::warning("Cannot capture frame: engine not initialized or stopping.");
        if (callback) callback(false, "Engine not initialized");
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        if (m_state == PlaybackState::Stopped) {
            Logger::warning("Cannot capture frame: playback is stopped.");
            if (callback) callback(false, "Playback is stopped");
            return false;
        }
    }

#if defined(HAVE_MPV)
    std::lock_guard<std::mutex> lock(m_captureMutex);
    if (!m_mpv) {
        if (callback) callback(false, "No active mpv handle");
        return false;
    }

    const char* flag = "subtitles";
    switch (mode) {
        case CaptureMode::Video: flag = "video"; break;
        case CaptureMode::Subtitles: flag = "subtitles"; break;
        case CaptureMode::Window: flag = "window"; break;
    }

    uint64_t capId = ++m_captureSeq;
    PendingCapture pending;
    pending.id = capId;
    pending.outputPath = outputPath;
    pending.mode = mode;
    pending.callback = std::move(callback);

    m_pendingCaptures[capId] = std::move(pending);

    const char* cmd[] = {"screenshot-to-file", outputPath.c_str(), flag, nullptr};
    int err = mpv_command_async(m_mpv, capId, cmd);
    if (err < 0) {
        std::string errStr = mpv_error_string(err);
        Logger::warning("mpv_command_async screenshot failed: " + errStr);
        auto it = m_pendingCaptures.find(capId);
        if (it != m_pendingCaptures.end()) {
            auto cb = std::move(it->second.callback);
            m_pendingCaptures.erase(it);
            if (cb) cb(false, errStr);
        }
        return false;
    }

    Logger::info("Dispatched async frame capture: " + outputPath + " (id=" + std::to_string(capId) + ")");
    return true;
#else
    (void)outputPath;
    (void)mode;
    if (callback) callback(true, "");
    return true;
#endif
}

void MpvPlaybackEngine::cancelPendingCaptures() {
    std::vector<PendingCapture> cancelled;
    {
        std::lock_guard<std::mutex> lock(m_captureMutex);
        for (auto& pair : m_pendingCaptures) {
            cancelled.push_back(std::move(pair.second));
        }
        m_pendingCaptures.clear();
#if defined(HAVE_MPV)
        if (m_mpv) {
            for (const auto& cap : cancelled) {
                mpv_abort_async_command(m_mpv, cap.id);
            }
        }
#endif
    }
    for (auto& cap : cancelled) {
        if (cap.callback) {
            cap.callback(false, "Capture cancelled");
        }
    }
}

PlaybackTelemetry MpvPlaybackEngine::getTelemetry() const {
    PlaybackTelemetry t;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        t.timePos = m_currentTime;
        t.duration = m_duration;
        t.audioDelay = m_audioDelay;
        t.videoCodec = m_videoCodec;
        t.hwdecCurrent = m_hwdecActive.empty() ? "no" : m_hwdecActive;
    }

#if defined(HAVE_MPV)
    if (m_mpv) {
        // 1. avsync
        double avsyncVal = 0.0;
        int err = mpv_get_property(m_mpv, "avsync", MPV_FORMAT_DOUBLE, &avsyncVal);
        if (err >= 0 && !std::isnan(avsyncVal)) {
            t.avsync = avsyncVal;
            t.avsyncValid = true;
        }

        // 2. total-avsync-change
        double totalChange = 0.0;
        err = mpv_get_property(m_mpv, "total-avsync-change", MPV_FORMAT_DOUBLE, &totalChange);
        if (err >= 0 && !std::isnan(totalChange)) {
            t.totalAvsyncChange = totalChange;
            t.totalAvsyncChangeValid = true;
        }

        // 3. audio-pts
        double ptsVal = 0.0;
        err = mpv_get_property(m_mpv, "audio-pts", MPV_FORMAT_DOUBLE, &ptsVal);
        if (err >= 0 && !std::isnan(ptsVal)) {
            t.audioPts = ptsVal;
            t.audioPtsValid = true;
        }

        // 4. time-pos
        double tpVal = 0.0;
        err = mpv_get_property(m_mpv, "time-pos", MPV_FORMAT_DOUBLE, &tpVal);
        if (err >= 0 && !std::isnan(tpVal)) {
            t.timePos = tpVal;
            t.timePosValid = true;
        }

        // 5. duration
        double durVal = 0.0;
        err = mpv_get_property(m_mpv, "duration", MPV_FORMAT_DOUBLE, &durVal);
        if (err >= 0 && !std::isnan(durVal) && durVal > 0.0) {
            t.duration = durVal;
        }

        // 6. Frame drop metrics
        int64_t dropCount = 0;
        if (mpv_get_property(m_mpv, "drop-frame-count", MPV_FORMAT_INT64, &dropCount) >= 0) {
            t.decoderDropFrameCount = dropCount;
        }
        int64_t voDropCount = 0;
        if (mpv_get_property(m_mpv, "vo-drop-frame-count", MPV_FORMAT_INT64, &voDropCount) >= 0) {
            t.voDropFrameCount = voDropCount;
        }
        int64_t mistimedCount = 0;
        if (mpv_get_property(m_mpv, "mistimed-frame-count", MPV_FORMAT_INT64, &mistimedCount) >= 0) {
            t.mistimedFrameCount = mistimedCount;
        }
        int64_t delayedCount = 0;
        if (mpv_get_property(m_mpv, "delayed-frame-count", MPV_FORMAT_INT64, &delayedCount) >= 0) {
            t.delayedFrameCount = delayedCount;
        }

        // 7. hwdec-current
        char* hw = mpv_get_property_string(m_mpv, "hwdec-current");
        if (hw) {
            t.hwdecCurrent = hw;
            mpv_free(hw);
        }

        // 8. video-codec
        char* vc = mpv_get_property_string(m_mpv, "video-codec");
        if (vc) {
            t.videoCodec = vc;
            mpv_free(vc);
        }

        // 9. audio-codec
        char* ac = mpv_get_property_string(m_mpv, "audio-codec");
        if (ac) {
            t.audioCodec = ac;
            mpv_free(ac);
        }

        // 10. estimated-vf-fps
        double fps = 0.0;
        if (mpv_get_property(m_mpv, "estimated-vf-fps", MPV_FORMAT_DOUBLE, &fps) >= 0 && !std::isnan(fps)) {
            t.estimatedVfFps = fps;
        }

        // 11. audio-delay
        double delay = 0.0;
        if (mpv_get_property(m_mpv, "audio-delay", MPV_FORMAT_DOUBLE, &delay) >= 0 && !std::isnan(delay)) {
            t.audioDelay = delay;
        }
    }
#endif

    return t;
}

void MpvPlaybackEngine::setOnStateChanged(StateChangedCallback cb) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_stateChangedListeners.clear();
    if (cb) {
        m_stateChangedListeners.push_back(std::move(cb));
    }
}

void MpvPlaybackEngine::addOnStateChanged(StateChangedCallback cb) {
    if (!cb) return;
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_stateChangedListeners.push_back(std::move(cb));
}

void MpvPlaybackEngine::setOnTimeChanged(TimeChangedCallback cb) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_timeChangedListeners.clear();
    if (cb) {
        m_timeChangedListeners.push_back(std::move(cb));
    }
}

void MpvPlaybackEngine::addOnTimeChanged(TimeChangedCallback cb) {
    if (!cb) return;
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_timeChangedListeners.push_back(std::move(cb));
}

void MpvPlaybackEngine::setOnTrackListChanged(TrackListChangedCallback cb) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_onTrackListChanged = std::move(cb);
}

void MpvPlaybackEngine::setOnError(ErrorCallback cb) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_onError = std::move(cb);
}

void MpvPlaybackEngine::addOnEndOfFile(EndOfFileCallback cb) {
    if (!cb) return;
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_endOfFileListeners.push_back(std::move(cb));
}

void MpvPlaybackEngine::clearOnEndOfFile() {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_endOfFileListeners.clear();
}

void MpvPlaybackEngine::setOnChaptersChanged(ChaptersChangedCallback cb) {
    std::lock_guard<std::mutex> lock(m_callbackMutex);
    m_onChaptersChanged = std::move(cb);
}

void MpvPlaybackEngine::setVideoRotation(int degrees) {
    int norm = ((degrees % 360) + 360) % 360;
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::string rotStr = std::to_string(norm);
        mpv_set_property_string(m_mpv, "video-rotate", rotStr.c_str());
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_videoRotation = norm;
}

int MpvPlaybackEngine::getVideoRotation() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoRotation;
}

void MpvPlaybackEngine::setAutoRotate(bool enabled) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "video-rotate", enabled ? "auto" : "no");
    }
#else
    (void)enabled;
#endif
}

void MpvPlaybackEngine::setColorRange(const std::string& range) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        std::string val = "auto";
        if (range.find("Limited") != std::string::npos || range == "limited") val = "limited";
        else if (range.find("Full") != std::string::npos || range == "full") val = "full";
        mpv_set_property_string(m_mpv, "video-output-levels", val.c_str());
    }
#else
    (void)range;
#endif
}

void MpvPlaybackEngine::setNetworkCacheKb(int kb) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        int64_t bytes = static_cast<int64_t>(std::clamp(kb, 512, 131072)) * 1024LL;
        mpv_set_property_async(m_mpv, 0, "demuxer-max-bytes", MPV_FORMAT_INT64, &bytes);
    }
#else
    (void)kb;
#endif
}

void MpvPlaybackEngine::setDecoderThreads(int threads) {
#if defined(HAVE_MPV)
    if (m_mpv) {
        int64_t val = std::max(0, threads);
        mpv_set_property_async(m_mpv, 0, "vd-lavc-threads", MPV_FORMAT_INT64, &val);
    }
#else
    (void)threads;
#endif
}

void MpvPlaybackEngine::setPreventScreenSaver(bool prevent) {
    PlaybackState st = PlaybackState::Stopped;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_preventScreenSaver = prevent;
        st = m_state;
    }
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "stop-screensaver", prevent ? "yes" : "no");
    }
#endif
    updateScreenSaverInhibit(st);
}

void MpvPlaybackEngine::updateScreenSaverInhibit(PlaybackState state) {
#ifdef _WIN32
    bool inhibit = false;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        inhibit = m_preventScreenSaver && (state == PlaybackState::Playing);
    }
    SetThreadExecutionState(inhibit ? (ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED)
                                    : ES_CONTINUOUS);
#else
    (void)state;
#endif
}

void MpvPlaybackEngine::setSubtitleMargin(int verticalPercent) {
    int clamped = std::clamp(verticalPercent, 0, 100);
#if defined(HAVE_MPV)
    if (m_mpv) {
        int64_t pos = clamped;
        mpv_set_property_async(m_mpv, 0, "sub-pos", MPV_FORMAT_INT64, &pos);
    }
#endif
}

void MpvPlaybackEngine::setNormalizerParams(double targetPeak, int maxGainDb) {
    double peak = std::clamp(targetPeak, 0.1, 1.0);
    int gain = std::clamp(maxGainDb, 1, 30);
    bool active = false;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_normTargetPeak = peak;
        m_normMaxGainDb = gain;
        active = m_audioNormalizationEnabled;
    }
    if (active) {
        applyAudioFilters();
    }
}

void MpvPlaybackEngine::setVideoColor(int brightness, int contrast, int saturation, int hue) {
    int cb = std::clamp(brightness, -100, 100);
    int cc = std::clamp(contrast, -100, 100);
    int cs = std::clamp(saturation, -100, 100);
    int ch = std::clamp(hue, -100, 100);
#if defined(HAVE_MPV)
    if (m_mpv) {
        double b = cb;
        double c = cc;
        double s = cs;
        double h = ch;
        mpv_set_property_async(m_mpv, 0, "brightness", MPV_FORMAT_DOUBLE, &b);
        mpv_set_property_async(m_mpv, 0, "contrast", MPV_FORMAT_DOUBLE, &c);
        mpv_set_property_async(m_mpv, 0, "saturation", MPV_FORMAT_DOUBLE, &s);
        mpv_set_property_async(m_mpv, 0, "hue", MPV_FORMAT_DOUBLE, &h);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_brightness = cb;
    m_contrast = cc;
    m_saturation = cs;
    m_hue = ch;
}

int MpvPlaybackEngine::getVideoBrightness() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_brightness;
}

int MpvPlaybackEngine::getVideoContrast() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_contrast;
}

int MpvPlaybackEngine::getVideoSaturation() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_saturation;
}

int MpvPlaybackEngine::getVideoHue() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_hue;
}

void MpvPlaybackEngine::setVideoZoom(double logZoom) {
    double clamped = std::clamp(logZoom, -1.5, 3.0);
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_async(m_mpv, 0, "video-zoom", MPV_FORMAT_DOUBLE, &clamped);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_videoZoom = clamped;
}

double MpvPlaybackEngine::getVideoZoom() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoZoom;
}

void MpvPlaybackEngine::setVideoPan(double panX, double panY) {
    double cx = std::clamp(panX, -1.0, 1.0);
    double cy = std::clamp(panY, -1.0, 1.0);
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_async(m_mpv, 0, "video-pan-x", MPV_FORMAT_DOUBLE, &cx);
        mpv_set_property_async(m_mpv, 0, "video-pan-y", MPV_FORMAT_DOUBLE, &cy);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_videoPanX = cx;
    m_videoPanY = cy;
}

double MpvPlaybackEngine::getVideoPanX() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoPanX;
}

double MpvPlaybackEngine::getVideoPanY() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoPanY;
}

void MpvPlaybackEngine::resetVideoZoomAndPan() {
    setVideoZoom(0.0);
    setVideoPan(0.0, 0.0);
}

void MpvPlaybackEngine::setVideoFillMode(bool fill) {
    double ps = fill ? 1.0 : 0.0;
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_async(m_mpv, 0, "panscan", MPV_FORMAT_DOUBLE, &ps);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_videoFillMode = fill;
}

bool MpvPlaybackEngine::isVideoFillMode() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoFillMode;
}

bool MpvPlaybackEngine::getVideoDimensions(int& width, int& height) const {
    width = 0;
    height = 0;
#if defined(HAVE_MPV)
    if (m_mpv) {
        int64_t w = 0, h = 0;
        if (mpv_get_property(m_mpv, "video-params/w", MPV_FORMAT_INT64, &w) >= 0 &&
            mpv_get_property(m_mpv, "video-params/h", MPV_FORMAT_INT64, &h) >= 0 &&
            w > 0 && h > 0) {
            width = static_cast<int>(w);
            height = static_cast<int>(h);
            return true;
        }
        if (mpv_get_property(m_mpv, "width", MPV_FORMAT_INT64, &w) >= 0 &&
            mpv_get_property(m_mpv, "height", MPV_FORMAT_INT64, &h) >= 0 &&
            w > 0 && h > 0) {
            width = static_cast<int>(w);
            height = static_cast<int>(h);
            return true;
        }
    }
#endif
    return false;
}

void MpvPlaybackEngine::setSubtitleStyle(const std::string& fontName, int fontSize, const std::string& fontColor, int borderSize) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    if (!fontName.empty()) {
        mpv_set_property_string(m_mpv, "sub-font", fontName.c_str());
    }
    if (fontSize > 0) {
        double sz = static_cast<double>(std::clamp(fontSize, 8, 128));
        mpv_set_property_async(m_mpv, 0, "sub-font-size", MPV_FORMAT_DOUBLE, &sz);
    }
    if (!fontColor.empty()) {
        mpv_set_property_string(m_mpv, "sub-color", fontColor.c_str());
    }
    if (borderSize >= 0) {
        double bs = static_cast<double>(std::clamp(borderSize, 0, 20));
        mpv_set_property_async(m_mpv, 0, "sub-border-size", MPV_FORMAT_DOUBLE, &bs);
    }
#else
    (void)fontName; (void)fontSize; (void)fontColor; (void)borderSize;
#endif
}

void MpvPlaybackEngine::setSubtitleStyleExtended(bool bold, bool italic, bool opaqueBox, int shadowOffset, bool renderInMargins) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "sub-bold", bold ? "yes" : "no");
    mpv_set_property_string(m_mpv, "sub-italic", italic ? "yes" : "no");
    mpv_set_property_string(m_mpv, "sub-border-style", opaqueBox ? "opaque-box" : "outline-and-shadow");
    double sh = static_cast<double>(std::clamp(shadowOffset, 0, 12));
    mpv_set_property_async(m_mpv, 0, "sub-shadow-offset", MPV_FORMAT_DOUBLE, &sh);
    mpv_set_property_string(m_mpv, "sub-use-margins", renderInMargins ? "yes" : "no");
#else
    (void)bold; (void)italic; (void)opaqueBox; (void)shadowOffset; (void)renderInMargins;
#endif
}

bool MpvPlaybackEngine::selectSecondarySubtitle(int trackId) {
#if defined(HAVE_MPV)
    if (!m_mpv) return false;
    if (trackId <= 0) {
        mpv_set_property_string(m_mpv, "secondary-sid", "no");
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_secondarySubId = -1;
        return true;
    }
    int64_t tid = trackId;
    int err = mpv_set_property_async(m_mpv, 0, "secondary-sid", MPV_FORMAT_INT64, &tid);
    if (err >= 0) {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_secondarySubId = trackId;
        return true;
    }
    return false;
#else
    (void)trackId;
    return false;
#endif
}

int MpvPlaybackEngine::getSecondarySubtitleId() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_secondarySubId;
}

void MpvPlaybackEngine::reloadSubtitles() {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    const char* cmd[] = {"sub-reload", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
#endif
}

void MpvPlaybackEngine::loadExternalAudio(const std::string& audioPath) {
    if (audioPath.empty()) return;
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    const char* cmd[] = {"audio-add", audioPath.c_str(), "select", nullptr};
    int err = mpv_command(m_mpv, cmd);
    if (err < 0) {
        Logger::error("Failed to load external audio: " + std::string(mpv_error_string(err)));
    } else {
        updateTracks();
    }
#endif
}

std::vector<ChapterInfo> MpvPlaybackEngine::getChapters() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_chapters;
}

int MpvPlaybackEngine::getCurrentChapter() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_currentChapter;
}

void MpvPlaybackEngine::jumpToChapter(int index) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    int64_t ch = index;
    mpv_set_property_async(m_mpv, 0, "chapter", MPV_FORMAT_INT64, &ch);
#else
    (void)index;
#endif
}

double MpvPlaybackEngine::getBufferedDuration() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_bufferedDuration;
}

MediaDetailedInfo MpvPlaybackEngine::getDetailedMediaInfo() const {
    MediaDetailedInfo info;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        info.filePath = m_currentMediaUri;
        info.videoCodec = m_videoCodec;
        info.hwdecCurrent = m_hwdecActive;
    }
#if defined(HAVE_MPV)
    if (!m_mpv) return info;

    auto readStr = [&](const char* prop) -> std::string {
        char* s = mpv_get_property_string(m_mpv, prop);
        if (!s) return {};
        std::string res(s);
        mpv_free(s);
        return res;
    };
    auto readI64 = [&](const char* prop) -> int64_t {
        int64_t v = 0;
        return (mpv_get_property(m_mpv, prop, MPV_FORMAT_INT64, &v) >= 0) ? v : 0;
    };
    auto readDbl = [&](const char* prop) -> double {
        double v = 0.0;
        return (mpv_get_property(m_mpv, prop, MPV_FORMAT_DOUBLE, &v) >= 0 && !std::isnan(v)) ? v : 0.0;
    };

    std::string p = readStr("path");
    if (!p.empty()) info.filePath = p;
    info.fileFormat = readStr("file-format");
    info.fileSizeBytes = readI64("file-size");
    info.mediaTitle = readStr("media-title");
    info.demuxer = readStr("current-demuxer");
    info.videoCodec = readStr("video-codec");
    info.videoWidth = static_cast<int>(readI64("video-params/w"));
    info.videoHeight = static_cast<int>(readI64("video-params/h"));
    info.fps = readDbl("estimated-vf-fps");
    info.pixelFormat = readStr("video-params/pixelformat");
    info.videoBitrate = readI64("video-bitrate");
    info.hwdecCurrent = readStr("hwdec-current");
    info.audioCodec = readStr("audio-codec");
    info.audioSampleRate = static_cast<int>(readI64("audio-params/samplerate"));
    info.audioChannels = static_cast<int>(readI64("audio-params/channel-count"));
    info.audioFormat = readStr("audio-params/format");
    info.audioBitrate = readI64("audio-bitrate");

    mpv_node metaNode;
    if (mpv_get_property(m_mpv, "metadata", MPV_FORMAT_NODE, &metaNode) >= 0) {
        if (metaNode.format == MPV_FORMAT_NODE_MAP && metaNode.u.list) {
            for (int i = 0; i < metaNode.u.list->num; ++i) {
                const char* k = metaNode.u.list->keys[i];
                mpv_node* v = &metaNode.u.list->values[i];
                if (k && v && v->format == MPV_FORMAT_STRING && v->u.string) {
                    info.metadata.emplace_back(k, v->u.string);
                }
            }
        }
        mpv_free_node_contents(&metaNode);
    }
#endif
    return info;
}

std::vector<AudioDeviceInfo> MpvPlaybackEngine::getAudioDevices() const {
    std::vector<AudioDeviceInfo> devices;
#if defined(HAVE_MPV)
    if (!m_mpv) return devices;
    mpv_node node;
    if (mpv_get_property(m_mpv, "audio-device-list", MPV_FORMAT_NODE, &node) >= 0) {
        if (node.format == MPV_FORMAT_NODE_ARRAY && node.u.list) {
            for (int i = 0; i < node.u.list->num; ++i) {
                mpv_node* item = &node.u.list->values[i];
                if (item->format == MPV_FORMAT_NODE_MAP && item->u.list) {
                    AudioDeviceInfo dev;
                    for (int j = 0; j < item->u.list->num; ++j) {
                        const char* k = item->u.list->keys[j];
                        mpv_node* v = &item->u.list->values[j];
                        if (std::strcmp(k, "name") == 0 && v->format == MPV_FORMAT_STRING) {
                            dev.name = v->u.string;
                        } else if (std::strcmp(k, "description") == 0 && v->format == MPV_FORMAT_STRING) {
                            dev.description = v->u.string;
                        }
                    }
                    if (!dev.name.empty()) {
                        devices.push_back(std::move(dev));
                    }
                }
            }
        }
        mpv_free_node_contents(&node);
    }
#endif
    return devices;
}

void MpvPlaybackEngine::setAudioDevice(const std::string& deviceName) {
    std::string target = deviceName.empty() ? "auto" : deviceName;
    if (target.rfind("Default", 0) == 0) target = "auto";
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "audio-device", target.c_str());
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_audioDevice = target;
}

std::string MpvPlaybackEngine::getAudioDevice() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_audioDevice;
}

void MpvPlaybackEngine::setSpeakerChannels(const std::string& channels, bool expandStereo) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    std::string chVal = "auto-safe";
    if (channels.find("Mono") != std::string::npos || channels == "mono") chVal = "mono";
    else if (channels.find("5.1") != std::string::npos) chVal = "5.1";
    else if (channels.find("7.1") != std::string::npos) chVal = "7.1";
    else if (channels.find("Stereo") != std::string::npos || channels == "stereo") {
        chVal = expandStereo ? "5.1" : "stereo";
    }
    mpv_set_property_string(m_mpv, "audio-channels", chVal.c_str());
#else
    (void)channels; (void)expandStereo;
#endif
}

void MpvPlaybackEngine::setAudioPassthrough(bool enabled) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "audio-spdif", enabled ? "ac3,dts,eac3,truehd,dts-hd" : "");
#else
    (void)enabled;
#endif
}

void MpvPlaybackEngine::setHttpOptions(const std::string& userAgent, const std::string& referer, const std::string& headers) {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    if (!userAgent.empty()) {
        mpv_set_property_string(m_mpv, "user-agent", userAgent.c_str());
    }
    if (!referer.empty()) {
        mpv_set_property_string(m_mpv, "referrer", referer.c_str());
    }
    if (!headers.empty()) {
        mpv_set_property_string(m_mpv, "http-header-fields", headers.c_str());
    }
#else
    (void)userAgent; (void)referer; (void)headers;
#endif
}

void MpvPlaybackEngine::applyVideoFilters() {
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    std::string vf;
    if (m_flipH && m_flipV) vf = "hflip,vflip";
    else if (m_flipH) vf = "hflip";
    else if (m_flipV) vf = "vflip";
    mpv_set_property_string(m_mpv, "vf", vf.c_str());
#endif
}

void MpvPlaybackEngine::setVideoFlip(bool horizontal, bool vertical) {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_flipH = horizontal;
        m_flipV = vertical;
    }
    applyVideoFilters();
}

bool MpvPlaybackEngine::isVideoFlipHorizontal() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_flipH;
}

bool MpvPlaybackEngine::isVideoFlipVertical() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_flipV;
}

void MpvPlaybackEngine::setVideoStretch(double scaleX, double scaleY) {
    double sx = std::clamp(scaleX, 0.25, 4.0);
    double sy = std::clamp(scaleY, 0.25, 4.0);
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_async(m_mpv, 0, "video-scale-x", MPV_FORMAT_DOUBLE, &sx);
        mpv_set_property_async(m_mpv, 0, "video-scale-y", MPV_FORMAT_DOUBLE, &sy);
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_videoScaleX = sx;
    m_videoScaleY = sy;
}

double MpvPlaybackEngine::getVideoScaleX() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoScaleX;
}

double MpvPlaybackEngine::getVideoScaleY() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_videoScaleY;
}

void MpvPlaybackEngine::setGlslShaders(const std::vector<std::string>& shaderPaths) {
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_glslShaders = shaderPaths;
    }
#if defined(HAVE_MPV)
    if (!m_mpv) return;
    if (shaderPaths.empty()) {
        mpv_set_property_string(m_mpv, "glsl-shaders", "");
        return;
    }
    std::vector<mpv_node> items(shaderPaths.size());
    for (size_t i = 0; i < shaderPaths.size(); ++i) {
        items[i].format = MPV_FORMAT_STRING;
        items[i].u.string = const_cast<char*>(shaderPaths[i].c_str());
    }
    mpv_node_list list{};
    list.num = static_cast<int>(items.size());
    list.values = items.data();
    mpv_node arr{};
    arr.format = MPV_FORMAT_NODE_ARRAY;
    arr.u.list = &list;
    mpv_set_property(m_mpv, "glsl-shaders", MPV_FORMAT_NODE, &arr);
#endif
}

std::vector<std::string> MpvPlaybackEngine::getGlslShaders() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_glslShaders;
}

bool MpvPlaybackEngine::startRecording(const std::string& outputPath) {
    if (outputPath.empty()) return false;
#if defined(HAVE_MPV)
    if (!m_mpv) return false;
    int err = mpv_set_property_string(m_mpv, "stream-record", outputPath.c_str());
    if (err < 0) {
        Logger::error("Failed to start recording: " + std::string(mpv_error_string(err)));
        return false;
    }
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_recording = true;
    return true;
#else
    (void)outputPath;
    return false;
#endif
}

void MpvPlaybackEngine::stopRecording() {
#if defined(HAVE_MPV)
    if (m_mpv) {
        mpv_set_property_string(m_mpv, "stream-record", "");
    }
#endif
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_recording = false;
}

bool MpvPlaybackEngine::isRecording() const {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_recording;
}

void MpvPlaybackEngine::notifyStateChanged(PlaybackState state) {
    updateScreenSaverInhibit(state);
    std::vector<StateChangedCallback> listeners;
    {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        listeners = m_stateChangedListeners;
    }
    for (const auto& cb : listeners) {
        if (cb) cb(state);
    }
}

void MpvPlaybackEngine::notifyTimeChanged(double currentTime, double duration) {
    std::vector<TimeChangedCallback> listeners;
    {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        listeners = m_timeChangedListeners;
    }
    for (const auto& cb : listeners) {
        if (cb) cb(currentTime, duration);
    }
}

void MpvPlaybackEngine::notifyError(PlaybackError error, const std::string& message) {
    ErrorCallback cb;
    {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        cb = m_onError;
    }
    if (cb) cb(error, message);
}

void MpvPlaybackEngine::notifyEndOfFile() {
    std::vector<EndOfFileCallback> listeners;
    {
        std::lock_guard<std::mutex> lock(m_callbackMutex);
        listeners = m_endOfFileListeners;
    }
    for (const auto& cb : listeners) {
        if (cb) cb();
    }
}

} // namespace Jonaki
