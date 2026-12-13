#include "ThumbnailExtractor.h"
#include <QFileInfo>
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

void ThumbnailExtractor::workerLoop() {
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

        QImage img = decodeFrameAt(path, targetTime, targetSize);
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
    if (path.isEmpty() || !QFileInfo::exists(path)) return {};

    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, path.toUtf8().constData(), nullptr, nullptr) < 0 || !fmt) {
        return {};
    }
    struct FmtGuard {
        AVFormatContext** f;
        ~FmtGuard() { if (*f) avformat_close_input(f); }
    } fmtGuard{&fmt};

    if (avformat_find_stream_info(fmt, nullptr) < 0) return {};

#if LIBAVFORMAT_VERSION_MAJOR >= 59
    const AVCodec* codec = nullptr;
#else
    AVCodec* codec = nullptr;
#endif
    int streamIdx = av_find_best_stream(fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &codec, 0);
    if (streamIdx < 0 || !codec) return {};

    AVStream* st = fmt->streams[streamIdx];
    AVCodecContext* ctx = avcodec_alloc_context3(codec);
    if (!ctx) return {};
    struct CtxGuard {
        AVCodecContext** c;
        ~CtxGuard() { if (*c) avcodec_free_context(c); }
    } ctxGuard{&ctx};

    if (avcodec_parameters_to_context(ctx, st->codecpar) < 0) return {};
    ctx->thread_count = 1;
    if (avcodec_open2(ctx, codec, nullptr) < 0) return {};

    int64_t seekTarget = static_cast<int64_t>(timeSec / av_q2d(st->time_base));
    av_seek_frame(fmt, streamIdx, seekTarget, AVSEEK_FLAG_BACKWARD);
    avcodec_flush_buffers(ctx);

    AVPacket* pkt = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    struct PktFrameGuard {
        AVPacket** p;
        AVFrame** f;
        ~PktFrameGuard() {
            if (*p) av_packet_free(p);
            if (*f) av_frame_free(f);
        }
    } pfGuard{&pkt, &frame};
    if (!pkt || !frame) return {};

    QImage result;
    int reads = 0;
    while (reads++ < 180 && av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == streamIdx) {
            if (avcodec_send_packet(ctx, pkt) >= 0) {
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
        }
        av_packet_unref(pkt);
    }
    return result;
#else
    (void)path; (void)timeSec; (void)maxSize;
    return {};
#endif
}

} // namespace Jonaki
