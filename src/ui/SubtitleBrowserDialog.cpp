#include "SubtitleBrowserDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../subtitles/SubtitleManager.h"
#include "../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>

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

std::vector<SubtitleCue> SubtitleBrowserDialog::parseSubtitleFile(const QString& path) {
    std::vector<SubtitleCue> cues;
    if (path.isEmpty() || !QFileInfo::exists(path)) return cues;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return cues;
    QString content = QString::fromUtf8(file.readAll());
    file.close();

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

SubtitleBrowserDialog::SubtitleBrowserDialog(IPlaybackEngine* engine,
                                             SubtitleManager* subtitles,
                                             const QString& subtitlePath,
                                             QWidget* parent)
    : QDialog(parent)
    , m_engine(engine)
    , m_subtitles(subtitles)
    , m_subtitlePath(subtitlePath) {
    m_cues = parseSubtitleFile(subtitlePath);
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        applyTheme(*m);
    }
    populateTable();
}

void SubtitleBrowserDialog::setupUi() {
    QString fileName = m_subtitlePath.isEmpty() ? "(No External Subtitle Loaded)" : QFileInfo(m_subtitlePath).fileName();
    setWindowTitle("Subtitle Browser / Sync (Alt+E) — " + fileName);
    resize(640, 440);
    setMinimumSize(460, 320);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    m_txtSearch = new QLineEdit(this);
    m_txtSearch->setPlaceholderText("Search subtitle cues...");
    m_txtSearch->setClearButtonEnabled(true);
    connect(m_txtSearch, &QLineEdit::textChanged, this, [this](const QString& txt) {
        populateTable(txt);
    });
    topRow->addWidget(m_txtSearch, 1);

    auto* btnReload = new QPushButton("Reload", this);
    connect(btnReload, &QPushButton::clicked, this, [this]() {
        if (m_engine) m_engine->reloadSubtitles();
        m_cues = parseSubtitleFile(m_subtitlePath);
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
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setColumnWidth(0, 96);
    m_table->setColumnWidth(1, 96);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (!m_engine || row < 0) return;
        QTableWidgetItem* it = m_table->item(row, 0);
        if (!it) return;
        double startSec = it->data(Qt::UserRole).toDouble();
        m_engine->seek(startSec, true);
    });
    root->addWidget(m_table, 1);

    auto* bottomRow = new QHBoxLayout();
    auto* btnLess = new QPushButton("Sync -0.5s", this);
    auto* btnReset = new QPushButton("Reset Sync", this);
    auto* btnMore = new QPushButton("Sync +0.5s", this);
    m_lblSync = new QLabel(this);
    auto updateSyncLbl = [this]() {
        double d = m_engine ? m_engine->getSubtitleDelay() : 0.0;
        m_lblSync->setText(QString::asprintf("Delay: %+.1f s", d));
    };
    updateSyncLbl();

    connect(btnLess, &QPushButton::clicked, this, [this, updateSyncLbl]() {
        if (m_subtitles) m_subtitles->adjustDelay(-0.5);
        else if (m_engine) m_engine->setSubtitleDelay(m_engine->getSubtitleDelay() - 0.5);
        updateSyncLbl();
    });
    connect(btnReset, &QPushButton::clicked, this, [this, updateSyncLbl]() {
        if (m_subtitles) m_subtitles->resetDelay();
        else if (m_engine) m_engine->setSubtitleDelay(0.0);
        updateSyncLbl();
    });
    connect(btnMore, &QPushButton::clicked, this, [this, updateSyncLbl]() {
        if (m_subtitles) m_subtitles->adjustDelay(0.5);
        else if (m_engine) m_engine->setSubtitleDelay(m_engine->getSubtitleDelay() + 0.5);
        updateSyncLbl();
    });

    auto* btnClose = new QPushButton("Close", this);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    bottomRow->addWidget(btnLess);
    bottomRow->addWidget(btnReset);
    bottomRow->addWidget(btnMore);
    bottomRow->addWidget(m_lblSync);
    bottomRow->addStretch();
    bottomRow->addWidget(btnClose);
    root->addLayout(bottomRow);
}

void SubtitleBrowserDialog::populateTable(const QString& filter) {
    m_table->setRowCount(0);
    for (const auto& cue : m_cues) {
        if (!filter.isEmpty() && !cue.text.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        int row = m_table->rowCount();
        m_table->insertRow(row);
        auto* startItem = new QTableWidgetItem(fmtCueTime(cue.startSec));
        startItem->setData(Qt::UserRole, cue.startSec);
        m_table->setItem(row, 0, startItem);
        m_table->setItem(row, 1, new QTableWidgetItem(fmtCueTime(cue.endSec)));
        m_table->setItem(row, 2, new QTableWidgetItem(cue.text));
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

} // namespace Jonaki
