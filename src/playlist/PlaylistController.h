#pragma once

#include "PlaylistModel.h"
#include <QObject>
#include <QStringList>
#include <atomic>
#include <thread>
#include <vector>

namespace Jonaki {

class IPlaybackEngine;

enum class PlaybackOrder {
    Sequential,
    RepeatOne,
    RepeatAll,
    Shuffle
};

/**
 * @brief Controller managing playlist navigation, file scanning, playback synchronization,
 * and persistence.
 */
class PlaylistController : public QObject {
    Q_OBJECT

public:
    explicit PlaylistController(IPlaybackEngine* engine, QObject* parent = nullptr);
    ~PlaylistController() override;

    PlaylistModel* model() { return &m_model; }
    const PlaylistModel* model() const { return &m_model; }

    int currentIndex() const { return m_currentIndex; }
    void setCurrentIndexExplicit(int index);
    PlaybackOrder playbackOrder() const { return m_order; }
    void setPlaybackOrder(PlaybackOrder order);

    // Navigation
    bool playIndex(int index);
    bool playNext(bool userInitiated = false);
    bool playPrevious();

    // Playback Queue (PotPlayer Q / Ctrl+Alt+Q)
    void enqueueIndex(int index);
    void clearQueue();
    const std::vector<int>& playbackQueue() const { return m_playbackQueue; }
    int queuePosition(int index) const;

    // Adding media
    void addPath(const QString& path);
    void addPaths(const QStringList& paths);
    void insertPathsAfterCurrent(const QStringList& paths);
    void addDirectoryRecursive(const QString& dirPath);
    static bool isSupportedMediaFile(const QString& path);
    void probeMissingDurationsAsync();

    // Persistence & Resume
    void saveCurrentResumePosition();
    bool loadDpl(const QString& filePath);
    bool saveDpl(const QString& filePath);
    bool loadM3u(const QString& filePath);
    bool saveM3u(const QString& filePath);
    bool loadPls(const QString& filePath);
    bool loadAsx(const QString& filePath);
    bool loadWpl(const QString& filePath);
    bool loadCue(const QString& filePath);
    bool loadXspf(const QString& filePath);

signals:
    void currentItemChanged(int index, const PlaylistItem* item);
    void playbackOrderChanged(PlaybackOrder order);
    void playbackFinished();
    void queueChanged();

private:
    struct QueueToken {
        std::string filePath;
        int64_t startPosMs = 0;
        int64_t id = 0;
    };

    void syncWithEngine();
    void reconcileCurrentIndexAndQueue();
    void applyLoadedPlaylist(const std::vector<PlaylistItem>& items, int targetIndex = 0);
    bool isCueSubTrack(const PlaylistItem* item) const;

    IPlaybackEngine* m_engine = nullptr;
    PlaylistModel m_model;
    int m_currentIndex = -1;
    std::string m_currentFilePath;
    int64_t m_currentStartPosMs = -1;
    PlaybackOrder m_order = PlaybackOrder::Sequential;
    std::vector<int> m_playbackQueue;
    std::vector<QueueToken> m_queueTokens;

    QString m_activeDplPath;
    double m_lastObservedTime = 0.0;
    double m_lastObservedDuration = 0.0;
    std::atomic<bool> m_stopProbe{false};
    std::thread m_probeThread;
};

} // namespace Jonaki
