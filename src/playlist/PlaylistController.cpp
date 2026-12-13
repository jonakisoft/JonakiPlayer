#include "PlaylistController.h"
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
#include <random>

namespace Jonaki {

PlaylistController::PlaylistController(IPlaybackEngine* engine, QObject* parent)
    : QObject(parent), m_engine(engine) {
    syncWithEngine();
}

void PlaylistController::syncWithEngine() {
    if (!m_engine) return;

    m_engine->addOnTimeChanged([this](double cur, double dur) {
        if (cur > 0.0) m_lastObservedTime = cur;
        if (dur > 0.0) m_lastObservedDuration = dur;
    });

    // Track state transitions to save/clear resume position on stop/EOF
    m_engine->addOnStateChanged([this](PlaybackState state) {
        if (state == PlaybackState::Stopped) {
            const PlaylistItem* item = m_model.getItem(m_currentIndex);
            if (item) {
                double curTime = m_engine->getCurrentTime();
                double dur = m_engine->getDuration();
                if (curTime <= 0.0) curTime = m_lastObservedTime;
                if (dur <= 0.0) dur = m_lastObservedDuration;

                double minThreshold = static_cast<double>(SettingsManager::instance().getInt("Playback", "MinResumeThresholdSec", 10));
                bool remember = UrlValidator::isValidMediaUrl(QString::fromStdString(item->filePath))
                                    ? false
                                    : SettingsManager::instance().getBool("Playback", "RememberVideoPositions", true);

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
            m_lastObservedTime = 0.0;
            m_lastObservedDuration = 0.0;
        }
    });

    m_engine->addOnEndOfFile([this]() {
        const PlaylistItem* item = m_model.getItem(m_currentIndex);
        if (item) {
            ResumeStore::instance().clearPosition(item->filePath);
        }
        QMetaObject::invokeMethod(this, [this]() {
            playNext();
        }, Qt::QueuedConnection);
    });
}

void PlaylistController::setPlaybackOrder(PlaybackOrder order) {
    if (m_order != order) {
        m_order = order;
        int rep = 0;
        if (order == PlaybackOrder::RepeatOne) rep = 1;
        else if (order == PlaybackOrder::RepeatAll) rep = 2;
        SettingsManager::instance().setInt("Playback", "RepeatMode", rep);
        emit playbackOrderChanged(order);
    }
}

bool PlaylistController::isSupportedMediaFile(const QString& path) const {
    static const QStringList extensions = {
        "mp4", "mkv", "avi", "mov", "wmv", "flv", "webm", "ts", "m2ts",
        "mp3", "flac", "wav", "aac", "ogg", "m4a", "opus"
    };
    QFileInfo fi(path);
    return extensions.contains(fi.suffix().toLower());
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
    } else if (fi.isDir()) {
        addDirectoryRecursive(path);
    } else if (isSupportedMediaFile(path)) {
        PlaylistItem item;
        item.id = m_model.rowCount() + 1;
        item.filePath = path.toStdString();
        item.title = fi.completeBaseName().toStdString();
        m_model.addItem(item);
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
        } else if (fi.isDir()) {
            addDirectoryRecursive(p);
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
    QDirIterator it(dirPath, QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    std::vector<PlaylistItem> batch;
    int currentTotal = m_model.rowCount();
    while (it.hasNext()) {
        QString file = it.next();
        if (isSupportedMediaFile(file)) {
            PlaylistItem item;
            item.id = ++currentTotal;
            item.filePath = file.toStdString();
            item.title = QFileInfo(file).completeBaseName().toStdString();
            batch.push_back(std::move(item));
        }
    }
    if (!batch.empty()) {
        m_model.addItems(batch);
    }
}

bool PlaylistController::playIndex(int index) {
    const PlaylistItem* item = m_model.getItem(index);
    if (!item || !m_engine) return false;

    m_currentIndex = index;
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
        if (autoResume && ResumeStore::instance().getPosition(item->filePath, resumePosMs, durMs) && resumePosMs > 5000) {
            double seekTargetSec = resumePosMs / 1000.0;
            Logger::info("Restoring resume position: " + std::to_string(seekTargetSec) + "s for " + UrlValidator::sanitizeForLogging(pathStr).toStdString());
            m_engine->seek(seekTargetSec, true);
        }

        emit currentItemChanged(m_currentIndex, item);
    }
    return success;
}

bool PlaylistController::playNext() {
    int total = m_model.rowCount();
    if (total == 0) return false;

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

bool PlaylistController::loadDpl(const QString& filePath) {
    PlaylistData data;
    if (!DplPlaylistParser::parseFile(filePath.toStdString(), data)) {
        return false;
    }

    m_model.setItems(data.items);
    m_activeDplPath = filePath;

    if (!data.playName.empty()) {
        for (int i = 0; i < static_cast<int>(data.items.size()); ++i) {
            if (data.items[i].filePath == data.playName) {
                m_currentIndex = i;
                break;
            }
        }
    }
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
    m_model.setItems(items);
    m_currentIndex = 0;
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

} // namespace Jonaki
