#include "MediaInfoDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QHideEvent>
#include <QShowEvent>
#include <QScrollBar>
#include <QGuiApplication>
#include <QClipboard>
#include <QFont>

namespace Jonaki {

static QString formatBytes(int64_t bytes) {
    if (bytes <= 0) return "Unknown";
    const double kb = bytes / 1024.0;
    const double mb = kb / 1024.0;
    const double gb = mb / 1024.0;
    if (gb >= 1.0) return QString::number(gb, 'f', 2) + " GB";
    if (mb >= 1.0) return QString::number(mb, 'f', 2) + " MB";
    return QString::number(kb, 'f', 1) + " KB";
}

static QString formatDurationHms(double sec) {
    if (sec <= 0.0) return "00:00:00";
    int t = static_cast<int>(sec);
    return QString::asprintf("%02d:%02d:%02d", t / 3600, (t % 3600) / 60, t % 60);
}

MediaInfoDialog::MediaInfoDialog(IPlaybackEngine* engine, QWidget* parent)
    : QDialog(parent)
    , m_engine(engine) {
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        applyTheme(*m);
    }
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(1000);
    connect(m_refreshTimer, &QTimer::timeout, this, &MediaInfoDialog::refresh);
    refresh();
    m_refreshTimer->start();
}

void MediaInfoDialog::setupUi() {
    setWindowTitle("Playback & Media Information (Ctrl+F1)");
    resize(540, 420);
    setMinimumSize(420, 320);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    m_tabs = new QTabWidget(this);
    auto makeEdit = [this]() {
        auto* ed = new QPlainTextEdit(this);
        ed->setReadOnly(true);
        ed->setFont(QFont("Consolas", 9));
        return ed;
    };
    m_txtOverview = makeEdit();
    m_txtStreams = makeEdit();
    m_txtMetadata = makeEdit();

    m_tabs->addTab(m_txtOverview, "General / Playback");
    m_tabs->addTab(m_txtStreams, "Elementary Streams");
    m_tabs->addTab(m_txtMetadata, "Container Metadata");
    root->addWidget(m_tabs, 1);

    auto* btnRow = new QHBoxLayout();
    auto* btnCopy = new QPushButton("Copy All", this);
    auto* btnSave = new QPushButton("Save .txt...", this);
    auto* btnRefresh = new QPushButton("Refresh", this);
    m_chkAutoRefresh = new QCheckBox("Live (1s)", this);
    m_chkAutoRefresh->setChecked(true);
    auto* btnClose = new QPushButton("Close", this);
    btnClose->setDefault(true);

    connect(btnCopy, &QPushButton::clicked, this, [this]() {
        QString combined = m_txtOverview->toPlainText() + "\n\n" +
                           m_txtStreams->toPlainText() + "\n\n" +
                           m_txtMetadata->toPlainText();
        QGuiApplication::clipboard()->setText(combined);
    });
    connect(btnSave, &QPushButton::clicked, this, [this]() {
        QString outPath = QFileDialog::getSaveFileName(this, "Save Media Information", "mediainfo.txt", "Text Files (*.txt)");
        if (outPath.isEmpty()) return;
        QFile f(outPath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream out(&f);
            out << m_txtOverview->toPlainText() << "\n\n"
                << m_txtStreams->toPlainText() << "\n\n"
                << m_txtMetadata->toPlainText() << "\n";
        }
    });
    connect(btnRefresh, &QPushButton::clicked, this, &MediaInfoDialog::refresh);
    connect(m_chkAutoRefresh, &QCheckBox::toggled, this, [this](bool on) {
        if (!m_refreshTimer) return;
        if (on) m_refreshTimer->start();
        else m_refreshTimer->stop();
    });
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    btnRow->addWidget(btnCopy);
    btnRow->addWidget(btnSave);
    btnRow->addWidget(btnRefresh);
    btnRow->addWidget(m_chkAutoRefresh);
    btnRow->addStretch();
    btnRow->addWidget(btnClose);
    root->addLayout(btnRow);
}

void MediaInfoDialog::refresh() {
    if (!m_engine) {
        m_txtOverview->setPlainText("No playback engine attached.");
        return;
    }

    MediaDetailedInfo info = m_engine->getDetailedMediaInfo();
    PlaybackTelemetry tel = m_engine->getTelemetry();
    auto tracks = m_engine->getTracks();
    auto chapters = m_engine->getChapters();

    QString ov;
    ov += QString("File / URI:       %1\n").arg(info.filePath.empty() ? "(None)" : QString::fromStdString(info.filePath));
    ov += QString("Title:            %1\n").arg(info.mediaTitle.empty() ? "-" : QString::fromStdString(info.mediaTitle));
    ov += QString("Container / Demux:%1 (%2)\n").arg(
        info.fileFormat.empty() ? "-" : QString::fromStdString(info.fileFormat),
        info.demuxer.empty() ? "-" : QString::fromStdString(info.demuxer));
    ov += QString("File Size:        %1\n").arg(formatBytes(info.fileSizeBytes));
    ov += QString("Duration:         %1\n").arg(formatDurationHms(m_engine->getDuration()));
    ov += QString("Position:         %1 (Speed: %2x)\n").arg(
        formatDurationHms(m_engine->getCurrentTime()),
        QString::number(m_engine->getSpeed(), 'f', 2));
    ov += "\n--- Video ---\n";
    ov += QString("Video Codec:      %1\n").arg(info.videoCodec.empty() ? "-" : QString::fromStdString(info.videoCodec));
    ov += QString("Resolution:       %1 x %2\n").arg(info.videoWidth).arg(info.videoHeight);
    ov += QString("Frame Rate:       %1 fps\n").arg(info.fps > 0.0 ? QString::number(info.fps, 'f', 3) : "-");
    ov += QString("Pixel Format:     %1\n").arg(info.pixelFormat.empty() ? "-" : QString::fromStdString(info.pixelFormat));
    ov += QString("Colorimetry/HDR:  Primaries=%1, Gamma=%2, Matrix=%3%4\n")
              .arg(info.colorPrimaries.empty() ? "-" : QString::fromStdString(info.colorPrimaries))
              .arg(info.colorGamma.empty() ? "-" : QString::fromStdString(info.colorGamma))
              .arg(info.colorMatrix.empty() ? "-" : QString::fromStdString(info.colorMatrix))
              .arg(info.hdrSigPeak > 0.0 ? QString(", Peak=%1").arg(info.hdrSigPeak, 0, 'f', 2) : QString());
    ov += QString("Video Bitrate:    %1\n").arg(info.videoBitrate > 0 ? QString::number(info.videoBitrate / 1000) + " kbps" : "-");
    ov += QString("Hardware Decoder: %1 (Requested: %2)\n").arg(
        info.hwdecCurrent.empty() ? "no" : QString::fromStdString(info.hwdecCurrent),
        QString::fromStdString(m_engine->getRequestedHwdecProfile()));
    ov += "\n--- Audio ---\n";
    ov += QString("Audio Codec:      %1\n").arg(info.audioCodec.empty() ? "-" : QString::fromStdString(info.audioCodec));
    ov += QString("Sample Rate:      %1 Hz\n").arg(info.audioSampleRate);
    ov += QString("Channels / Layout:%1 (%2)\n")
              .arg(info.audioChannels)
              .arg(info.audioChannelLayout.empty() ? "-" : QString::fromStdString(info.audioChannelLayout));
    ov += QString("Sample Format:    %1\n").arg(info.audioFormat.empty() ? "-" : QString::fromStdString(info.audioFormat));
    ov += QString("Audio Bitrate:    %1\n").arg(info.audioBitrate > 0 ? QString::number(info.audioBitrate / 1000) + " kbps" : "-");
    ov += "\n--- Active Filters & Shaders ---\n";
    std::string vfStr = m_engine->getActiveVideoFilterString();
    std::string afStr = m_engine->getActiveAudioFilterString();
    auto shaders = m_engine->getGlslShaders();
    QStringList shaderNames;
    for (const auto& s : shaders) shaderNames.append(QFileInfo(QString::fromStdString(s)).fileName());
    ov += QString("Video Filters:    %1\n").arg(vfStr.empty() ? "(None)" : QString::fromStdString(vfStr));
    ov += QString("Audio Filters:    %1\n").arg(afStr.empty() ? "(None)" : QString::fromStdString(afStr));
    ov += QString("GLSL Shaders:     %1\n").arg(shaderNames.isEmpty() ? "(None)" : shaderNames.join(", "));
    ov += "\n--- Telemetry ---\n";
    ov += QString("A/V Sync:         %1 (Cum. Change: %2)\n")
              .arg(tel.avsyncValid ? QString::number(tel.avsync, 'f', 4) + " s" : "N/A")
              .arg(tel.totalAvsyncChangeValid ? QString::number(tel.totalAvsyncChange, 'f', 4) + " s" : "N/A");
    ov += QString("Dropped Frames:   Decoder=%1, VO=%2, Mistimed=%3, Delayed=%4\n")
              .arg(tel.decoderDropFrameCount).arg(tel.voDropFrameCount)
              .arg(tel.mistimedFrameCount).arg(tel.delayedFrameCount);
    auto applyIfChanged = [](QPlainTextEdit* edit, QString& cache, const QString& nextText) {
        if (!edit || cache == nextText) return;
        cache = nextText;
        int vPos = edit->verticalScrollBar() ? edit->verticalScrollBar()->value() : 0;
        edit->setPlainText(nextText);
        if (edit->verticalScrollBar()) edit->verticalScrollBar()->setValue(vPos);
    };
    applyIfChanged(m_txtOverview, m_lastOverview, ov);

    QString st;
    st += QString("Total Tracks: %1\n\n").arg(tracks.size());
    for (const auto& t : tracks) {
        st += QString("[%1 #%2]%3  Title: %4  | Lang: %5  | Codec: %6\n")
                  .arg(QString::fromStdString(t.type).toUpper())
                  .arg(t.id)
                  .arg(t.selected ? " *ACTIVE*" : "")
                  .arg(t.title.empty() ? "-" : QString::fromStdString(t.title))
                  .arg(t.language.empty() ? "-" : QString::fromStdString(t.language))
                  .arg(t.codec.empty() ? "-" : QString::fromStdString(t.codec));
    }
    if (!chapters.empty()) {
        st += QString("\nChapters (%1):\n").arg(chapters.size());
        for (const auto& ch : chapters) {
            st += QString("  #%1 [%2] %3\n")
                      .arg(ch.index + 1)
                      .arg(formatDurationHms(ch.timeSec))
                      .arg(QString::fromStdString(ch.title));
        }
    }
    applyIfChanged(m_txtStreams, m_lastStreams, st);

    QString md;
    if (info.metadata.empty()) {
        md = "(No container metadata tags)";
    } else {
        for (const auto& kv : info.metadata) {
            md += QString("%1: %2\n").arg(QString::fromStdString(kv.first), QString::fromStdString(kv.second));
        }
    }
    applyIfChanged(m_txtMetadata, m_lastMetadata, md);
}

void MediaInfoDialog::hideEvent(QHideEvent* event) {
    if (m_refreshTimer && m_refreshTimer->isActive()) {
        m_refreshTimer->stop();
    }
    QDialog::hideEvent(event);
}

void MediaInfoDialog::showEvent(QShowEvent* event) {
    QDialog::showEvent(event);
    refresh();
    if (m_refreshTimer && m_chkAutoRefresh && m_chkAutoRefresh->isChecked() && !m_refreshTimer->isActive()) {
        m_refreshTimer->start();
    }
}

void MediaInfoDialog::applyTheme(const SkinThemeModel& model) {
    const auto& p = model.palette;
    QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
    QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
    QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
    QString editBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
    QString btnBg = p.buttonHoverBackground.isValid() ? p.buttonHoverBackground.name() : "#2a2a32";
    QString accent = p.accentColor.isValid() ? p.accentColor.name() : "#f0b414";

    setStyleSheet(QString(
        "QDialog { background: %1; color: %2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; } "
        "QTabWidget::pane { border: 1px solid %3; background: %1; } "
        "QTabBar::tab { background: %5; color: %2; border: 1px solid %3; padding: 5px 10px; } "
        "QTabBar::tab:selected { background: %1; border-bottom: 2px solid %6; font-weight: 600; } "
        "QPlainTextEdit { background: %4; color: %2; border: 1px solid %3; padding: 6px; } "
        "QPushButton { background: %5; color: %2; border: 1px solid %3; border-radius: 3px; padding: 4px 12px; } "
        "QPushButton:hover { border-color: %6; }"
    ).arg(bg, fg, border, editBg, btnBg, accent));
}

} // namespace Jonaki
