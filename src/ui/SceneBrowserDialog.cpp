#include "SceneBrowserDialog.h"
#include "SubtitleBrowserDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../playlist/BookmarkManager.h"
#include "../video/ThumbnailExtractor.h"
#include "../theme/ThemeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QMetaObject>
#include <QFileInfo>
#include <QIcon>
#include <algorithm>

namespace Jonaki {

static QString fmtSceneTime(double sec) {
    if (sec < 0.0) sec = 0.0;
    int t = static_cast<int>(sec);
    return QString::asprintf("%02d:%02d:%02d", t / 3600, (t % 3600) / 60, t % 60);
}

SceneBrowserDialog::SceneBrowserDialog(IPlaybackEngine* engine,
                                       const QString& mediaPath,
                                       const QString& subtitlePath,
                                       int initialMode,
                                       QWidget* parent,
                                       double subDelaySec,
                                       int subStreamIndex)
    : QDialog(parent)
    , m_engine(engine)
    , m_mediaPath(mediaPath)
    , m_subtitlePath(subtitlePath)
    , m_subDelaySec(subDelaySec)
    , m_subStreamIndex(std::max(0, subStreamIndex)) {
    setupUi(initialMode);
    if (auto m = ThemeManager::instance().activeModel()) {
        const auto& p = m->palette;
        QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
        QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
        QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
        QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
        setStyleSheet(QString("QDialog { background: %1; color: %2; } "
                              "QLabel { color: %2; } "
                              "QListWidget { background: %3; color: %2; border: 1px solid %4; }")
                          .arg(bg, fg, listBg, border));
    }
    rebuildScenes();
}

SceneBrowserDialog::~SceneBrowserDialog() {
    stopWorker();
}

void SceneBrowserDialog::stopWorker() {
    m_cancel.store(true);
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

void SceneBrowserDialog::setupUi(int initialMode) {
    setWindowTitle("Scene Browser (Shift+Z / Alt+Z)");
    resize(780, 520);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* top = new QHBoxLayout();
    top->addWidget(new QLabel("Browse By:", this));
    m_cmbMode = new QComboBox(this);
    m_cmbMode->addItems({"Time Interval (Shift+Z)", "Chapters & Bookmarks (Alt+Z)", "Subtitle Cues"});
    m_cmbMode->setCurrentIndex(std::clamp(initialMode, 0, 2));
    top->addWidget(m_cmbMode);

    m_cmbInterval = new QComboBox(this);
    m_cmbInterval->addItem("15 sec", 15);
    m_cmbInterval->addItem("30 sec", 30);
    m_cmbInterval->addItem("60 sec", 60);
    m_cmbInterval->addItem("2 min", 120);
    m_cmbInterval->addItem("5 min", 300);
    m_cmbInterval->setCurrentIndex(2);
    top->addWidget(m_cmbInterval);

    m_lblStatus = new QLabel("Ready", this);
    top->addStretch();
    top->addWidget(m_lblStatus);

    auto* btnRefresh = new QPushButton("Reload", this);
    top->addWidget(btnRefresh);
    root->addLayout(top);

    m_listScenes = new QListWidget(this);
    m_listScenes->setViewMode(QListView::IconMode);
    m_listScenes->setResizeMode(QListView::Adjust);
    m_listScenes->setIconSize(QSize(160, 90));
    m_listScenes->setGridSize(QSize(182, 132));
    m_listScenes->setSpacing(6);
    m_listScenes->setWordWrap(true);
    m_listScenes->setMovement(QListView::Static);
    root->addWidget(m_listScenes, 1);

    auto* bot = new QHBoxLayout();
    auto* btnHint = new QLabel("Double-click or click Seek on a scene thumbnail to jump there.", this);
    auto* btnSeek = new QPushButton("Seek to Selected", this);
    auto* btnClose = new QPushButton("Close", this);
    bot->addWidget(btnHint, 1);
    bot->addWidget(btnSeek);
    bot->addWidget(btnClose);
    root->addLayout(bot);

    connect(m_cmbMode, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_cmbInterval) m_cmbInterval->setVisible(idx == 0);
        rebuildScenes();
    });
    m_cmbInterval->setVisible(m_cmbMode->currentIndex() == 0);
    connect(m_cmbInterval, &QComboBox::currentIndexChanged, this, &SceneBrowserDialog::rebuildScenes);
    connect(btnRefresh, &QPushButton::clicked, this, &SceneBrowserDialog::rebuildScenes);

    connect(m_listScenes, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        if (m_engine && it) {
            m_engine->seek(it->data(Qt::UserRole).toDouble(), true);
        }
    });
    connect(btnSeek, &QPushButton::clicked, this, [this]() {
        if (m_engine && m_listScenes->currentItem()) {
            m_engine->seek(m_listScenes->currentItem()->data(Qt::UserRole).toDouble(), true);
        }
    });
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);
}

void SceneBrowserDialog::rebuildScenes() {
    stopWorker();
    m_listScenes->clear();

    struct SceneEntry { double sec; QString label; };
    std::vector<SceneEntry> entries;

    const int mode = m_cmbMode->currentIndex();
    const double dur = m_engine ? m_engine->getDuration() : 0.0;

    if (mode == 0) {
        int step = m_cmbInterval->currentData().toInt();
        if (step < 5) step = 60;
        double effectiveDur = dur > 1.0 ? dur : 600.0;
        for (double t = 0.0; t < effectiveDur && entries.size() < 120; t += step) {
            entries.push_back({t, fmtSceneTime(t)});
        }
    } else if (mode == 1) {
        if (m_engine) {
            for (const auto& ch : m_engine->getChapters()) {
                entries.push_back({ch.timeSec, QString("%1 — %2").arg(fmtSceneTime(ch.timeSec), QString::fromStdString(ch.title))});
            }
        }
        for (const auto& bm : BookmarkManager::loadBookmarks(m_mediaPath)) {
            double sec = bm.timeMs / 1000.0;
            entries.push_back({sec, QString("%1 — %2").arg(fmtSceneTime(sec), bm.title)});
        }
        std::sort(entries.begin(), entries.end(), [](const SceneEntry& a, const SceneEntry& b) {
            return a.sec < b.sec;
        });
        if (entries.size() > 120) entries.resize(120);
    } else {
        auto cues = !m_subtitlePath.isEmpty()
                        ? SubtitleBrowserDialog::parseSubtitleFile(m_subtitlePath)
                        : SubtitleBrowserDialog::parseEmbeddedSubtitles(m_mediaPath, m_subStreamIndex);
        for (size_t i = 0; i < cues.size() && entries.size() < 120; ++i) {
            double t = std::max(0.0, cues[i].startSec + m_subDelaySec);
            QString txt = cues[i].text.left(28);
            entries.push_back({t, QString("%1 %2").arg(fmtSceneTime(t), txt)});
        }
    }

    if (entries.empty()) {
        m_lblStatus->setText("No scenes available for this mode.");
        return;
    }

    QImage placeholder(160, 90, QImage::Format_RGB32);
    placeholder.fill(QColor(24, 24, 30));
    QIcon phIcon(QPixmap::fromImage(placeholder));

    std::vector<double> times;
    times.reserve(entries.size());
    for (const auto& e : entries) {
        auto* item = new QListWidgetItem(phIcon, e.label);
        item->setData(Qt::UserRole, e.sec);
        m_listScenes->addItem(item);
        times.push_back(e.sec);
    }

    if (m_mediaPath.isEmpty() || !QFileInfo::exists(m_mediaPath)) {
        m_lblStatus->setText(QString("%1 entries (local frames unavailable for streams)").arg(entries.size()));
        return;
    }

    m_cancel.store(false);
    const uint64_t gen = ++m_generation;
    m_lblStatus->setText(QString("Extracting %1 scene thumbnails...").arg(entries.size()));
    QString mediaCopy = m_mediaPath;

    m_worker = std::thread([this, mediaCopy, times, gen]() {
        auto imgs = ThumbnailExtractor::extractFramesBatch(
            mediaCopy, times, QSize(160, 90), &m_cancel,
            [this, gen](int done, int total) {
                if (m_cancel.load()) return;
                QMetaObject::invokeMethod(this, [this, gen, done, total]() {
                    if (m_generation.load() == gen && m_lblStatus) {
                        m_lblStatus->setText(QString("Extracted %1 / %2").arg(done).arg(total));
                    }
                }, Qt::QueuedConnection);
            });
        if (m_cancel.load()) return;
        QMetaObject::invokeMethod(this, [this, gen, imgs]() {
            if (m_generation.load() != gen || !m_listScenes) return;
            int n = std::min(static_cast<int>(imgs.size()), m_listScenes->count());
            for (int i = 0; i < n; ++i) {
                if (!imgs[i].isNull()) {
                    m_listScenes->item(i)->setIcon(QIcon(QPixmap::fromImage(imgs[i])));
                }
            }
            if (m_lblStatus) m_lblStatus->setText(QString("Ready (%1 scenes)").arg(n));
        }, Qt::QueuedConnection);
    });
}

} // namespace Jonaki
