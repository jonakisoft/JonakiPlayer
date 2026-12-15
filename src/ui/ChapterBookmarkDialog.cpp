#include "ChapterBookmarkDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../video/ThumbnailExtractor.h"
#include "../theme/ThemeManager.h"
#include "../settings/SettingsManager.h"
#include "../network/UrlValidator.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QInputDialog>
#include <QRegularExpression>
#include <algorithm>

namespace Jonaki {

static int64_t parseHmsMsInput(const QString& raw, bool* okOut = nullptr) {
    QString s = raw.trimmed();
    if (s.isEmpty()) {
        if (okOut) *okOut = false;
        return 0;
    }
    static const QRegularExpression hmsRx(R"(^(?:(\d+):)?(\d{1,2}):(\d{1,2})(?:\.(\d{1,3}))?$)");
    auto m = hmsRx.match(s);
    if (m.hasMatch()) {
        int64_t h = m.captured(1).isEmpty() ? 0 : m.captured(1).toLongLong();
        int64_t min = m.captured(2).toLongLong();
        int64_t sec = m.captured(3).toLongLong();
        int64_t ms = 0;
        if (!m.captured(4).isEmpty()) {
            QString frac = m.captured(4).leftJustified(3, '0');
            ms = frac.toLongLong();
        }
        if (okOut) *okOut = true;
        return ((h * 3600 + min * 60 + sec) * 1000) + ms;
    }
    bool numOk = false;
    double sec = s.toDouble(&numOk);
    if (numOk && sec >= 0.0) {
        if (okOut) *okOut = true;
        return static_cast<int64_t>(sec * 1000.0);
    }
    if (okOut) *okOut = false;
    return 0;
}

static QString fmtHmsMs(int64_t ms) {
    if (ms < 0) ms = 0;
    int sec = static_cast<int>(ms / 1000);
    return QString::asprintf("%02d:%02d:%02d.%03d", sec / 3600, (sec % 3600) / 60, sec % 60, static_cast<int>(ms % 1000));
}

ChapterBookmarkDialog::ChapterBookmarkDialog(IPlaybackEngine* engine,
                                             const QString& mediaPath,
                                             QWidget* parent)
    : QDialog(parent)
    , m_engine(engine)
    , m_mediaPath(mediaPath) {
    m_thumbExtractor = new ThumbnailExtractor(this);
    m_thumbExtractor->setMediaPath(m_mediaPath);
    connect(m_thumbExtractor, &ThumbnailExtractor::thumbnailReady, this, [this](double sec, const QImage& img) {
        if (m_lblPreview && !img.isNull()) {
            m_lblPreview->setPixmap(QPixmap::fromImage(img).scaled(m_lblPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
            if (m_lblPreviewTime) m_lblPreviewTime->setText(fmtHmsMs(static_cast<int64_t>(sec * 1000.0)));
        }
    });
    setupUi();
    if (auto m = ThemeManager::instance().activeModel()) {
        const auto& p = m->palette;
        QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
        QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
        QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
        QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
        setStyleSheet(QString("QDialog { background: %1; color: %2; } "
                              "QLabel { color: %2; } "
                              "QTableWidget { background: %3; color: %2; gridline-color: %4; border: 1px solid %4; }")
                          .arg(bg, fg, listBg, border));
    }
    reloadTables();
}

void ChapterBookmarkDialog::setupUi() {
    setWindowTitle("Chapter & Bookmark Manager (H)");
    resize(680, 440);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* body = new QHBoxLayout();
    m_tabs = new QTabWidget(this);

    m_tblBookmarks = new QTableWidget(0, 2, this);
    m_tblBookmarks->setHorizontalHeaderLabels({"Time (F2/Click to edit)", "Bookmark Title (Double-click to rename/jump)"});
    m_tblBookmarks->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tblBookmarks->horizontalHeader()->setStretchLastSection(true);
    m_tblBookmarks->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tblBookmarks->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tblBookmarks->setEditTriggers(QAbstractItemView::SelectedClicked | QAbstractItemView::EditKeyPressed);

    m_tblChapters = new QTableWidget(0, 2, this);
    m_tblChapters->setHorizontalHeaderLabels({"Time", "Embedded Chapter"});
    m_tblChapters->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tblChapters->horizontalHeader()->setStretchLastSection(true);
    m_tblChapters->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tblChapters->setEditTriggers(QAbstractItemView::NoEditTriggers);

    m_tblUrls = new QTableWidget(0, 2, this);
    m_tblUrls->setHorizontalHeaderLabels({"Label", "Stream / URL"});
    m_tblUrls->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tblUrls->horizontalHeader()->setStretchLastSection(true);
    m_tblUrls->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tblUrls->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tblUrls->setEditTriggers(QAbstractItemView::NoEditTriggers);

    m_tabs->addTab(m_tblBookmarks, "Bookmarks (.pbf)");
    m_tabs->addTab(m_tblChapters, "Chapters");
    m_tabs->addTab(m_tblUrls, "URL Bookmarks");
    body->addWidget(m_tabs, 1);

    auto* previewCol = new QVBoxLayout();
    previewCol->addWidget(new QLabel("Frame Preview:", this));
    m_lblPreview = new QLabel("Select an item", this);
    m_lblPreview->setFixedSize(200, 114);
    m_lblPreview->setAlignment(Qt::AlignCenter);
    m_lblPreview->setStyleSheet("background: #101014; border: 1px solid #35353d; color: #8c8c96;");
    previewCol->addWidget(m_lblPreview);
    m_lblPreviewTime = new QLabel("-", this);
    m_lblPreviewTime->setAlignment(Qt::AlignCenter);
    previewCol->addWidget(m_lblPreviewTime);
    previewCol->addStretch();
    body->addLayout(previewCol);
    root->addLayout(body, 1);

    auto* btnRow = new QHBoxLayout();
    auto* btnAddCur = new QPushButton("Add Current Pos", this);
    auto* btnJump = new QPushButton("Jump", this);
    auto* btnDelete = new QPushButton("Delete Selected", this);
    auto* btnClearAll = new QPushButton("Clear All", this);
    auto* btnClose = new QPushButton("Close", this);
    btnRow->addWidget(btnAddCur);
    btnRow->addWidget(btnJump);
    btnRow->addWidget(btnDelete);
    btnRow->addWidget(btnClearAll);
    btnRow->addStretch();
    btnRow->addWidget(btnClose);
    root->addLayout(btnRow);

    connect(m_tblBookmarks, &QTableWidget::currentCellChanged, this, [this](int r, int, int, int) {
        if (r >= 0 && r < static_cast<int>(m_bookmarks.size())) {
            updatePreviewForSeconds(m_bookmarks[r].timeMs / 1000.0);
        }
    });
    connect(m_tblChapters, &QTableWidget::currentCellChanged, this, [this](int r, int, int, int) {
        if (r >= 0 && m_tblChapters->item(r, 0)) {
            updatePreviewForSeconds(m_tblChapters->item(r, 0)->data(Qt::UserRole).toDouble());
        }
    });
    connect(m_tblBookmarks, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (m_populating || !it) return;
        int r = it->row();
        if (r < 0 || r >= static_cast<int>(m_bookmarks.size())) return;
        if (it->column() == 0) {
            bool ok = false;
            int64_t ms = parseHmsMsInput(it->text(), &ok);
            if (!ok) {
                m_populating = true;
                it->setText(fmtHmsMs(m_bookmarks[r].timeMs));
                m_populating = false;
                return;
            }
            m_bookmarks[r].timeMs = ms;
            std::sort(m_bookmarks.begin(), m_bookmarks.end(), [](const MediaBookmark& a, const MediaBookmark& b) {
                return a.timeMs < b.timeMs;
            });
            BookmarkManager::saveBookmarks(m_mediaPath, m_bookmarks);
            reloadTables();
            emit bookmarksModified();
        } else if (it->column() == 1) {
            m_bookmarks[r].title = it->text().trimmed();
            BookmarkManager::saveBookmarks(m_mediaPath, m_bookmarks);
            emit bookmarksModified();
        }
    });
    connect(m_tblBookmarks, &QTableWidget::cellDoubleClicked, this, [this](int r, int col) {
        if (col == 0 && m_engine && r >= 0 && r < static_cast<int>(m_bookmarks.size())) {
            m_engine->seek(m_bookmarks[r].timeMs / 1000.0, true);
        }
    });
    connect(m_tblChapters, &QTableWidget::cellDoubleClicked, this, [this](int r, int) {
        if (m_engine && m_tblChapters->item(r, 0)) {
            m_engine->seek(m_tblChapters->item(r, 0)->data(Qt::UserRole).toDouble(), true);
        }
    });

    connect(btnAddCur, &QPushButton::clicked, this, [this]() {
        if (m_tabs->currentIndex() == 2) {
            QString defUrl = UrlValidator::isValidMediaUrl(m_mediaPath) ? m_mediaPath : QString();
            bool ok = false;
            QString url = QInputDialog::getText(this, "Add URL Bookmark", "Stream / Media URL:",
                                                QLineEdit::Normal, defUrl, &ok).trimmed();
            if (!ok || url.isEmpty()) return;
            QString label = QInputDialog::getText(this, "Add URL Bookmark", "Bookmark Label (optional):",
                                                  QLineEdit::Normal, url, &ok).trimmed();
            if (!ok) return;
            if (label.isEmpty()) label = url;
            QStringList rawList = QString::fromStdString(SettingsManager::instance().getString("History", "UrlBookmarks", "")).split(";;", Qt::SkipEmptyParts);
            rawList.append(label + "||" + url);
            SettingsManager::instance().setString("History", "UrlBookmarks", rawList.join(";;").toStdString());
            reloadTables();
            return;
        }
        if (!m_engine || m_mediaPath.isEmpty()) return;
        int64_t ms = static_cast<int64_t>(m_engine->getCurrentTime() * 1000.0);
        BookmarkManager::addBookmark(m_mediaPath, ms);
        reloadTables();
        emit bookmarksModified();
    });
    connect(m_tblUrls, &QTableWidget::cellDoubleClicked, this, [this](int r, int) {
        if (r >= 0 && m_tblUrls->item(r, 1)) {
            emit openUrlRequested(m_tblUrls->item(r, 1)->text());
        }
    });
    connect(btnJump, &QPushButton::clicked, this, [this]() {
        if (m_tabs->currentIndex() == 2) {
            int r = m_tblUrls->currentRow();
            if (r >= 0 && m_tblUrls->item(r, 1)) {
                emit openUrlRequested(m_tblUrls->item(r, 1)->text());
            }
            return;
        }
        if (!m_engine) return;
        if (m_tabs->currentIndex() == 0) {
            int r = m_tblBookmarks->currentRow();
            if (r >= 0 && r < static_cast<int>(m_bookmarks.size())) {
                m_engine->seek(m_bookmarks[r].timeMs / 1000.0, true);
            }
        } else {
            int r = m_tblChapters->currentRow();
            if (r >= 0 && m_tblChapters->item(r, 0)) {
                m_engine->seek(m_tblChapters->item(r, 0)->data(Qt::UserRole).toDouble(), true);
            }
        }
    });
    connect(btnDelete, &QPushButton::clicked, this, [this]() {
        if (m_tabs->currentIndex() == 2) {
            int r = m_tblUrls->currentRow();
            QStringList rawList = QString::fromStdString(SettingsManager::instance().getString("History", "UrlBookmarks", "")).split(";;", Qt::SkipEmptyParts);
            if (r >= 0 && r < rawList.size()) {
                rawList.removeAt(r);
                SettingsManager::instance().setString("History", "UrlBookmarks", rawList.join(";;").toStdString());
                reloadTables();
            }
            return;
        }
        int r = m_tblBookmarks->currentRow();
        if (r >= 0 && r < static_cast<int>(m_bookmarks.size())) {
            BookmarkManager::removeBookmark(m_mediaPath, r);
            reloadTables();
            emit bookmarksModified();
        }
    });
    connect(btnClearAll, &QPushButton::clicked, this, [this]() {
        if (m_tabs->currentIndex() == 2) {
            SettingsManager::instance().setString("History", "UrlBookmarks", "");
            reloadTables();
            return;
        }
        BookmarkManager::saveBookmarks(m_mediaPath, {});
        reloadTables();
        emit bookmarksModified();
    });
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);
}

void ChapterBookmarkDialog::updatePreviewForSeconds(double sec) {
    if (m_thumbExtractor && !m_mediaPath.isEmpty() && sec >= 0.0) {
        m_thumbExtractor->requestThumbnail(sec, QSize(200, 114));
    }
}

void ChapterBookmarkDialog::reloadTables() {
    m_populating = true;
    m_bookmarks = BookmarkManager::loadBookmarks(m_mediaPath);
    m_tblBookmarks->setRowCount(0);
    for (const auto& bm : m_bookmarks) {
        int r = m_tblBookmarks->rowCount();
        m_tblBookmarks->insertRow(r);
        auto* tItem = new QTableWidgetItem(fmtHmsMs(bm.timeMs));
        auto* lblItem = new QTableWidgetItem(bm.title);
        m_tblBookmarks->setItem(r, 0, tItem);
        m_tblBookmarks->setItem(r, 1, lblItem);
    }

    if (m_tblUrls) {
        m_tblUrls->setRowCount(0);
        const QStringList rawList = QString::fromStdString(SettingsManager::instance().getString("History", "UrlBookmarks", "")).split(";;", Qt::SkipEmptyParts);
        for (const QString& entry : rawList) {
            int sep = entry.indexOf("||");
            QString label = (sep >= 0) ? entry.left(sep) : entry;
            QString url = (sep >= 0) ? entry.mid(sep + 2) : entry;
            int r = m_tblUrls->rowCount();
            m_tblUrls->insertRow(r);
            m_tblUrls->setItem(r, 0, new QTableWidgetItem(label));
            m_tblUrls->setItem(r, 1, new QTableWidgetItem(url));
        }
    }

    m_tblChapters->setRowCount(0);
    if (m_engine) {
        for (const auto& ch : m_engine->getChapters()) {
            int r = m_tblChapters->rowCount();
            m_tblChapters->insertRow(r);
            auto* tItem = new QTableWidgetItem(fmtHmsMs(static_cast<int64_t>(ch.timeSec * 1000.0)));
            tItem->setData(Qt::UserRole, ch.timeSec);
            auto* lblItem = new QTableWidgetItem(QString::fromStdString(ch.title));
            m_tblChapters->setItem(r, 0, tItem);
            m_tblChapters->setItem(r, 1, lblItem);
        }
    }
    m_populating = false;
}

} // namespace Jonaki
