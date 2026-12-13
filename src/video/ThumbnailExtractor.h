#pragma once

#include <QObject>
#include <QImage>
#include <QString>
#include <QMap>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace Jonaki {

/**
 * @brief Background FFmpeg frame extractor for seekbar hover thumbnail previews.
 * Coalesces rapid hover requests so only the latest hovered timestamp is decoded.
 */
class ThumbnailExtractor : public QObject {
    Q_OBJECT

public:
    explicit ThumbnailExtractor(QObject* parent = nullptr);
    ~ThumbnailExtractor() override;

    void setMediaPath(const QString& path);
    void requestThumbnail(double timeSec, const QSize& maxSize = QSize(160, 90));
    void clear();

signals:
    void thumbnailReady(double timeSec, const QImage& image);

private:
    void workerLoop();
    QImage decodeFrameAt(const QString& path, double timeSec, const QSize& maxSize);

    std::thread m_worker;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    bool m_stop = false;
    bool m_hasPending = false;
    QString m_mediaPath;
    double m_pendingTime = -1.0;
    QSize m_pendingSize{160, 90};
    uint64_t m_requestSeq = 0;

    // Small bucketed cache (quantized to whole seconds)
    QMap<int, QImage> m_cache;
};

} // namespace Jonaki
