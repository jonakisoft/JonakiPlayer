#include "SubtitleBrowserDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../subtitles/SubtitleManager.h"
#include "../settings/SettingsManager.h"
#include "../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QGuiApplication>
#include <QClipboard>
#include <QTextStream>
#include <QStringDecoder>
#include <QRegularExpression>
#include <algorithm>

#if defined(HAVE_FFMPEG)
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
}
#endif

namespace Jonaki {

static double parseTimestampSec(const QString& ts) {
    QString s = ts.trimmed();
    s.replace(',', '.');
    QStringList parts = s.split(':');
    if (parts.size() == 2) {
        return parts[0].toDouble() * 60.0 + parts[1].toDouble();
    }
    if (parts.size() == 3) {
        return parts[0].toDouble() * 3600.0 + parts[1].toDouble() * 60.0 + parts[2].toDouble();
    }
    return -1.0;
}

static QString fmtCueTime(double sec) {
    if (sec < 0.0) sec = 0.0;
    int t = static_cast<int>(sec);
    int ms = static_cast<int>((sec - t) * 1000.0);
    return QString::asprintf("%02d:%02d:%02d.%03d", t / 3600, (t % 3600) / 60, t % 60, ms);
}

static QString fmtSrtTime(double sec) {
    if (sec < 0.0) sec = 0.0;
    int t = static_cast<int>(sec);
    int ms = static_cast<int>(std::round((sec - t) * 1000.0));
    if (ms >= 1000) { ++t; ms -= 1000; }
    return QString::asprintf("%02d:%02d:%02d,%03d", t / 3600, (t % 3600) / 60, t % 60, ms);
}

std::vector<SubtitleCue> SubtitleBrowserDialog::parseSubtitleFile(const QString& path,
                                                                  double fps,
                                                                  const QString& encoding) {
    std::vector<SubtitleCue> cues;
    if (path.isEmpty() || !QFileInfo::exists(path)) return cues;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return cues;
    const QByteArray raw = file.readAll();
    file.close();

    QString content;
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
        content = QString::fromUtf16(reinterpret_cast<const char16_t*>(raw.constData() + 2), (raw.size() - 2) / 2);
    } else if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFE && static_cast<unsigned char>(raw[1]) == 0xFF) {
        QStringDecoder dec(QStringDecoder::Utf16BE);
        content = dec.isValid() ? dec.decode(raw.mid(2)) : QString::fromUtf8(raw.mid(2));
    } else {
        QByteArray utf8Payload = raw;
        if (utf8Payload.size() >= 3 &&
            static_cast<unsigned char>(utf8Payload[0]) == 0xEF &&
            static_cast<unsigned char>(utf8Payload[1]) == 0xBB &&
            static_cast<unsigned char>(utf8Payload[2]) == 0xBF) {
            utf8Payload = utf8Payload.mid(3);
        }
        if (encoding.isEmpty() || encoding.compare("UTF-8", Qt::CaseInsensitive) == 0) {
            content = QString::fromUtf8(utf8Payload);
        } else if (encoding.compare("System", Qt::CaseInsensitive) == 0) {
            content = QString::fromLocal8Bit(utf8Payload);
        } else {
            QString mappedEnc = encoding;
            if (encoding.compare("CP949", Qt::CaseInsensitive) == 0) mappedEnc = "EUC-KR";
            else if (encoding.compare("Shift-JIS", Qt::CaseInsensitive) == 0) mappedEnc = "Shift_JIS";
            QStringDecoder decoder(mappedEnc.toUtf8().constData());
            if (!decoder.isValid()) decoder = QStringDecoder(encoding.toUtf8().constData());
            if (decoder.isValid()) {
                content = decoder.decode(utf8Payload);
            } else {
                content = QString::fromLocal8Bit(utf8Payload);
            }
        }
    }

    QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "ass" || ext == "ssa") {
        const QStringList lines = content.split('\n');
        static const QRegularExpression tagRx(R"(\{[^}]*\})");
        for (QString line : lines) {
            line = line.trimmed();
            if (!line.startsWith("Dialogue:", Qt::CaseInsensitive)) continue;
            QString body = line.mid(9).trimmed();
            QStringList cols = body.split(',');
            if (cols.size() < 10) continue;
            double start = parseTimestampSec(cols[1]);
            double end = parseTimestampSec(cols[2]);
            QString txt = cols.mid(9).join(',');
            txt.replace("\\N", " ").replace("\\n", " ").remove(tagRx);
            if (start >= 0.0) {
                cues.push_back({start, std::max(start, end), txt.trimmed()});
            }
        }
        return cues;
    }

    if (ext == "sub") {
        // MicroDVD {startFrame}{endFrame}text
        static const QRegularExpression microRx(R"(^\{(\d+)\}\{(\d+)\}(.+)$)");
        static const QRegularExpression pipeRx(R"(\|)");
        const double safeFps = (fps > 1.0) ? fps : 23.976;
        for (QString line : content.split('\n')) {
            line = line.trimmed();
            auto m = microRx.match(line);
            if (!m.hasMatch()) continue;
            double start = m.captured(1).toDouble() / safeFps;
            double end = m.captured(2).toDouble() / safeFps;
            QString txt = m.captured(3).replace(pipeRx, " ").trimmed();
            if (!txt.isEmpty()) {
                cues.push_back({start, std::max(start, end), txt});
            }
        }
        return cues;
    }

    if (ext == "lrc") {
        static const QRegularExpression lrcRx(R"(\[(\d+):(\d+(?:\.\d+)?)\])");
        struct LrcLine { double sec; QString text; };
        std::vector<LrcLine> rows;
        for (const QString& rawLine : content.split('\n')) {
            QString clean = rawLine;
            clean.remove(lrcRx);
            clean = clean.trimmed();
            if (clean.isEmpty()) continue;
            auto it = lrcRx.globalMatch(rawLine);
            while (it.hasNext()) {
                auto m = it.next();
                double sec = m.captured(1).toDouble() * 60.0 + m.captured(2).toDouble();
                rows.push_back({sec, clean});
            }
        }
        std::sort(rows.begin(), rows.end(), [](const LrcLine& a, const LrcLine& b) { return a.sec < b.sec; });
        for (size_t i = 0; i < rows.size(); ++i) {
            double endSec = (i + 1 < rows.size()) ? rows[i + 1].sec : (rows[i].sec + 4.0);
            cues.push_back({rows[i].sec, std::max(rows[i].sec, endSec), rows[i].text});
        }
        return cues;
    }

    if (ext == "rt") {
        // RealText <Time begin="hh:mm:ss.xx" [end="..."]/>text
        static const QRegularExpression timeRx(
            R"(<Time\s+[^>]*begin\s*=\s*\"([^\"]+)\"(?:\s+[^>]*end\s*=\s*\"([^\"]+)\")?[^>]*>)",
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression htmlRx("<[^>]*>");
        auto it = timeRx.globalMatch(content);
        struct RtPt { double start; double end; int bodyStart; int tagStart; };
        std::vector<RtPt> pts;
        while (it.hasNext()) {
            auto m = it.next();
            double st = parseTimestampSec(m.captured(1));
            double en = m.captured(2).isEmpty() ? -1.0 : parseTimestampSec(m.captured(2));
            if (st >= 0.0) {
                pts.push_back({st, en, static_cast<int>(m.capturedEnd()), static_cast<int>(m.capturedStart())});
            }
        }
        for (size_t i = 0; i < pts.size(); ++i) {
            int bodyEnd = (i + 1 < pts.size()) ? pts[i + 1].tagStart : content.size();
            QString rawText = content.mid(pts[i].bodyStart, bodyEnd - pts[i].bodyStart);
            rawText.remove(htmlRx);
            rawText = rawText.simplified();
            if (!rawText.isEmpty()) {
                double endSec = (pts[i].end > pts[i].start)
                                    ? pts[i].end
                                    : ((i + 1 < pts.size()) ? pts[i + 1].start : (pts[i].start + 3.0));
                cues.push_back({pts[i].start, std::max(pts[i].start, endSec), rawText});
            }
        }
        return cues;
    }

    if (ext == "smi") {
        // SAMI <SYNC Start=ms><P ...>text
        static const QRegularExpression syncRx(R"(<SYNC\s+Start\s*=\s*(\d+)\s*>)", QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression htmlRx("<[^>]*>");
        auto it = syncRx.globalMatch(content);
        struct SyncPt { double sec; int bodyStart; int tagStart; };
        std::vector<SyncPt> pts;
        while (it.hasNext()) {
            auto m = it.next();
            pts.push_back({m.captured(1).toDouble() / 1000.0, static_cast<int>(m.capturedEnd()), static_cast<int>(m.capturedStart())});
        }
        for (size_t i = 0; i < pts.size(); ++i) {
            int bodyEnd = (i + 1 < pts.size()) ? pts[i + 1].tagStart : content.size();
            QString raw = content.mid(pts[i].bodyStart, bodyEnd - pts[i].bodyStart);
            raw.replace("&nbsp;", " ", Qt::CaseInsensitive);
            raw.remove(htmlRx);
            raw = raw.simplified();
            if (!raw.isEmpty()) {
                double endSec = (i + 1 < pts.size()) ? pts[i + 1].sec : (pts[i].sec + 3.0);
                cues.push_back({pts[i].sec, std::max(pts[i].sec, endSec), raw});
            }
        }
        return cues;
    }

    // SRT / VTT block parser
    QString norm = content;
    norm.replace("\r\n", "\n");
    const QStringList blocks = norm.split(QRegularExpression("\n{2,}"), Qt::SkipEmptyParts);
    static const QRegularExpression htmlRx("<[^>]*>");
    for (const QString& blk : blocks) {
        QStringList lines = blk.split('\n', Qt::SkipEmptyParts);
        int arrowIdx = -1;
        for (int i = 0; i < lines.size(); ++i) {
            if (lines[i].contains("-->")) {
                arrowIdx = i;
                break;
            }
        }
        if (arrowIdx < 0) continue;
        QStringList times = lines[arrowIdx].split("-->");
        if (times.size() < 2) continue;
        double start = parseTimestampSec(times[0].section(' ', 0, 0));
        double end = parseTimestampSec(times[1].trimmed().section(' ', 0, 0));
        QString text = lines.mid(arrowIdx + 1).join(" ").remove(htmlRx).trimmed();
        if (start >= 0.0 && !text.isEmpty()) {
            cues.push_back({start, std::max(start, end), text});
        }
    }
    return cues;
}

std::vector<SubtitleCue> SubtitleBrowserDialog::parseEmbeddedSubtitles(const QString& mediaPath, int subStreamIndex) {
    std::vector<SubtitleCue> cues;
#if defined(HAVE_FFMPEG)
    if (mediaPath.isEmpty() || !QFileInfo::exists(mediaPath)) return cues;
    AVFormatContext* fmt = nullptr;
    if (avformat_open_input(&fmt, mediaPath.toUtf8().constData(), nullptr, nullptr) < 0 || !fmt) {
        return cues;
    }
    struct FmtGuard {
        AVFormatContext** f;
        ~FmtGuard() { if (*f) avformat_close_input(f); }
    } fmtGuard{&fmt};

    if (avformat_find_stream_info(fmt, nullptr) < 0) return cues;

    int targetIdx = -1;
    int seenSubs = 0;
    for (unsigned i = 0; i < fmt->nb_streams; ++i) {
        if (fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE) {
            if (seenSubs == subStreamIndex) {
                targetIdx = static_cast<int>(i);
                break;
            }
            ++seenSubs;
        }
    }
    if (targetIdx < 0) return cues;

    AVStream* st = fmt->streams[targetIdx];
    const AVCodec* codec = avcodec_find_decoder(st->codecpar->codec_id);
    if (!codec) return cues;
    AVCodecContext* ctx = avcodec_alloc_context3(codec);
    if (!ctx) return cues;
    struct CtxGuard {
        AVCodecContext** c;
        ~CtxGuard() { if (*c) avcodec_free_context(c); }
    } ctxGuard{&ctx};

    if (avcodec_parameters_to_context(ctx, st->codecpar) < 0) return cues;
    if (avcodec_open2(ctx, codec, nullptr) < 0) return cues;

    AVPacket* pkt = av_packet_alloc();
    if (!pkt) return cues;
    struct PktGuard {
        AVPacket** p;
        ~PktGuard() { if (*p) av_packet_free(p); }
    } pktGuard{&pkt};

    static const QRegularExpression assTagRx(R"(\{[^}]*\})");
    int count = 0;
    while (count < 5000 && av_read_frame(fmt, pkt) >= 0) {
        if (pkt->stream_index == targetIdx) {
            AVSubtitle sub{};
            int gotSub = 0;
            if (avcodec_decode_subtitle2(ctx, &sub, &gotSub, pkt) >= 0 && gotSub) {
                double basePts = (pkt->pts != AV_NOPTS_VALUE) ? (pkt->pts * av_q2d(st->time_base)) : 0.0;
                double startSec = std::max(0.0, basePts + sub.start_display_time / 1000.0);
                double durSec = (sub.end_display_time > sub.start_display_time)
                                    ? ((sub.end_display_time - sub.start_display_time) / 1000.0)
                                    : (pkt->duration > 0 ? pkt->duration * av_q2d(st->time_base) : 3.0);
                for (unsigned r = 0; r < sub.num_rects; ++r) {
                    const AVSubtitleRect* rect = sub.rects[r];
                    if (!rect) continue;
                    QString text;
                    if (rect->type == SUBTITLE_TEXT && rect->text) {
                        text = QString::fromUtf8(rect->text).trimmed();
                    } else if (rect->type == SUBTITLE_ASS && rect->ass) {
                        QString assLine = QString::fromUtf8(rect->ass);
                        QStringList cols = assLine.split(',');
                        if (cols.size() >= 9) {
                            text = cols.mid(8).join(',');
                            text = text.replace("\\N", " ").replace("\\n", " ").remove(assTagRx).trimmed();
                        }
                    }
                    if (!text.isEmpty()) {
                        cues.push_back({startSec, startSec + std::max(0.5, durSec), text});
                        ++count;
                    }
                }
                avsubtitle_free(&sub);
            }
        }
        av_packet_unref(pkt);
    }
#else
    (void)mediaPath; (void)subStreamIndex;
#endif
    return cues;
}

SubtitleBrowserDialog::SubtitleBrowserDialog(IPlaybackEngine* engine,
                                             SubtitleManager* subtitles,
                                             const QString& subtitlePath,
                                             QWidget* parent)
    : QDialog(parent)
    , m_engine(engine)
    , m_subtitles(subtitles)
    , m_subtitlePath(subtitlePath) {
    if (!subtitlePath.isEmpty()) {
        double fps = m_engine ? m_engine->getTelemetry().estimatedVfFps : 23.976;
        m_cues = parseSubtitleFile(subtitlePath, fps);
    }
    int initialEmbIdx = 0;
    if (m_cues.empty() && m_engine) {
        int embCounter = 0;
        for (const auto& t : m_engine->getTracks()) {
            if (t.type == "sub" && !t.external) {
                if (t.selected) {
                    initialEmbIdx = embCounter;
                    break;
                }
                ++embCounter;
            }
        }
        std::string media = m_engine->getDetailedMediaInfo().filePath;
        if (!media.empty()) {
            m_cues = parseEmbeddedSubtitles(QString::fromStdString(media), initialEmbIdx);
        }
    }
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        applyTheme(*m);
    }
    populateTable();

    m_highlightTimer = new QTimer(this);
    m_highlightTimer->setInterval(450);
    connect(m_highlightTimer, &QTimer::timeout, this, &SubtitleBrowserDialog::highlightCurrentCue);
    if (m_engine && !m_cues.empty()) {
        m_highlightTimer->start();
        highlightCurrentCue();
    }
}

void SubtitleBrowserDialog::setupUi() {
    QString fileName = m_subtitlePath.isEmpty()
                           ? (m_cues.empty() ? "(No Text Subtitles Loaded)" : "(Embedded Subtitle Track)")
                           : QFileInfo(m_subtitlePath).fileName();
    setWindowTitle("Subtitle Browser / Sync (Alt+E) — " + fileName);
    resize(680, 460);
    setMinimumSize(480, 340);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    m_txtSearch = new QLineEdit(this);
    m_txtSearch->setPlaceholderText("Search subtitle cues... (Double-click time to seek; double-click text to edit)");
    m_txtSearch->setClearButtonEnabled(true);
    connect(m_txtSearch, &QLineEdit::textChanged, this, [this](const QString& txt) {
        populateTable(txt);
    });
    topRow->addWidget(m_txtSearch, 1);

    auto* btnCopyCue = new QPushButton("Copy Cue", this);
    connect(btnCopyCue, &QPushButton::clicked, this, [this]() {
        int row = m_table ? m_table->currentRow() : -1;
        if (row >= 0) {
            if (auto* it = m_table->item(row, 2)) {
                QGuiApplication::clipboard()->setText(it->text());
            }
        }
    });
    topRow->addWidget(btnCopyCue);

    m_cmbEncoding = new QComboBox(this);
    m_cmbEncoding->addItems({"UTF-8", "System", "windows-1252", "CP949", "Shift-JIS", "GB18030", "Big5", "windows-1251", "windows-1256"});
    m_cmbEncoding->setToolTip("Reload subtitle using selected text encoding");
    connect(m_cmbEncoding, &QComboBox::currentTextChanged, this, [this](const QString& enc) {
        if (m_engine) {
            std::string cp = "auto";
            if (enc.compare("UTF-8", Qt::CaseInsensitive) == 0) cp = "utf8";
            else if (enc.compare("CP949", Qt::CaseInsensitive) == 0) cp = "cp949";
            else if (enc.compare("Shift-JIS", Qt::CaseInsensitive) == 0) cp = "cp932";
            else if (enc.compare("GB18030", Qt::CaseInsensitive) == 0) cp = "gb18030";
            else if (enc.compare("Big5", Qt::CaseInsensitive) == 0) cp = "big5";
            else if (enc.compare("System", Qt::CaseInsensitive) != 0) cp = enc.toStdString();
            m_engine->setSubtitleCodepage(cp);
        }
        if (!m_subtitlePath.isEmpty()) {
            double fps = m_engine ? m_engine->getTelemetry().estimatedVfFps : 23.976;
            m_cues = parseSubtitleFile(m_subtitlePath, fps, enc);
            populateTable(m_txtSearch ? m_txtSearch->text() : QString());
        }
    });
    topRow->addWidget(m_cmbEncoding);

    m_cmbEmbTrack = new QComboBox(this);
    m_cmbEmbTrack->setToolTip("Load embedded container subtitle track by index");
    if (m_engine) {
        int subIdx = 0;
        for (const auto& t : m_engine->getTracks()) {
            if (t.type == "sub" && !t.external) {
                QString lbl = QString("Emb #%1: %2").arg(subIdx + 1).arg(QString::fromStdString(!t.title.empty() ? t.title : (!t.language.empty() ? t.language : "Track")));
                m_cmbEmbTrack->addItem(lbl, subIdx);
                if (t.selected && m_subtitlePath.isEmpty()) {
                    m_cmbEmbTrack->setCurrentIndex(m_cmbEmbTrack->count() - 1);
                }
                ++subIdx;
            }
        }
    }
    m_cmbEmbTrack->setVisible(m_cmbEmbTrack->count() > 0);
    connect(m_cmbEmbTrack, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_engine || idx < 0) return;
        int embIdx = m_cmbEmbTrack->itemData(idx).toInt();
        std::string media = m_engine->getDetailedMediaInfo().filePath;
        if (!media.empty()) {
            m_subtitlePath.clear();
            m_cues = parseEmbeddedSubtitles(QString::fromStdString(media), embIdx);
            populateTable(m_txtSearch ? m_txtSearch->text() : QString());
        }
    });
    topRow->addWidget(m_cmbEmbTrack);

    auto* btnMerge = new QPushButton("Append...", this);
    connect(btnMerge, &QPushButton::clicked, this, &SubtitleBrowserDialog::appendSubtitleFile);
    topRow->addWidget(btnMerge);

    auto* btnSave = new QPushButton("Save", this);
    btnSave->setShortcut(QKeySequence(Qt::ALT | Qt::Key_S));
    connect(btnSave, &QPushButton::clicked, this, &SubtitleBrowserDialog::saveSrtInPlace);
    topRow->addWidget(btnSave);

    auto* btnSaveAsVideo = new QPushButton("Save as Video Name", this);
    connect(btnSaveAsVideo, &QPushButton::clicked, this, &SubtitleBrowserDialog::saveAsVideoNameSrt);
    topRow->addWidget(btnSaveAsVideo);

    auto* btnExport = new QPushButton("Export .srt...", this);
    connect(btnExport, &QPushButton::clicked, this, &SubtitleBrowserDialog::exportSrt);
    topRow->addWidget(btnExport);

    auto* btnReload = new QPushButton("Reload", this);
    connect(btnReload, &QPushButton::clicked, this, [this]() {
        if (m_engine) m_engine->reloadSubtitles();
        if (!m_subtitlePath.isEmpty()) {
            double fps = m_engine ? m_engine->getTelemetry().estimatedVfFps : 23.976;
            QString enc = m_cmbEncoding ? m_cmbEncoding->currentText() : QStringLiteral("UTF-8");
            m_cues = parseSubtitleFile(m_subtitlePath, fps, enc);
        }
        populateTable(m_txtSearch->text());
    });
    topRow->addWidget(btnReload);
    root->addLayout(topRow);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(3);
    m_table->setHorizontalHeaderLabels({"Start", "End", "Subtitle Text"});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    m_table->setColumnWidth(0, 96);
    m_table->setColumnWidth(1, 96);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int col) {
        if (col == 2) return; // allow inline editing of text column
        if (!m_engine || row < 0) return;
        QTableWidgetItem* it = m_table->item(row, 0);
        if (!it) return;
        double startSec = it->data(Qt::UserRole).toDouble();
        m_engine->seek(startSec, true);
    });
    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (m_populating || !item || item->column() != 2) return;
        int cueIdx = item->data(Qt::UserRole).toInt();
        if (cueIdx >= 0 && cueIdx < static_cast<int>(m_cues.size())) {
            m_cues[cueIdx].text = item->text();
        }
    });
    root->addWidget(m_table, 1);

    const double step = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
    auto* bottomRow = new QHBoxLayout();
    auto* btnLess = new QPushButton(QString("Sync -%1s").arg(step, 0, 'g', 3), this);
    auto* btnReset = new QPushButton("Reset Sync", this);
    auto* btnMore = new QPushButton(QString("Sync +%1s").arg(step, 0, 'g', 3), this);
    m_lblSync = new QLabel(this);
    auto updateSyncLbl = [this]() {
        double d = m_engine ? m_engine->getSubtitleDelay() : 0.0;
        m_lblSync->setText(QString::asprintf("Delay: %+.1f s", d));
    };
    updateSyncLbl();

    connect(btnLess, &QPushButton::clicked, this, [this, updateSyncLbl, step]() {
        if (m_subtitles) m_subtitles->adjustDelay(-step);
        else if (m_engine) m_engine->setSubtitleDelay(m_engine->getSubtitleDelay() - step);
        updateSyncLbl();
    });
    connect(btnReset, &QPushButton::clicked, this, [this, updateSyncLbl]() {
        if (m_subtitles) m_subtitles->resetDelay();
        else if (m_engine) m_engine->setSubtitleDelay(0.0);
        updateSyncLbl();
    });
    connect(btnMore, &QPushButton::clicked, this, [this, updateSyncLbl, step]() {
        if (m_subtitles) m_subtitles->adjustDelay(step);
        else if (m_engine) m_engine->setSubtitleDelay(m_engine->getSubtitleDelay() + step);
        updateSyncLbl();
    });

    auto* cmbFpsConvert = new QComboBox(this);
    cmbFpsConvert->addItem("FPS Convert...");
    cmbFpsConvert->addItem("23.976 -> 25.000", 23.976 / 25.0);
    cmbFpsConvert->addItem("25.000 -> 23.976", 25.0 / 23.976);
    cmbFpsConvert->addItem("23.976 -> 29.970", 23.976 / 29.97);
    cmbFpsConvert->addItem("29.970 -> 23.976", 29.97 / 23.976);
    connect(cmbFpsConvert, &QComboBox::currentIndexChanged, this, [this, cmbFpsConvert](int idx) {
        if (idx <= 0) return;
        double factor = cmbFpsConvert->itemData(idx).toDouble();
        scaleCueTimings(factor);
        cmbFpsConvert->setCurrentIndex(0);
    });

    auto* btnClose = new QPushButton("Close", this);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    bottomRow->addWidget(btnLess);
    bottomRow->addWidget(btnReset);
    bottomRow->addWidget(btnMore);
    bottomRow->addWidget(m_lblSync);
    bottomRow->addWidget(cmbFpsConvert);
    bottomRow->addStretch();
    bottomRow->addWidget(btnClose);
    root->addLayout(bottomRow);
}

void SubtitleBrowserDialog::scaleCueTimings(double factor) {
    if (factor <= 0.0 || m_cues.empty()) return;
    for (auto& c : m_cues) {
        c.startSec *= factor;
        c.endSec *= factor;
    }
    populateTable(m_txtSearch ? m_txtSearch->text() : QString());
}

void SubtitleBrowserDialog::appendSubtitleFile() {
    QString extra = QFileDialog::getOpenFileName(
        this, "Append / Merge Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi *.lrc *.rt)");
    if (extra.isEmpty()) return;
    double fps = m_engine ? m_engine->getTelemetry().estimatedVfFps : 23.976;
    QString enc = m_cmbEncoding ? m_cmbEncoding->currentText() : QStringLiteral("UTF-8");
    auto more = parseSubtitleFile(extra, fps, enc);
    if (more.empty()) return;
    m_cues.insert(m_cues.end(), more.begin(), more.end());
    std::sort(m_cues.begin(), m_cues.end(), [](const SubtitleCue& a, const SubtitleCue& b) {
        return a.startSec < b.startSec;
    });
    populateTable(m_txtSearch ? m_txtSearch->text() : QString());
}

void SubtitleBrowserDialog::populateTable(const QString& filter) {
    m_populating = true;
    m_table->setRowCount(0);
    for (int i = 0; i < static_cast<int>(m_cues.size()); ++i) {
        const auto& cue = m_cues[i];
        if (!filter.isEmpty() && !cue.text.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        int row = m_table->rowCount();
        m_table->insertRow(row);
        auto* startItem = new QTableWidgetItem(fmtCueTime(cue.startSec));
        startItem->setData(Qt::UserRole, cue.startSec);
        startItem->setFlags(startItem->flags() & ~Qt::ItemIsEditable);
        auto* endItem = new QTableWidgetItem(fmtCueTime(cue.endSec));
        endItem->setFlags(endItem->flags() & ~Qt::ItemIsEditable);
        auto* textItem = new QTableWidgetItem(cue.text);
        textItem->setData(Qt::UserRole, i);
        m_table->setItem(row, 0, startItem);
        m_table->setItem(row, 1, endItem);
        m_table->setItem(row, 2, textItem);
    }
    m_populating = false;
    if (m_engine && !m_cues.empty() && m_highlightTimer && !m_highlightTimer->isActive()) {
        m_highlightTimer->start();
        highlightCurrentCue();
    }
}

void SubtitleBrowserDialog::highlightCurrentCue() {
    if (!m_engine || !m_table || m_table->rowCount() == 0) return;
    double cur = m_engine->getCurrentTime() - m_engine->getSubtitleDelay();
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto* it0 = m_table->item(r, 0);
        auto* it2 = m_table->item(r, 2);
        if (!it0 || !it2) continue;
        int cueIdx = it2->data(Qt::UserRole).toInt();
        if (cueIdx >= 0 && cueIdx < static_cast<int>(m_cues.size())) {
            if (cur >= m_cues[cueIdx].startSec && cur <= m_cues[cueIdx].endSec) {
                if (m_table->currentRow() != r) {
                    m_table->selectRow(r);
                    m_table->scrollToItem(it0, QAbstractItemView::PositionAtCenter);
                }
                return;
            }
        }
    }
}

bool SubtitleBrowserDialog::writeSrtFile(const QString& outPath) {
    if (m_cues.empty() || outPath.isEmpty()) return false;
    double delay = m_engine ? m_engine->getSubtitleDelay() : 0.0;
    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    QTextStream out(&f);
    for (int i = 0; i < static_cast<int>(m_cues.size()); ++i) {
        out << (i + 1) << "\n";
        out << fmtSrtTime(m_cues[i].startSec + delay) << " --> " << fmtSrtTime(m_cues[i].endSec + delay) << "\n";
        out << m_cues[i].text << "\n\n";
    }
    return true;
}

void SubtitleBrowserDialog::saveSrtInPlace() {
    if (m_cues.empty()) return;
    QString targetPath = m_subtitlePath;
    if (targetPath.isEmpty() || QFileInfo(targetPath).suffix().compare("srt", Qt::CaseInsensitive) != 0) {
        exportSrt();
        return;
    }
    const double delay = m_engine ? m_engine->getSubtitleDelay() : 0.0;
    if (writeSrtFile(targetPath) && m_engine) {
        if (std::abs(delay) > 1e-6) {
            for (auto& c : m_cues) {
                c.startSec = std::max(0.0, c.startSec + delay);
                c.endSec = std::max(c.startSec, c.endSec + delay);
            }
            populateTable(m_txtSearch ? m_txtSearch->text() : QString());
        }
        m_engine->setSubtitleDelay(0.0);
        if (m_lblSync) m_lblSync->setText("Delay: +0.0 s");
        m_engine->reloadSubtitles();
        m_engine->showOsdMessage("Subtitle saved: " + QFileInfo(targetPath).fileName().toStdString());
    }
}

void SubtitleBrowserDialog::saveAsVideoNameSrt() {
    if (m_cues.empty() || !m_engine) return;
    QString mediaPath = QString::fromStdString(m_engine->getDetailedMediaInfo().filePath);
    QFileInfo mi(mediaPath);
    if (mediaPath.isEmpty() || !mi.exists()) {
        exportSrt();
        return;
    }
    QString outPath = mi.dir().filePath(mi.completeBaseName() + ".srt");
    const bool alreadySame = (QFileInfo(m_subtitlePath).absoluteFilePath().compare(
                                  QFileInfo(outPath).absoluteFilePath(), Qt::CaseInsensitive) == 0);
    const double delay = m_engine->getSubtitleDelay();
    if (writeSrtFile(outPath)) {
        if (std::abs(delay) > 1e-6) {
            for (auto& c : m_cues) {
                c.startSec = std::max(0.0, c.startSec + delay);
                c.endSec = std::max(c.startSec, c.endSec + delay);
            }
            populateTable(m_txtSearch ? m_txtSearch->text() : QString());
        }
        m_subtitlePath = outPath;
        m_engine->setSubtitleDelay(0.0);
        if (m_lblSync) m_lblSync->setText("Delay: +0.0 s");
        if (alreadySame) {
            m_engine->reloadSubtitles();
        } else {
            m_engine->loadExternalSubtitle(outPath.toStdString());
        }
        m_engine->showOsdMessage("Saved as: " + QFileInfo(outPath).fileName().toStdString());
    }
}

void SubtitleBrowserDialog::exportSrt() {
    if (m_cues.empty()) return;
    QString defPath = m_subtitlePath.isEmpty()
                          ? "exported_subtitles.srt"
                          : (QFileInfo(m_subtitlePath).completeBaseName() + "_edited.srt");
    QString outPath = QFileDialog::getSaveFileName(this, "Export Subtitles as SRT", defPath, "SubRip (*.srt)");
    if (outPath.isEmpty()) return;

    if (writeSrtFile(outPath) && m_engine) {
        m_engine->showOsdMessage("Exported: " + QFileInfo(outPath).fileName().toStdString());
    }
}

void SubtitleBrowserDialog::applyTheme(const SkinThemeModel& model) {
    const auto& p = model.palette;
    QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
    QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
    QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
    QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
    QString btnBg = p.buttonHoverBackground.isValid() ? p.buttonHoverBackground.name() : "#2a2a32";
    QString accent = p.accentColor.isValid() ? p.accentColor.name() : "#f0b414";

    setStyleSheet(QString(
        "QDialog { background: %1; color: %2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; } "
        "QLabel { color: %2; } "
        "QLineEdit, QTableWidget { background: %4; color: %2; border: 1px solid %3; gridline-color: %3; } "
        "QHeaderView::section { background: %5; color: %2; border: 1px solid %3; padding: 4px; } "
        "QPushButton { background: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px 10px; } "
        "QPushButton:hover { border-color: %6; }"
    ).arg(bg, fg, border, listBg, btnBg, accent));
}

static QString fmtSrtTimePublic(double sec) {
    if (sec < 0.0) sec = 0.0;
    int totalMs = static_cast<int>(sec * 1000.0 + 0.5);
    int ms = totalMs % 1000;
    int s = (totalMs / 1000) % 60;
    int m = (totalMs / 60000) % 60;
    int h = totalMs / 3600000;
    return QString::asprintf("%02d:%02d:%02d,%03d", h, m, s, ms);
}

static bool writeQuickSrt(const QString& outPath, const std::vector<SubtitleCue>& cues, double delaySec) {
    if (cues.empty() || outPath.isEmpty()) return false;
    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    QTextStream out(&f);
    for (int i = 0; i < static_cast<int>(cues.size()); ++i) {
        out << (i + 1) << "\n";
        out << fmtSrtTimePublic(cues[i].startSec + delaySec) << " --> " << fmtSrtTimePublic(cues[i].endSec + delaySec) << "\n";
        out << cues[i].text << "\n\n";
    }
    return true;
}

static int resolveActiveEmbeddedSubOrder(IPlaybackEngine* engine) {
    if (!engine) return 0;
    int order = 0;
    for (const auto& tr : engine->getTracks()) {
        if (tr.type == "sub" && !tr.external) {
            if (tr.selected) return order;
            ++order;
        }
    }
    return 0;
}

bool SubtitleBrowserDialog::saveSubtitleQuick(IPlaybackEngine* engine, const QString& subtitlePath, bool asVideoName, QWidget* parent, bool forceSaveAsDialog) {
    if (!engine) return false;
    std::vector<SubtitleCue> cues;
    if (!subtitlePath.isEmpty()) cues = parseSubtitleFile(subtitlePath);
    const QString mediaPath = QString::fromStdString(engine->getDetailedMediaInfo().filePath);
    if (cues.empty() && !mediaPath.isEmpty() && QFileInfo::exists(mediaPath)) {
        cues = parseEmbeddedSubtitles(mediaPath, resolveActiveEmbeddedSubOrder(engine));
    }
    if (cues.empty()) {
        engine->showOsdMessage("No subtitle cues available to save");
        return false;
    }

    QString outPath;
    if (forceSaveAsDialog) {
        QString defName = !subtitlePath.isEmpty()
                              ? (QFileInfo(subtitlePath).completeBaseName() + ".srt")
                              : (!mediaPath.isEmpty() ? (QFileInfo(mediaPath).completeBaseName() + ".srt") : "subtitles.srt");
        outPath = QFileDialog::getSaveFileName(parent, "Save Subtitle As SRT", defName, "SubRip (*.srt)");
    } else if (asVideoName && !mediaPath.isEmpty() && QFileInfo::exists(mediaPath)) {
        QFileInfo mi(mediaPath);
        outPath = mi.dir().filePath(mi.completeBaseName() + ".srt");
    } else if (!subtitlePath.isEmpty() && QFileInfo(subtitlePath).suffix().compare("srt", Qt::CaseInsensitive) == 0) {
        outPath = subtitlePath;
    } else {
        QString defName = !mediaPath.isEmpty() ? (QFileInfo(mediaPath).completeBaseName() + ".srt") : "subtitles.srt";
        outPath = QFileDialog::getSaveFileName(parent, "Save Subtitle As SRT", defName, "SubRip (*.srt)");
    }
    if (outPath.isEmpty()) return false;

    const double delay = engine->getSubtitleDelay();
    if (!writeQuickSrt(outPath, cues, delay)) return false;

    engine->setSubtitleDelay(0.0);
    if (!subtitlePath.isEmpty() &&
        QFileInfo(subtitlePath).absoluteFilePath().compare(QFileInfo(outPath).absoluteFilePath(), Qt::CaseInsensitive) == 0) {
        engine->reloadSubtitles();
    } else {
        engine->loadExternalSubtitle(outPath.toStdString());
    }
    engine->showOsdMessage("Subtitle saved: " + QFileInfo(outPath).fileName().toStdString());
    return true;
}

bool SubtitleBrowserDialog::convertSubtitleFpsDialog(IPlaybackEngine* engine, const QString& subtitlePath, QWidget* parent) {
    if (!engine) return false;
    std::vector<SubtitleCue> cues;
    if (!subtitlePath.isEmpty()) cues = parseSubtitleFile(subtitlePath);
    const QString mediaPath = QString::fromStdString(engine->getDetailedMediaInfo().filePath);
    if (cues.empty() && !mediaPath.isEmpty() && QFileInfo::exists(mediaPath)) {
        cues = parseEmbeddedSubtitles(mediaPath, resolveActiveEmbeddedSubOrder(engine));
    }
    if (cues.empty()) {
        engine->showOsdMessage("No subtitle cues available to convert");
        return false;
    }

    const QStringList presets = {
        "23.976 -> 25.000 (PAL speedup)",
        "25.000 -> 23.976 (NTSC slowdown)",
        "23.976 -> 24.000",
        "24.000 -> 23.976",
        "25.000 -> 29.970",
        "29.970 -> 23.976"
    };
    bool ok = false;
    QString choice = QInputDialog::getItem(parent, "Convert Subtitle Frame Rate", "Source -> Target FPS:", presets, 0, false, &ok);
    if (!ok || choice.isEmpty()) return false;

    double factor = 1.0;
    if (choice.startsWith("23.976 -> 25")) factor = 25.0 / 23.976;
    else if (choice.startsWith("25.000 -> 23.976")) factor = 23.976 / 25.0;
    else if (choice.startsWith("23.976 -> 24")) factor = 24.0 / 23.976;
    else if (choice.startsWith("24.000 -> 23.976")) factor = 23.976 / 24.0;
    else if (choice.startsWith("25.000 -> 29.970")) factor = 29.97 / 25.0;
    else if (choice.startsWith("29.970 -> 23.976")) factor = 23.976 / 29.97;

    for (auto& c : cues) {
        c.startSec *= factor;
        c.endSec *= factor;
    }

    QString outPath = subtitlePath;
    if (outPath.isEmpty() || QFileInfo(outPath).suffix().compare("srt", Qt::CaseInsensitive) != 0) {
        QString defName = !mediaPath.isEmpty() ? (QFileInfo(mediaPath).completeBaseName() + "_fps.srt") : "converted.srt";
        outPath = QFileDialog::getSaveFileName(parent, "Save Converted Subtitle", defName, "SubRip (*.srt)");
    }
    if (outPath.isEmpty()) return false;

    if (!writeQuickSrt(outPath, cues, engine->getSubtitleDelay())) return false;
    engine->loadExternalSubtitle(outPath.toStdString());
    engine->showOsdMessage("Converted Subtitle FPS: " + choice.toStdString());
    return true;
}

} // namespace Jonaki
