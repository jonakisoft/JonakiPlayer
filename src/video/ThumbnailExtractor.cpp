#include "ThumbnailExtractor.h"
#include <QFileInfo>
#include <QDir>
#include <algorithm>
#include <cmath>

#if defined(HAVE_FFMPEG)
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}
#endif

namespace Jonaki {

ThumbnailExtractor::ThumbnailExtractor(QObject* parent)
    : QObject(parent) {
    m_worker = std::thread(&ThumbnailExtractor::workerLoop, this);
}

ThumbnailExtractor::~ThumbnailExtractor() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = true;
        m_hasPending = false;
    }
    m_cv.notify_all();
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

void ThumbnailExtractor::setMediaPath(const QString& path) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_mediaPath != path) {
        m_mediaPath = path;
        m_cache.clear();
        m_hasPending = false;
        ++m_requestSeq;
    }
}

void ThumbnailExtractor::clear() {
    setMediaPath(QString());
}

void ThumbnailExtractor::requestThumbnail(double timeSec, const QSize& maxSize) {
    if (timeSec < 0.0) return;
    int bucket = static_cast<int>(std::floor(timeSec));

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_mediaPath.isEmpty() || m_mediaPath.contains("://")) {
            return;
        }
        auto it = m_cache.find(bucket);
        if (it != m_cache.end() && !it.value().isNull()) {
            emit thumbnailReady(timeSec, it.value());
            return;
        }
        m_pendingTime = timeSec;
        m_pendingSize = maxSize;
        m_hasPending = true;
        ++m_requestSeq;
    }
    m_cv.notify_one();
}

namespace {
#if defined(HAVE_FFMPEG)
struct ReusableFfDecoder {
    QString openPath;
    AVFormatContext* fmt = nullptr;
    AVCodecContext* ctx = nullptr;
    AVStream* stream = nullptr;
    int streamIdx = -1;
    AVPacket* pkt = nullptr;
    AVFrame* frame = nullptr;

    ~ReusableFfDecoder() { close(); }

    void close() {
        if (pkt) av_packet_free(&pkt);
        if (frame) av_frame_free(&frame);
        if (ctx) avcodec_free_context(&ctx);
        if (fmt) avformat_close_input(&fmt);
        stream = nullptr;
        streamIdx = -1;
        openPath.clear();
    }

    bool ensureOpen(const QString& path) {
        if (openPath == path && fmt && ctx && streamIdx >= 0) {
            return true;
        }
        close();
        if (path.isEmpty() || !QFileInfo::exists(path)) return false;
        if (avformat_open_input(&fmt, path.toUtf8().constData(), nullptr, nullptr) < 0 || !fmt) {
            close();
            return false;
        }
        if (avformat_find_stream_info(fmt, nullptr) < 0) {
            close();
            return false;
        }
#if LIBAVFORMAT_VERSION_MAJOR >= 59
        const AVCodec* codec = nullptr;
#else
        AVCodec* codec = nullptr;
#endif
        streamIdx = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
        if (streamIdx < 0 || !codec) {
            close();
            return false;
        }
        stream = fmt->streams[streamIdx];
        ctx = avcodec_alloc_context3(codec);
        if (!ctx || avcodec_parameters_to_context(ctx, stream->codecpar) < 0) {
            close();
            return false;
        }
        ctx->thread_count = 1;
        if (avcodec_open2(ctx, codec, nullptr) < 0) {
            close();
            return false;
        }
        pkt = av_packet_alloc();
        frame = av_frame_alloc();
        if (!pkt || !frame) {
            close();
            return false;
        }
        openPath = path;
        return true;
    }

    QImage decodeAt(double timeSec, const QSize& maxSize) {
        if (!fmt || !ctx || !stream || !pkt || !frame || streamIdx < 0) return {};
        int64_t seekTarget = static_cast<int64_t>(timeSec / av_q2d(stream->time_base));
        av_seek_frame(fmt, streamIdx, seekTarget, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(ctx);

        QImage result;
        int reads = 0;
        while (reads++ < 180 && av_read_frame(fmt, pkt) >= 0) {
            if (pkt->stream_index == streamIdx && avcodec_send_packet(ctx, pkt) >= 0) {
                if (avcodec_receive_frame(ctx, frame) >= 0) {
                    int outW = maxSize.width();
                    int outH = std::max(1, static_cast<int>(std::llround(
                        static_cast<double>(outW) * frame->height / std::max(1, frame->width))));
                    if (outH > maxSize.height()) {
                        outH = maxSize.height();
                        outW = std::max(1, static_cast<int>(std::llround(
                            static_cast<double>(outH) * frame->width / std::max(1, frame->height))));
                    }

                    SwsContext* sws = sws_getContext(
                        frame->width, frame->height, static_cast<AVPixelFormat>(frame->format),
                        outW, outH, AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
                    if (sws) {
                        QImage img(outW, outH, QImage::Format_RGBA8888);
                        uint8_t* dstData[4] = {img.bits(), nullptr, nullptr, nullptr};
                        int dstLinesize[4] = {static_cast<int>(img.bytesPerLine()), 0, 0, 0};
                        sws_scale(sws, frame->data, frame->linesize, 0, frame->height, dstData, dstLinesize);
                        sws_freeContext(sws);
                        result = img;
                    }
                    av_packet_unref(pkt);
                    break;
                }
            }
            av_packet_unref(pkt);
        }
        return result;
    }
};
#endif
} // namespace

void ThumbnailExtractor::workerLoop() {
#if defined(HAVE_FFMPEG)
    ReusableFfDecoder session;
#endif
    while (true) {
        QString path;
        double targetTime = 0.0;
        QSize targetSize;
        uint64_t seq = 0;

        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_cv.wait(lock, [this]() { return m_stop || m_hasPending; });
            if (m_stop) return;
            path = m_mediaPath;
            targetTime = m_pendingTime;
            targetSize = m_pendingSize;
            seq = m_requestSeq;
            m_hasPending = false;
        }

        QImage img;
#if defined(HAVE_FFMPEG)
        if (session.ensureOpen(path)) {
            img = session.decodeAt(targetTime, targetSize);
        } else {
            session.close();
        }
#endif
        if (!img.isNull()) {
            bool emitNow = false;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (m_mediaPath == path) {
                    if (m_cache.size() >= 64) {
                        m_cache.erase(m_cache.begin());
                    }
                    m_cache.insert(static_cast<int>(std::floor(targetTime)), img);
                    emitNow = (seq == m_requestSeq);
                }
            }
            if (emitNow) {
                emit thumbnailReady(targetTime, img);
            }
        }
    }
}

QImage ThumbnailExtractor::decodeFrameAt(const QString& path, double timeSec, const QSize& maxSize) {
#if defined(HAVE_FFMPEG)
    ReusableFfDecoder session;
    if (!session.ensureOpen(path)) return {};
    return session.decodeAt(timeSec, maxSize);
#else
    (void)path; (void)timeSec; (void)maxSize;
    return {};
#endif
}

std::vector<QImage> ThumbnailExtractor::extractFramesBatch(
    const QString& path,
    const std::vector<double>& timesSec,
    const QSize& maxSize,
    const std::atomic<bool>* cancelFlag,
    const std::function<void(int done, int total)>& progressCb) {
    std::vector<QImage> results;
    results.resize(timesSec.size());
#if defined(HAVE_FFMPEG)
    ReusableFfDecoder session;
    if (!session.ensureOpen(path)) return results;
    const int total = static_cast<int>(timesSec.size());
    for (int i = 0; i < total; ++i) {
        if (cancelFlag && cancelFlag->load(std::memory_order_acquire)) break;
        results[i] = session.decodeAt(timesSec[i], maxSize);
        if (progressCb) progressCb(i + 1, total);
    }
#else
    (void)path; (void)maxSize; (void)cancelFlag; (void)progressCb;
#endif
    return results;
}

QImage ThumbnailExtractor::extractCoverArt(const QString& path, const QSize& maxSize) {
    if (path.isEmpty() || !QFileInfo::exists(path)) return {};
#if defined(HAVE_FFMPEG)
    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, path.toUtf8().constData(), nullptr, nullptr) == 0 && fmt) {
        for (unsigned i = 0; i < fmt->nb_streams; ++i) {
            AVStream* st = fmt->streams[i];
            if (st && (st->disposition & AV_DISPOSITION_ATTACHED_PIC) && st->attached_pic.size > 0) {
                QImage pic = QImage::fromData(st->attached_pic.data, st->attached_pic.size);
                if (!pic.isNull()) {
                    avformat_close_input(&fmt);
                    return pic.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                }
            }
        }
        avformat_close_input(&fmt);
    }
#endif
    // Fallback to standard folder cover art images
    QFileInfo fi(path);
    QDir d = fi.dir();
    static const char* coverNames[] = {"cover.jpg", "cover.png", "folder.jpg", "folder.png", "front.jpg", "front.png"};
    for (const char* name : coverNames) {
        QString cand = d.filePath(QString::fromLatin1(name));
        if (QFileInfo::exists(cand)) {
            QImage pic(cand);
            if (!pic.isNull()) {
                return pic.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
        }
    }
    return {};
}

} // namespace Jonaki
