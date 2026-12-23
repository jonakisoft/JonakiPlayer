#include "PlaylistController.h"
#include <QUrl>
#include <QXmlStreamReader>
#include <QRegularExpression>
#include <map>
#include "ResumeStore.h"
#include "../playback/IPlaybackEngine.h"
#include "../core/Logger.h"
#include "../settings/SettingsManager.h"
#include "../network/UrlValidator.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QMetaObject>
#include <random>

#if defined(HAVE_FFMPEG)
extern "C" {
#include <libavformat/avformat.h>
}
#endif

namespace Jonaki {

PlaylistController::PlaylistController(IPlaybackEngine* engine, QObject* parent)
    : QObject(parent), m_engine(engine) {
    syncWithEngine();
    connect(&m_model, &QAbstractItemModel::rowsRemoved, this, &PlaylistController::reconcileCurrentIndexAndQueue);
    connect(&m_model, &QAbstractItemModel::rowsMoved, this, &PlaylistController::reconcileCurrentIndexAndQueue);
    connect(&m_model, &QAbstractItemModel::modelReset, this, &PlaylistController::reconcileCurrentIndexAndQueue);
}

void PlaylistController::setCurrentIndexExplicit(int index) {
    const int count = m_model.rowCount();
    if (index >= 0 && index < count) {
        m_currentIndex = index;
        if (const auto* it = m_model.getItem(index)) {
            m_currentFilePath = it->filePath;
            m_currentStartPosMs = it->startPosMs;
        }
    } else {
        m_currentIndex = -1;
        m_currentFilePath.clear();
        m_currentStartPosMs = -1;
    }
    clearQueue();
}

void PlaylistController::applyLoadedPlaylist(const std::vector<PlaylistItem>& items, int targetIndex) {
    m_currentIndex = -1;
    m_currentFilePath.clear();
    m_currentStartPosMs = -1;
    clearQueue();
    m_model.setItems(items);
    if (!items.empty()) {
        int clamped = (targetIndex >= 0 && targetIndex < static_cast<int>(items.size())) ? targetIndex : 0;
        m_currentIndex = clamped;
        m_currentFilePath = items[clamped].filePath;
        m_currentStartPosMs = items[clamped].startPosMs;
    }
}

bool PlaylistController::isCueSubTrack(const PlaylistItem* item) const {
    if (!item) return false;
    if (item->startPosMs > 0) return true;
    for (const auto& candidate : m_model.items()) {
        if (&candidate != item && candidate.filePath == item->filePath && candidate.startPosMs > 0) {
            return true;
        }
    }
    return false;
}

void PlaylistController::reconcileCurrentIndexAndQueue() {
    const int count = m_model.rowCount();
    int resolved = -1;
    if (!m_currentFilePath.empty()) {
        int pathOnlyMatch = -1;
        for (int i = 0; i < count; ++i) {
            const auto* it = m_model.getItem(i);
            if (it && it->filePath == m_currentFilePath) {
                if (m_currentStartPosMs < 0 || it->startPosMs == m_currentStartPosMs) {
                    resolved = i;
                    break;
                }
                if (pathOnlyMatch < 0) pathOnlyMatch = i;
            }
        }
        if (resolved < 0) resolved = pathOnlyMatch;
    }
    m_currentIndex = resolved;

    if (m_queueTokens.empty() && m_playbackQueue.empty()) return;

    std::vector<int> rebuiltQueue;
    std::vector<QueueToken> rebuiltTokens;
    std::vector<bool> used(static_cast<size_t>(count), false);
    const auto& items = m_model.items();

    for (const auto& tok : m_queueTokens) {
        int matchIdx = -1;
        // Prefer exact match on path, startPosMs, and item id
        for (int i = 0; i < count; ++i) {
            if (!used[i] && items[i].filePath == tok.filePath &&
                items[i].startPosMs == tok.startPosMs && items[i].id == tok.id) {
                matchIdx = i;
                break;
            }
        }
        // Fallback match without id (e.g. after model rebuild / file rename re-id)
        if (matchIdx < 0) {
            for (int i = 0; i < count; ++i) {
                if (!used[i] && items[i].filePath == tok.filePath &&
                    items[i].startPosMs == tok.startPosMs) {
                    matchIdx = i;
                    break;
                }
            }
        }
        if (matchIdx >= 0) {
            used[matchIdx] = true;
            rebuiltQueue.push_back(matchIdx);
            QueueToken updatedTok = tok;
            updatedTok.id = items[matchIdx].id;
            rebuiltTokens.push_back(std::move(updatedTok));
        }
    }

    if (rebuiltQueue != m_playbackQueue || rebuiltTokens.size() != m_queueTokens.size()) {
        m_playbackQueue.swap(rebuiltQueue);
        m_queueTokens.swap(rebuiltTokens);
        emit queueChanged();
    }
}

PlaylistController::~PlaylistController() {
    m_stopProbe.store(true, std::memory_order_release);
    if (m_probeThread.joinable()) {
        m_probeThread.join();
    }
}

void PlaylistController::syncWithEngine() {
    if (!m_engine) return;

    m_engine->addOnTimeChanged([this](double cur, double dur) {
        if (cur > 0.0) m_lastObservedTime = cur;
        if (dur > 0.0) {
            m_lastObservedDuration = dur;
            if (const PlaylistItem* item = m_model.getItem(m_currentIndex)) {
                if (item->durationMs <= 0) {
                    int row = m_currentIndex;
                    int64_t rawDurMs = static_cast<int64_t>(dur * 1000.0);
                    int64_t effectiveDurMs = (item->startPosMs > 0 && rawDurMs > item->startPosMs)
                                                 ? (rawDurMs - item->startPosMs)
                                                 : rawDurMs;
                    QMetaObject::invokeMethod(this, [this, row, effectiveDurMs]() {
                        m_model.updateDuration(row, effectiveDurMs);
                    }, Qt::QueuedConnection);
                }
            }
        }
    });

    // Track state transitions to save/clear resume position on stop/EOF
    m_engine->addOnStateChanged([this](PlaybackState state) {
        if (state == PlaybackState::Stopped) {
            saveCurrentResumePosition();
            m_lastObservedTime = 0.0;
            m_lastObservedDuration = 0.0;
        }
    });

    m_engine->addOnEndOfFile([this]() {
        const PlaylistItem* item = m_model.getItem(m_currentIndex);
        if (item && !isCueSubTrack(item)) {
            ResumeStore::instance().clearPosition(item->filePath);
        }
        QMetaObject::invokeMethod(this, [this]() {
            playNext(false);
        }, Qt::QueuedConnection);
    });
}

void PlaylistController::saveCurrentResumePosition() {
    if (!m_engine) return;
    const PlaylistItem* item = m_model.getItem(m_currentIndex);
    if (!item || isCueSubTrack(item)) return;

    double curTime = m_engine->getCurrentTime();
    double dur = m_engine->getDuration();
    if (curTime <= 0.0) curTime = m_lastObservedTime;
    if (dur <= 0.0) dur = m_lastObservedDuration;

    double minThreshold = static_cast<double>(SettingsManager::instance().getInt("Playback", "MinResumeThresholdSec", 10));
    bool remember = false;
    QString itemPath = QString::fromStdString(item->filePath);
    if (!UrlValidator::isValidMediaUrl(itemPath)) {
        static const QStringList audioExts = {"mp3", "flac", "wav", "aac", "ogg", "m4a", "opus", "wma", "ape", "alac", "aiff", "ac3", "dts"};
        const bool isAudio = audioExts.contains(QFileInfo(itemPath).suffix().toLower());
        remember = isAudio
                       ? SettingsManager::instance().getBool("Playback", "RememberAudioPositions", true)
                       : SettingsManager::instance().getBool("Playback", "RememberVideoPositions", true);
    }

    if (remember && curTime > 5.0 && (dur <= 0.0 || (dur - curTime) > minThreshold)) {
        ResumeStore::instance().savePosition(
            item->filePath,
            static_cast<int64_t>(curTime * 1000),
            static_cast<int64_t>(dur * 1000)
        );
    } else if (curTime > 0.0 && dur > 0.0 && (dur - curTime) <= minThreshold) {
        ResumeStore::instance().clearPosition(item->filePath);
    }
}

void PlaylistController::setPlaybackOrder(PlaybackOrder order) {
    if (m_order != order) {
        m_order = order;
        int rep = 0;
        if (order == PlaybackOrder::RepeatOne) rep = 1;
        else if (order == PlaybackOrder::RepeatAll) rep = 2;
        else if (order == PlaybackOrder::Shuffle) rep = 3;
        SettingsManager::instance().setInt("Playback", "RepeatMode", rep);
        emit playbackOrderChanged(order);
    }
}

bool PlaylistController::isSupportedMediaFile(const QString& path) {
    static const QStringList extensions = {
        "mp4", "mkv", "avi", "mov", "wmv", "flv", "webm", "ts", "m2ts",
        "mpg", "mpeg", "vob", "m4v", "3gp", "ogm", "rmvb", "asf", "divx",
        "mp3", "flac", "wav", "aac", "ogg", "m4a", "opus",
        "wma", "ape", "ac3", "dts", "alac", "aiff", "mka"
    };
    QFileInfo fi(path);
    return extensions.contains(fi.suffix().toLower());
}

void PlaylistController::probeMissingDurationsAsync() {
#if defined(HAVE_FFMPEG)
    if (m_probeThread.joinable()) {
        m_stopProbe.store(true, std::memory_order_release);
        m_probeThread.join();
    }
    m_stopProbe.store(false, std::memory_order_release);

    std::vector<std::pair<int, QString>> targets;
    const auto& items = m_model.items();
    for (int i = 0; i < static_cast<int>(items.size()) && targets.size() < 200; ++i) {
        if (items[i].durationMs > 0) continue;
        QString p = QString::fromStdString(items[i].filePath);
        if (!p.contains("://") && QFileInfo::exists(p)) {
            targets.emplace_back(i, p);
        }
    }
    if (targets.empty()) return;

    m_probeThread = std::thread([this, targets = std::move(targets)]() {
        for (const auto& entry : targets) {
            const int row = entry.first;
            const QString& path = entry.second;
            if (m_stopProbe.load(std::memory_order_acquire)) break;
            AVFormatContext* fmt = nullptr;
            if (avformat_open_input(&fmt, path.toUtf8().constData(), nullptr, nullptr) == 0 && fmt) {
                int64_t durMs = (fmt->duration != AV_NOPTS_VALUE && fmt->duration > 0)
                                    ? static_cast<int64_t>(fmt->duration / 1000)
                                    : 0;
                if (durMs <= 0 && avformat_find_stream_info(fmt, nullptr) >= 0 &&
                    fmt->duration != AV_NOPTS_VALUE && fmt->duration > 0) {
                    durMs = static_cast<int64_t>(fmt->duration / 1000);
                }
                avformat_close_input(&fmt);
                if (durMs > 0 && !m_stopProbe.load(std::memory_order_acquire)) {
                    QMetaObject::invokeMethod(this, [this, row, path, durMs]() {
                        const PlaylistItem* cur = m_model.getItem(row);
                        if (cur && QString::fromStdString(cur->filePath) == path) {
                            m_model.updateDuration(row, durMs);
                        }
                    }, Qt::QueuedConnection);
                }
            }
        }
    });
#endif
}

void PlaylistController::addPath(const QString& path) {
    if (UrlValidator::isValidMediaUrl(path)) {
        PlaylistItem item;
        item.id = m_model.rowCount() + 1;
        item.filePath = path.toStdString();
        item.title = UrlValidator::sanitizeForLogging(path).toStdString();
        m_model.addItem(item);
        return;
    }
    QFileInfo fi(path);
    QString ext = fi.suffix().toLower();
    if (ext == "dpl") {
        loadDpl(path);
    } else if (ext == "m3u" || ext == "m3u8") {
        loadM3u(path);
    } else if (ext == "pls") {
        loadPls(path);
    } else if (ext == "asx" || ext == "wax") {
        loadAsx(path);
    } else if (ext == "wpl" || ext == "zpl") {
        loadWpl(path);
    } else if (ext == "cue") {
        loadCue(path);
    } else if (ext == "xspf") {
        loadXspf(path);
    } else if (fi.isDir()) {
        addDirectoryRecursive(path);
    } else if (isSupportedMediaFile(path)) {
        PlaylistItem item;
        item.id = m_model.rowCount() + 1;
        item.filePath = path.toStdString();
        item.title = fi.completeBaseName().toStdString();
        m_model.addItem(item);
        probeMissingDurationsAsync();
    }
}

void PlaylistController::addPaths(const QStringList& paths) {
    std::vector<PlaylistItem> batch;
    batch.reserve(paths.size());
    int currentTotal = m_model.rowCount();
    for (const auto& p : paths) {
        if (UrlValidator::isValidMediaUrl(p)) {
            PlaylistItem item;
            item.id = ++currentTotal;
            item.filePath = p.toStdString();
            item.title = UrlValidator::sanitizeForLogging(p).toStdString();
            batch.push_back(std::move(item));
            continue;
        }
        QFileInfo fi(p);
        QString ext = fi.suffix().toLower();
        if (ext == "dpl") {
            loadDpl(p);
        } else if (ext == "m3u" || ext == "m3u8") {
            loadM3u(p);
        } else if (ext == "pls") {
            loadPls(p);
        } else if (ext == "asx" || ext == "wax") {
            loadAsx(p);
        } else if (ext == "wpl" || ext == "zpl") {
            loadWpl(p);
        } else if (ext == "cue") {
            loadCue(p);
        } else if (ext == "xspf") {
            loadXspf(p);
        } else if (fi.isDir()) {
            if (!batch.empty()) {
                m_model.addItems(batch);
                batch.clear();
                currentTotal = m_model.rowCount();
            }
            addDirectoryRecursive(p);
            currentTotal = m_model.rowCount();
        } else if (isSupportedMediaFile(p)) {
            PlaylistItem item;
            item.id = ++currentTotal;
            item.filePath = p.toStdString();
            item.title = fi.completeBaseName().toStdString();
            batch.push_back(std::move(item));
        }
    }
    if (!batch.empty()) {
        m_model.addItems(batch);
        probeMissingDurationsAsync();
    }
}

void PlaylistController::insertPathsAfterCurrent(const QStringList& paths) {
    int insertAt = (m_currentIndex >= 0 && m_currentIndex < m_model.rowCount()) ? (m_currentIndex + 1) : m_model.rowCount();
    int before = m_model.rowCount();
    addPaths(paths);
    int added = m_model.rowCount() - before;
    if (added > 0 && insertAt < before) {
        auto items = m_model.items();
        std::vector<PlaylistItem> moved(items.end() - added, items.end());
        items.erase(items.end() - added, items.end());
        items.insert(items.begin() + insertAt, moved.begin(), moved.end());
        m_model.setItems(items);
    }
}

void PlaylistController::addDirectoryRecursive(const QString& dirPath) {
    const bool recursive = SettingsManager::instance().getBool("Playback", "RecursiveFolderAdd", true);
    QDirIterator it(dirPath, QDir::Files | QDir::NoSymLinks,
                    recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    QStringList files;
    while (it.hasNext()) {
        QString file = it.next();
        if (isSupportedMediaFile(file)) {
            files.append(file);
        }
    }
    std::sort(files.begin(), files.end(), [](const QString& a, const QString& b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    std::vector<PlaylistItem> batch;
    batch.reserve(files.size());
    int currentTotal = m_model.rowCount();
    for (const QString& file : files) {
        PlaylistItem item;
        item.id = ++currentTotal;
        item.filePath = file.toStdString();
        item.title = QFileInfo(file).completeBaseName().toStdString();
        batch.push_back(std::move(item));
    }
    if (!batch.empty()) {
        m_model.addItems(batch);
        probeMissingDurationsAsync();
    }
}

bool PlaylistController::playIndex(int index) {
    const PlaylistItem* item = m_model.getItem(index);
    if (!item || !m_engine) return false;

    m_currentIndex = index;
    m_currentFilePath = item->filePath;
    m_currentStartPosMs = item->startPosMs;
    bool success = m_engine->loadMedia(item->filePath);
    if (success) {
        QString pathStr = QString::fromStdString(item->filePath);
        if (UrlValidator::isValidMediaUrl(pathStr)) {
            bool storeEnteredOnly = SettingsManager::instance().getBool("Network", "StoreEnteredUrlsOnly", true);
            if (!storeEnteredOnly) {
                QString historyRaw = QString::fromStdString(SettingsManager::instance().getString("Network", "RecentUrls", ""));
                QStringList urls = historyRaw.split(";;", Qt::SkipEmptyParts);
                int existing = urls.indexOf(pathStr);
                if (existing >= 0) urls.removeAt(existing);
                urls.prepend(pathStr);
                while (urls.size() > 20) urls.removeLast();
                SettingsManager::instance().setString("Network", "RecentUrls", urls.join(";;").toStdString());
            }
        }

        // Check for saved resume position
        m_lastObservedTime = 0.0;
        m_lastObservedDuration = 0.0;
        bool autoResume = SettingsManager::instance().getBool("Playback", "AutoResume", true);
        int64_t resumePosMs = 0;
        int64_t durMs = 0;
        if (item->startPosMs > 0) {
            m_engine->seek(item->startPosMs / 1000.0, true);
        } else if (autoResume && ResumeStore::instance().getPosition(item->filePath, resumePosMs, durMs) && resumePosMs > 5000) {
            double seekTargetSec = resumePosMs / 1000.0;
            Logger::info("Restoring resume position: " + std::to_string(seekTargetSec) + "s for " + UrlValidator::sanitizeForLogging(pathStr).toStdString());
            m_engine->seek(seekTargetSec, true);
        }

        emit currentItemChanged(m_currentIndex, item);
    }
    return success;
}

bool PlaylistController::playNext(bool userInitiated) {
    int total = m_model.rowCount();
    if (total == 0) return false;

    while (!m_playbackQueue.empty()) {
        int qIdx = m_playbackQueue.front();
        m_playbackQueue.erase(m_playbackQueue.begin());
        if (!m_queueTokens.empty()) {
            m_queueTokens.erase(m_queueTokens.begin());
        }
        emit queueChanged();
        if (qIdx >= 0 && qIdx < total) {
            return playIndex(qIdx);
        }
    }

    int nextIdx = m_currentIndex;
    switch (m_order) {
        case PlaybackOrder::Sequential:
            nextIdx++;
            if (nextIdx >= total) {
                emit playbackFinished();
                return false;
            }
            break;
        case PlaybackOrder::RepeatOne:
            if (userInitiated) {
                nextIdx = (nextIdx + 1) % total;
            }
            break;
        case PlaybackOrder::RepeatAll:
            nextIdx = (nextIdx + 1) % total;
            break;
        case PlaybackOrder::Shuffle: {
            if (total > 1) {
                std::random_device rd;
                std::mt19937 gen(rd());
                std::uniform_int_distribution<> dis(0, total - 1);
                nextIdx = dis(gen);
                if (nextIdx == m_currentIndex) {
                    nextIdx = (nextIdx + 1) % total;
                }
            }
            break;
        }
    }

    return playIndex(nextIdx);
}

bool PlaylistController::playPrevious() {
    int total = m_model.rowCount();
    if (total == 0) return false;

    int prevIdx = m_currentIndex - 1;
    if (prevIdx < 0) {
        prevIdx = (m_order == PlaybackOrder::RepeatAll) ? total - 1 : 0;
    }
    return playIndex(prevIdx);
}

void PlaylistController::enqueueIndex(int index) {
    const PlaylistItem* item = m_model.getItem(index);
    if (!item) return;
    if (std::find(m_playbackQueue.begin(), m_playbackQueue.end(), index) == m_playbackQueue.end()) {
        m_playbackQueue.push_back(index);
        m_queueTokens.push_back({item->filePath, item->startPosMs, item->id});
        emit queueChanged();
    }
}

void PlaylistController::clearQueue() {
    if (!m_playbackQueue.empty() || !m_queueTokens.empty()) {
        m_playbackQueue.clear();
        m_queueTokens.clear();
        emit queueChanged();
    }
}

int PlaylistController::queuePosition(int index) const {
    for (size_t i = 0; i < m_playbackQueue.size(); ++i) {
        if (m_playbackQueue[i] == index) return static_cast<int>(i) + 1;
    }
    return -1;
}

bool PlaylistController::loadDpl(const QString& filePath) {
    PlaylistData data;
    if (!DplPlaylistParser::parseFile(filePath.toStdString(), data)) {
        return false;
    }

    int targetIdx = -1;
    if (!data.playName.empty()) {
        for (int i = 0; i < static_cast<int>(data.items.size()); ++i) {
            if (data.items[i].filePath == data.playName) {
                targetIdx = i;
                break;
            }
        }
    }
    m_activeDplPath = filePath;
    applyLoadedPlaylist(data.items, targetIdx);
    return true;
}

bool PlaylistController::saveDpl(const QString& filePath) {
    PlaylistData data;
    const auto& items = m_model.items();
    data.items = items;
    data.topIndex = 0;
    data.savePlayPos = 1;

    if (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(items.size())) {
        data.playName = items[m_currentIndex].filePath;
        if (m_engine) {
            data.playTimeMs = static_cast<int64_t>(m_engine->getCurrentTime() * 1000);
        }
    }

    return DplPlaylistParser::serializeToFile(filePath.toStdString(), data);
}

bool PlaylistController::loadM3u(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QFileInfo m3uInfo(filePath);
    QDir baseDir = m3uInfo.dir();
    QTextStream in(&file);
    std::vector<PlaylistItem> items;
    QString pendingTitle;
    int64_t pendingDurationMs = 0;
    int nextId = 1;

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        if (line.startsWith("#EXTINF:", Qt::CaseInsensitive)) {
            int commaIdx = line.indexOf(',');
            QString durPart = (commaIdx >= 0) ? line.mid(8, commaIdx - 8).trimmed() : line.mid(8).trimmed();
            bool ok = false;
            double durSec = durPart.section(' ', 0, 0).toDouble(&ok);
            pendingDurationMs = (ok && durSec > 0.0) ? static_cast<int64_t>(durSec * 1000.0) : 0;
            pendingTitle = (commaIdx >= 0) ? line.mid(commaIdx + 1).trimmed() : QString();
            continue;
        }
        if (line.startsWith('#')) {
            continue;
        }

        QString resolvedPath = line;
        if (!UrlValidator::isValidMediaUrl(line) && !QFileInfo(line).isAbsolute()) {
            resolvedPath = QDir::cleanPath(baseDir.filePath(line));
        }

        PlaylistItem item;
        item.id = nextId++;
        item.filePath = resolvedPath.toStdString();
        item.title = !pendingTitle.isEmpty()
                         ? pendingTitle.toStdString()
                         : QFileInfo(resolvedPath).completeBaseName().toStdString();
        item.durationMs = pendingDurationMs;
        items.push_back(std::move(item));
        pendingTitle.clear();
        pendingDurationMs = 0;
    }

    if (items.empty()) {
        return false;
    }
    applyLoadedPlaylist(items, 0);
    return true;
}

bool PlaylistController::saveM3u(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&file);
    out << "#EXTM3U\n";
    for (const auto& item : m_model.items()) {
        int durSec = item.durationMs > 0 ? static_cast<int>(item.durationMs / 1000) : -1;
        QString title = QString::fromStdString(!item.title.empty() ? item.title : item.filePath);
        out << "#EXTINF:" << durSec << "," << title << "\n";
        out << QString::fromStdString(item.filePath) << "\n";
    }
    return true;
}

namespace {
QString resolvePlaylistTarget(const QString& raw, const QDir& baseDir) {
    QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) return {};
    if ((raw.contains("://") && UrlValidator::isOpenableStreamUrl(trimmed)) || QFileInfo(trimmed).isAbsolute()) {
        return trimmed;
    }
    return QDir::cleanPath(baseDir.filePath(trimmed));
}
} // namespace

bool PlaylistController::loadPls(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }
    QDir baseDir = QFileInfo(filePath).dir();
    struct PlsEntry {
        QString path;
        QString title;
        int64_t durationMs = 0;
    };
    std::map<int, PlsEntry> entries;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith(';') || line.startsWith('[')) {
            continue;
        }
        const int eq = line.indexOf('=');
        if (eq <= 0) continue;
        const QString key = line.left(eq).trimmed();
        const QString val = line.mid(eq + 1).trimmed();
        auto parseNumSuffix = [](const QString& k, const QString& prefix, int& outIdx) -> bool {
            if (!k.startsWith(prefix, Qt::CaseInsensitive)) return false;
            bool ok = false;
            outIdx = k.mid(prefix.size()).toInt(&ok);
            return ok && outIdx > 0;
        };
        int idx = 0;
        if (parseNumSuffix(key, "File", idx)) {
            entries[idx].path = resolvePlaylistTarget(val, baseDir);
        } else if (parseNumSuffix(key, "Title", idx)) {
            entries[idx].title = val;
        } else if (parseNumSuffix(key, "Length", idx)) {
            bool ok = false;
            int sec = val.toInt(&ok);
            if (ok && sec > 0) entries[idx].durationMs = static_cast<int64_t>(sec) * 1000;
        }
    }
    std::vector<PlaylistItem> items;
    int64_t nextId = 1;
    for (const auto& [idx, entry] : entries) {
        (void)idx;
        if (entry.path.isEmpty()) continue;
        PlaylistItem item;
        item.id = nextId++;
        item.filePath = entry.path.toStdString();
        item.title = !entry.title.isEmpty()
                         ? entry.title.toStdString()
                         : QFileInfo(entry.path).completeBaseName().toStdString();
        item.durationMs = entry.durationMs;
        items.push_back(std::move(item));
    }
    if (items.empty()) return false;
    applyLoadedPlaylist(items, 0);
    return true;
}

bool PlaylistController::loadAsx(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }
    QDir baseDir = QFileInfo(filePath).dir();
    std::vector<PlaylistItem> items;
    int64_t nextId = 1;

    QString pendingTitle;
    QString pendingHref;
    bool inEntry = false;
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString tag = xml.name().toString().toLower();
            if (tag == "entry") {
                inEntry = true;
                pendingTitle.clear();
                pendingHref.clear();
            } else if (inEntry && tag == "title") {
                pendingTitle = xml.readElementText().trimmed();
            } else if (inEntry && tag == "ref") {
                for (const auto& attr : xml.attributes()) {
                    if (attr.name().compare(QStringLiteral("href"), Qt::CaseInsensitive) == 0) {
                        QString candidate = resolvePlaylistTarget(attr.value().toString(), baseDir);
                        if (!candidate.isEmpty() && pendingHref.isEmpty()) {
                            pendingHref = candidate;
                        }
                    }
                }
            }
        } else if (xml.isEndElement() && xml.name().compare(QStringLiteral("entry"), Qt::CaseInsensitive) == 0) {
            if (!pendingHref.isEmpty()) {
                PlaylistItem item;
                item.id = nextId++;
                item.filePath = pendingHref.toStdString();
                item.title = !pendingTitle.isEmpty()
                                 ? pendingTitle.toStdString()
                                 : QFileInfo(pendingHref).completeBaseName().toStdString();
                items.push_back(std::move(item));
            }
            inEntry = false;
        }
    }
    if (items.empty()) return false;
    applyLoadedPlaylist(items, 0);
    return true;
}

bool PlaylistController::loadWpl(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }
    QDir baseDir = QFileInfo(filePath).dir();
    std::vector<PlaylistItem> items;
    int64_t nextId = 1;

    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name().compare(QStringLiteral("media"), Qt::CaseInsensitive) == 0) {
            QString src;
            for (const auto& attr : xml.attributes()) {
                if (attr.name().compare(QStringLiteral("src"), Qt::CaseInsensitive) == 0) {
                    src = resolvePlaylistTarget(attr.value().toString(), baseDir);
                    break;
                }
            }
            if (!src.isEmpty()) {
                PlaylistItem item;
                item.id = nextId++;
                item.filePath = src.toStdString();
                item.title = QFileInfo(src).completeBaseName().toStdString();
                items.push_back(std::move(item));
            }
        }
    }
    if (items.empty()) return false;
    applyLoadedPlaylist(items, 0);
    return true;
}

bool PlaylistController::loadCue(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }
    QDir baseDir = QFileInfo(filePath).dir();
    std::vector<PlaylistItem> items;
    QString currentAudioFile;
    QString albumPerformer;
    QString trackTitle;
    QString trackPerformer;
    bool inTrack = false;
    int64_t nextId = 1;

    auto unquote = [](QString s) {
        s = s.trimmed();
        if (s.size() >= 2 && s.startsWith('"') && s.endsWith('"')) {
            return s.mid(1, s.size() - 2);
        }
        return s;
    };

    static const QRegularExpression fileRx(R"(^FILE\s+\"([^\"]+)\"(?:\s+\S+)?|^FILE\s+(\S+)(?:\s+\S+)?)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression idxRx(R"(^INDEX\s+01\s+(\d+):(\d+):(\d+))", QRegularExpression::CaseInsensitiveOption);

    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        auto fm = fileRx.match(line);
        if (fm.hasMatch()) {
            QString rawFile = !fm.captured(1).isEmpty() ? fm.captured(1) : fm.captured(2);
            currentAudioFile = resolvePlaylistTarget(rawFile, baseDir);
            continue;
        }
        if (line.startsWith("TRACK ", Qt::CaseInsensitive)) {
            inTrack = true;
            trackTitle.clear();
            trackPerformer.clear();
            continue;
        }
        if (line.startsWith("TITLE ", Qt::CaseInsensitive)) {
            if (inTrack) trackTitle = unquote(line.mid(6));
            continue;
        }
        if (line.startsWith("PERFORMER ", Qt::CaseInsensitive)) {
            QString perf = unquote(line.mid(10));
            if (inTrack) trackPerformer = perf;
            else albumPerformer = perf;
            continue;
        }
        auto im = idxRx.match(line);
        if (im.hasMatch() && inTrack && !currentAudioFile.isEmpty()) {
            const int64_t mm = im.captured(1).toLongLong();
            const int64_t ss = im.captured(2).toLongLong();
            const int64_t ff = im.captured(3).toLongLong();
            const int64_t startMs = (mm * 60 + ss) * 1000 + (ff * 1000) / 75;

            if (!items.empty() && items.back().filePath == currentAudioFile.toStdString() && startMs > items.back().startPosMs) {
                items.back().durationMs = startMs - items.back().startPosMs;
            }
            PlaylistItem item;
            item.id = nextId++;
            item.filePath = currentAudioFile.toStdString();
            item.startPosMs = startMs;
            QString perf = !trackPerformer.isEmpty() ? trackPerformer : albumPerformer;
            QString label = !trackTitle.isEmpty() ? trackTitle : QFileInfo(currentAudioFile).completeBaseName();
            if (!perf.isEmpty() && !trackTitle.isEmpty()) label = perf + " - " + trackTitle;
            item.title = label.toStdString();
            items.push_back(std::move(item));
            inTrack = false;
        }
    }
    if (items.empty()) return false;
    applyLoadedPlaylist(items, 0);
    return true;
}

bool PlaylistController::loadXspf(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }
    QDir baseDir = QFileInfo(filePath).dir();
    std::vector<PlaylistItem> items;
    int64_t nextId = 1;

    bool inTrack = false;
    QString loc;
    QString title;
    int64_t durMs = 0;
    QXmlStreamReader xml(&file);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString tag = xml.name().toString().toLower();
            if (tag == "track") {
                inTrack = true;
                loc.clear();
                title.clear();
                durMs = 0;
            } else if (inTrack && tag == "location") {
                QString raw = xml.readElementText().trimmed();
                QUrl u(raw);
                if (u.isValid() && u.isLocalFile()) loc = u.toLocalFile();
                else if (raw.contains("://") && UrlValidator::isValidMediaUrl(raw)) loc = raw;
                else loc = resolvePlaylistTarget(QUrl::fromPercentEncoding(raw.toUtf8()), baseDir);
            } else if (inTrack && tag == "title") {
                title = xml.readElementText().trimmed();
            } else if (inTrack && tag == "duration") {
                bool ok = false;
                int64_t ms = xml.readElementText().trimmed().toLongLong(&ok);
                if (ok && ms > 0) durMs = ms;
            }
        } else if (xml.isEndElement() && xml.name().compare(QStringLiteral("track"), Qt::CaseInsensitive) == 0) {
            if (!loc.isEmpty()) {
                PlaylistItem item;
                item.id = nextId++;
                item.filePath = loc.toStdString();
                item.title = !title.isEmpty() ? title.toStdString() : QFileInfo(loc).completeBaseName().toStdString();
                item.durationMs = durMs;
                items.push_back(std::move(item));
            }
            inTrack = false;
        }
    }
    if (items.empty()) return false;
    applyLoadedPlaylist(items, 0);
    return true;
}

} // namespace Jonaki
