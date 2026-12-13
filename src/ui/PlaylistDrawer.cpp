#include "PlaylistDrawer.h"
#include "../playlist/PlaylistController.h"
#include "../core/AppPaths.h"
#include <QHBoxLayout>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QInputDialog>
#include <QMimeData>
#include <QMenu>
#include <QStyledItemDelegate>
#include <QPainter>
#include <algorithm>
#include <random>

namespace Jonaki {

class PlaylistItemDelegate : public QStyledItemDelegate {
public:
    explicit PlaylistItemDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QStyledItemDelegate::paint(painter, option, index);
        int64_t durMs = index.data(PlaylistModel::DurationRole).toLongLong();
        if (durMs > 0) {
            int totalSec = static_cast<int>(durMs / 1000);
            QString durText = (totalSec >= 3600)
                                  ? QString::asprintf("%d:%02d:%02d", totalSec / 3600, (totalSec % 3600) / 60, totalSec % 60)
                                  : QString::asprintf("%02d:%02d", totalSec / 60, totalSec % 60);
            painter->save();
            QColor col = (option.state & QStyle::State_Selected) ? option.palette.highlightedText().color() : QColor(145, 145, 155);
            painter->setPen(col);
            QFont f = option.font;
            f.setPointSizeF(std::max(7.5, f.pointSizeF() - 0.5));
            painter->setFont(f);
            QRect r = option.rect.adjusted(0, 0, -8, 0);
            painter->drawText(r, Qt::AlignRight | Qt::AlignVCenter, durText);
            painter->restore();
        }
    }
};

PlaylistDrawer::PlaylistDrawer(PlaylistController* controller, QWidget* parent)
    : QWidget(parent), m_controller(controller) {
    setFixedWidth(280);
    setAcceptDrops(true);
    setupUi();
    initAlbums();
}

void PlaylistDrawer::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // PotPlayer-style Multi-Album Playlist Tab Header
    m_tabHeader = new QWidget(this);
    m_tabHeader->setFixedHeight(30);
    m_tabHeader->setStyleSheet("background: #1b1b1f; border-bottom: 1px solid #2c2c32;");
    auto* headerLayout = new QHBoxLayout(m_tabHeader);
    headerLayout->setContentsMargins(4, 0, 4, 0);
    headerLayout->setSpacing(2);

    m_albumTabs = new QTabBar(m_tabHeader);
    m_albumTabs->setExpanding(false);
    m_albumTabs->setMovable(false);
    m_albumTabs->setTabsClosable(true);
    m_albumTabs->setElideMode(Qt::ElideRight);
    m_albumTabs->setStyleSheet(
        "QTabBar::tab { background: #1e1e24; color: #b4b4be; padding: 5px 10px; border-right: 1px solid #2c2c32; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; } "
        "QTabBar::tab:selected { background: #26262c; color: #ececf2; border-bottom: 2px solid #f0b414; font-weight: 600; }"
    );
    connect(m_albumTabs, &QTabBar::currentChanged, this, &PlaylistDrawer::switchAlbumTab);
    connect(m_albumTabs, &QTabBar::tabCloseRequested, this, [this](int idx) {
        if (m_albums.size() <= 1 || idx < 0 || idx >= static_cast<int>(m_albums.size())) return;
        QString dpl = m_albums[idx].dplPath;
        if (!dpl.isEmpty() && QFileInfo::exists(dpl)) QFile::remove(dpl);
        m_albums.erase(m_albums.begin() + idx);
        m_albumTabs->blockSignals(true);
        m_albumTabs->removeTab(idx);
        m_albumTabs->blockSignals(false);
        int next = std::min(idx, static_cast<int>(m_albums.size()) - 1);
        m_activeAlbumIdx = -1;
        m_albumTabs->setCurrentIndex(next);
        switchAlbumTab(next);
    });
    headerLayout->addWidget(m_albumTabs, 1);

    m_btnNewTab = new QPushButton("+", m_tabHeader);
    m_btnNewTab->setFixedSize(22, 22);
    m_btnNewTab->setFocusPolicy(Qt::NoFocus);
    m_btnNewTab->setCursor(Qt::PointingHandCursor);
    m_btnNewTab->setToolTip("New Playlist Album");
    m_btnNewTab->setStyleSheet("QPushButton { background: transparent; color: #b0b0ba; border: none; font-size: 11pt; } QPushButton:hover { color: #ffffff; }");
    connect(m_btnNewTab, &QPushButton::clicked, this, &PlaylistDrawer::addNewAlbumTab);
    headerLayout->addWidget(m_btnNewTab);

    m_btnClose = new QPushButton("×", m_tabHeader);
    m_btnClose->setFixedSize(22, 22);
    m_btnClose->setFocusPolicy(Qt::NoFocus);
    m_btnClose->setCursor(Qt::PointingHandCursor);
    m_btnClose->setToolTip("Hide Playlist (F8)");
    m_btnClose->setStyleSheet("QPushButton { background: transparent; color: #9a9aa2; border: none; font-family: 'Segoe UI', sans-serif; font-size: 12pt; } QPushButton:hover { background: rgba(255,255,255,15); color: #ffffff; }");
    connect(m_btnClose, &QPushButton::clicked, this, &PlaylistDrawer::closeRequested);
    headerLayout->addWidget(m_btnClose);
    mainLayout->addWidget(m_tabHeader);

    // Compact live search filter bar
    m_searchBox = new QLineEdit(this);
    m_searchBox->setPlaceholderText("Filter playlist...");
    m_searchBox->setClearButtonEnabled(true);
    m_searchBox->setFixedHeight(26);
    m_searchBox->setStyleSheet(
        "QLineEdit { background: #141418; color: #dcdce2; border: none; border-bottom: 1px solid #282830; "
        "font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; padding: 2px 8px; } "
        "QLineEdit:focus { background: #18181d; border-bottom: 1px solid #f0b414; }"
    );
    mainLayout->addWidget(m_searchBox);

    // Filtered List View with multi-selection & duration delegate
    m_listView = new QListView(this);
    m_listView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_listView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_listView->setItemDelegate(new PlaylistItemDelegate(m_listView));
    m_listView->installEventFilter(this);
    m_listView->setStyleSheet(
        "QListView { background: #16161a; color: #dcdce2; border: none; font-family: 'Segoe UI', sans-serif; font-size: 9pt; outline: 0; } "
        "QListView::item { padding: 5px 46px 5px 10px; border-bottom: 1px solid #1d1d22; } "
        "QListView::item:hover { background: #222228; } "
        "QListView::item:selected { background: #1e4b66; color: #ffffff; font-weight: 600; }"
    );

    m_proxyModel = new QSortFilterProxyModel(this);
    m_proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxyModel->setFilterRole(Qt::DisplayRole);
    connect(m_searchBox, &QLineEdit::textChanged, m_proxyModel, &QSortFilterProxyModel::setFilterFixedString);

    if (m_controller) {
        m_proxyModel->setSourceModel(m_controller->model());
        m_listView->setModel(m_proxyModel);
        connect(m_listView, &QListView::doubleClicked, this, [this](const QModelIndex& proxyIdx) {
            if (!m_controller) return;
            QModelIndex srcIdx = m_proxyModel->mapToSource(proxyIdx);
            if (srcIdx.isValid()) {
                m_controller->playIndex(srcIdx.row());
            }
        });
        connect(m_controller, &PlaylistController::currentItemChanged, this, [this](int idx, const PlaylistItem*) {
            if (m_listView && idx >= 0 && m_proxyModel && m_controller) {
                QModelIndex srcIdx = m_controller->model()->index(idx, 0);
                QModelIndex proxyIdx = m_proxyModel->mapFromSource(srcIdx);
                if (proxyIdx.isValid()) {
                    m_listView->setCurrentIndex(proxyIdx);
                }
            }
        });
    }

    connect(m_listView, &QListView::customContextMenuRequested, this, [this](const QPoint& pos) {
        if (!m_controller) return;
        QMenu menu(this);
        menu.setStyleSheet(
            "QMenu { background: #222226; color: #e2e2e8; border: 1px solid #3a3a42; font-family: 'Segoe UI', sans-serif; font-size: 9pt; } "
            "QMenu::item { padding: 5px 18px; } QMenu::item:selected { background: #33333b; }"
        );
        QModelIndex proxyIdx = m_listView->indexAt(pos);
        if (proxyIdx.isValid()) {
            int srcRow = m_proxyModel->mapToSource(proxyIdx).row();
            menu.addAction("Play Selected", [this, srcRow]() { m_controller->playIndex(srcRow); });
            menu.addAction("Move Up", [this]() { moveSelected(-1); });
            menu.addAction("Move Down", [this]() { moveSelected(1); });
            menu.addAction("Remove Selected\tDel", [this]() { removeSelectedItems(); });
            menu.addSeparator();
        }
        menu.addAction("Add File(s)...", [this]() {
            QStringList files = QFileDialog::getOpenFileNames(this, "Add Files to Playlist");
            if (!files.isEmpty() && m_controller) m_controller->addPaths(files);
        });
        menu.addAction("Add Folder...", [this]() {
            QString dir = QFileDialog::getExistingDirectory(this, "Add Folder to Playlist");
            if (!dir.isEmpty() && m_controller) m_controller->addPath(dir);
        });
        menu.addAction("Add URL...", [this]() { emit openUrlRequested(); });
        menu.addSeparator();
        menu.addAction("Open Playlist...", [this]() {
            QString f = QFileDialog::getOpenFileName(this, "Open Playlist", "", "Playlists (*.dpl *.m3u *.m3u8);;All Files (*.*)");
            if (!f.isEmpty() && m_controller) m_controller->addPath(f);
        });
        menu.addAction("Save Playlist As...", [this]() { savePlaylistDialog(); });
        menu.addSeparator();
        auto* sortMenu = menu.addMenu("Sort By");
        sortMenu->addAction("Name (A -> Z)", [this]() { sortPlaylist(SortMode::NameAsc); });
        sortMenu->addAction("Name (Z -> A)", [this]() { sortPlaylist(SortMode::NameDesc); });
        sortMenu->addAction("Duration", [this]() { sortPlaylist(SortMode::Duration); });
        sortMenu->addAction("Randomize", [this]() { sortPlaylist(SortMode::Random); });
        sortMenu->addAction("Reverse Order", [this]() { sortPlaylist(SortMode::Reverse); });
        menu.addAction("Clear Playlist", [this]() { m_controller->model()->clear(); });
        menu.exec(m_listView->viewport()->mapToGlobal(pos));
    });
    mainLayout->addWidget(m_listView, 1);

    // Bottom PotPlayer Playlist Toolbar
    auto* toolBar = new QWidget(this);
    toolBar->setFixedHeight(32);
    toolBar->setStyleSheet("background: #1c1c20; border-top: 1px solid #2c2c32;");
    auto* toolLayout = new QHBoxLayout(toolBar);
    toolLayout->setContentsMargins(4, 3, 4, 3);
    toolLayout->setSpacing(3);

    auto makeBtn = [](const QString& text, const QString& tip) {
        auto* btn = new QPushButton(text);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setToolTip(tip);
        btn->setFixedHeight(24);
        btn->setStyleSheet(
            "QPushButton { background: #26262c; color: #d4d4da; border: 1px solid #363640; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; border-radius: 2px; padding: 0 7px; } "
            "QPushButton:hover { background: #32323a; color: #ffffff; border-color: #484854; }"
        );
        return btn;
    };

    m_btnUp = makeBtn("▲", "Move Item Up");
    connect(m_btnUp, &QPushButton::clicked, this, [this]() { moveSelected(-1); });
    toolLayout->addWidget(m_btnUp);

    m_btnDown = makeBtn("▼", "Move Item Down");
    connect(m_btnDown, &QPushButton::clicked, this, [this]() { moveSelected(1); });
    toolLayout->addWidget(m_btnDown);

    m_btnAdd = makeBtn("+ Add", "Add Files / Folder / URL / Save");
    auto* addMenu = new QMenu(m_btnAdd);
    addMenu->addAction("Add File(s)...", [this]() {
        QStringList files = QFileDialog::getOpenFileNames(this, "Add Files to Playlist");
        if (!files.isEmpty() && m_controller) m_controller->addPaths(files);
    });
    addMenu->addAction("Add Folder...", [this]() {
        QString dir = QFileDialog::getExistingDirectory(this, "Add Folder to Playlist");
        if (!dir.isEmpty() && m_controller) m_controller->addPath(dir);
    });
    addMenu->addAction("Add URL...", [this]() { emit openUrlRequested(); });
    addMenu->addSeparator();
    addMenu->addAction("Save Playlist As...", [this]() { savePlaylistDialog(); });
    m_btnAdd->setMenu(addMenu);
    toolLayout->addWidget(m_btnAdd);

    m_btnRemove = makeBtn("- Del", "Remove Selected Items (Del)");
    connect(m_btnRemove, &QPushButton::clicked, this, &PlaylistDrawer::removeSelectedItems);
    toolLayout->addWidget(m_btnRemove);

    m_btnSort = makeBtn("Sort", "Sort Playlist");
    connect(m_btnSort, &QPushButton::clicked, this, [this]() {
        sortPlaylist(m_sortAscending ? SortMode::NameAsc : SortMode::NameDesc);
        m_sortAscending = !m_sortAscending;
    });
    toolLayout->addWidget(m_btnSort);

    m_btnOrder = makeBtn("Seq", "Cycle Playback Order (Seq / All / 1 / Shf)");
    auto updateOrderLabel = [this](PlaybackOrder order) {
        if (!m_btnOrder) return;
        switch (order) {
            case PlaybackOrder::RepeatAll: m_btnOrder->setText("All"); break;
            case PlaybackOrder::RepeatOne: m_btnOrder->setText("1"); break;
            case PlaybackOrder::Shuffle:   m_btnOrder->setText("Shf"); break;
            case PlaybackOrder::Sequential:
            default:                       m_btnOrder->setText("Seq"); break;
        }
    };
    if (m_controller) {
        updateOrderLabel(m_controller->playbackOrder());
        connect(m_controller, &PlaylistController::playbackOrderChanged, this, updateOrderLabel);
    }
    connect(m_btnOrder, &QPushButton::clicked, this, [this]() {
        if (!m_controller) return;
        auto cur = m_controller->playbackOrder();
        if (cur == PlaybackOrder::Sequential) {
            m_controller->setPlaybackOrder(PlaybackOrder::RepeatAll);
        } else if (cur == PlaybackOrder::RepeatAll) {
            m_controller->setPlaybackOrder(PlaybackOrder::RepeatOne);
        } else if (cur == PlaybackOrder::RepeatOne) {
            m_controller->setPlaybackOrder(PlaybackOrder::Shuffle);
        } else {
            m_controller->setPlaybackOrder(PlaybackOrder::Sequential);
        }
    });
    toolLayout->addWidget(m_btnOrder);

    mainLayout->addWidget(toolBar);

    setStyleSheet("background: #1c1c20; border-left: 1px solid #2c2c32;");
}

void PlaylistDrawer::initAlbums() {
    m_albums.clear();
    if (qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen") {
        AlbumTab defTab;
        defTab.name = "Default";
        m_albums.push_back(std::move(defTab));
        m_albumTabs->blockSignals(true);
        while (m_albumTabs->count() > 0) m_albumTabs->removeTab(0);
        m_albumTabs->addTab("Default");
        m_activeAlbumIdx = 0;
        m_albumTabs->setCurrentIndex(0);
        m_albumTabs->blockSignals(false);
        return;
    }
    QString plDir = AppPaths::appDataDir() + "/playlists";
    QDir().mkpath(plDir);

    QStringList dpls = QDir(plDir).entryList({"*.dpl"}, QDir::Files, QDir::Name);
    for (const QString& f : dpls) {
        AlbumTab tab;
        tab.name = QFileInfo(f).completeBaseName();
        tab.dplPath = QDir(plDir).filePath(f);
        PlaylistData data;
        if (DplPlaylistParser::parseFile(tab.dplPath.toStdString(), data)) {
            tab.items = std::move(data.items);
        }
        m_albums.push_back(std::move(tab));
    }
    if (m_albums.empty()) {
        AlbumTab defTab;
        defTab.name = "Default";
        defTab.dplPath = QDir(plDir).filePath("Default.dpl");
        m_albums.push_back(std::move(defTab));
    }

    m_albumTabs->blockSignals(true);
    while (m_albumTabs->count() > 0) m_albumTabs->removeTab(0);
    for (const auto& a : m_albums) {
        m_albumTabs->addTab(a.name);
    }
    m_activeAlbumIdx = 0;
    m_albumTabs->setCurrentIndex(0);
    m_albumTabs->blockSignals(false);

    if (m_controller && m_controller->model()->rowCount() == 0 && !m_albums[0].items.empty()) {
        m_controller->model()->setItems(m_albums[0].items);
    }
}

void PlaylistDrawer::saveActiveAlbum() {
    if (qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen") return;
    if (!m_controller || m_activeAlbumIdx < 0 || m_activeAlbumIdx >= static_cast<int>(m_albums.size())) return;
    m_albums[m_activeAlbumIdx].items = m_controller->model()->items();
    m_albums[m_activeAlbumIdx].currentIndex = m_controller->currentIndex();
    if (!m_albums[m_activeAlbumIdx].dplPath.isEmpty()) {
        PlaylistData data;
        data.items = m_albums[m_activeAlbumIdx].items;
        data.savePlayPos = 1;
        DplPlaylistParser::serializeToFile(m_albums[m_activeAlbumIdx].dplPath.toStdString(), data);
    }
}

void PlaylistDrawer::switchAlbumTab(int tabIdx) {
    if (!m_controller || tabIdx < 0 || tabIdx >= static_cast<int>(m_albums.size()) || tabIdx == m_activeAlbumIdx) return;
    saveActiveAlbum();
    m_activeAlbumIdx = tabIdx;
    m_controller->model()->setItems(m_albums[tabIdx].items);
}

void PlaylistDrawer::addNewAlbumTab() {
    bool ok = false;
    QString name = QInputDialog::getText(this, "New Playlist Album", "Album name:", QLineEdit::Normal,
                                         QString("Album %1").arg(m_albums.size() + 1), &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    saveActiveAlbum();

    QString safe = name;
    safe.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    QString plDir = AppPaths::appDataDir() + "/playlists";
    QDir().mkpath(plDir);

    AlbumTab tab;
    tab.name = name;
    tab.dplPath = QDir(plDir).filePath(safe + ".dpl");
    m_albums.push_back(std::move(tab));

    m_albumTabs->blockSignals(true);
    int newIdx = m_albumTabs->addTab(name);
    m_albumTabs->setCurrentIndex(newIdx);
    m_albumTabs->blockSignals(false);
    m_activeAlbumIdx = newIdx;
    if (m_controller) m_controller->model()->clear();
}

void PlaylistDrawer::moveSelected(int delta) {
    if (!m_controller || !m_listView || !m_proxyModel) return;
    QModelIndex proxyIdx = m_listView->currentIndex();
    if (!proxyIdx.isValid()) return;
    int srcRow = m_proxyModel->mapToSource(proxyIdx).row();
    int targetRow = srcRow + delta;
    if (targetRow < 0 || targetRow >= m_controller->model()->rowCount()) return;
    m_controller->model()->moveItem(srcRow, targetRow);
    QModelIndex newProxy = m_proxyModel->mapFromSource(m_controller->model()->index(targetRow, 0));
    if (newProxy.isValid()) {
        m_listView->setCurrentIndex(newProxy);
    }
}

void PlaylistDrawer::removeSelectedItems() {
    if (!m_controller || !m_listView || !m_proxyModel) return;
    const auto selected = m_listView->selectionModel()->selectedRows();
    if (selected.isEmpty()) return;
    std::vector<int> srcRows;
    srcRows.reserve(selected.size());
    for (const QModelIndex& proxyIdx : selected) {
        QModelIndex src = m_proxyModel->mapToSource(proxyIdx);
        if (src.isValid()) srcRows.push_back(src.row());
    }
    std::sort(srcRows.begin(), srcRows.end(), std::greater<int>());
    srcRows.erase(std::unique(srcRows.begin(), srcRows.end()), srcRows.end());
    for (int row : srcRows) {
        m_controller->model()->removeItem(row);
    }
}

void PlaylistDrawer::sortPlaylist(SortMode mode) {
    if (!m_controller || !m_controller->model()) return;
    auto items = m_controller->model()->items();
    if (items.size() < 2) return;

    switch (mode) {
        case SortMode::NameAsc:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                QString na = QString::fromStdString(!a.title.empty() ? a.title : a.filePath);
                QString nb = QString::fromStdString(!b.title.empty() ? b.title : b.filePath);
                return na.compare(nb, Qt::CaseInsensitive) < 0;
            });
            break;
        case SortMode::NameDesc:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                QString na = QString::fromStdString(!a.title.empty() ? a.title : a.filePath);
                QString nb = QString::fromStdString(!b.title.empty() ? b.title : b.filePath);
                return na.compare(nb, Qt::CaseInsensitive) > 0;
            });
            break;
        case SortMode::Duration:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                return a.durationMs < b.durationMs;
            });
            break;
        case SortMode::Random: {
            std::random_device rd;
            std::mt19937 g(rd());
            std::shuffle(items.begin(), items.end(), g);
            break;
        }
        case SortMode::Reverse:
            std::reverse(items.begin(), items.end());
            break;
    }
    m_controller->model()->setItems(items);
}

void PlaylistDrawer::savePlaylistDialog() {
    if (!m_controller) return;
    QString path = QFileDialog::getSaveFileName(
        this, "Save Playlist As", "playlist.dpl",
        "Daum Playlist (*.dpl);;M3U8 Playlist (*.m3u8);;M3U Playlist (*.m3u)");
    if (path.isEmpty()) return;
    if (path.endsWith(".m3u", Qt::CaseInsensitive) || path.endsWith(".m3u8", Qt::CaseInsensitive)) {
        m_controller->saveM3u(path);
    } else {
        m_controller->saveDpl(path);
    }
}

bool PlaylistDrawer::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_listView && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Delete) {
            removeSelectedItems();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void PlaylistDrawer::applyTheme(const SkinThemeModel& model) {
    m_palette = model.palette;

    QString winBg = m_palette.playlistBackground.isValid() ? m_palette.playlistBackground.name() : "#1c1c20";
    QString borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor.name() : "#2c2c32";
    QString textCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#dcdce2";
    QString accentCol = m_palette.accentColor.isValid() ? m_palette.accentColor.name() : "#f0b414";

    setStyleSheet(QString("background: %1; border-left: 1px solid %2;").arg(winBg, borderCol));

    if (m_tabHeader) {
        m_tabHeader->setStyleSheet(QString("background: %1; border-bottom: 1px solid %2;").arg(winBg, borderCol));
    }

    if (m_albumTabs) {
        QString tabBg = m_palette.titleBarBackground.isValid() ? m_palette.titleBarBackground.name() : "#26262c";
        QString secCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#9a9aa2";
        m_albumTabs->setStyleSheet(QString(
            "QTabBar::tab { background: %1; color: %2; padding: 5px 10px; border-right: 1px solid %3; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; } "
            "QTabBar::tab:selected { background: %4; color: %5; border-bottom: 2px solid %6; font-weight: 600; }"
        ).arg(winBg, secCol, borderCol, tabBg, textCol, accentCol));
    }

    if (m_btnClose) {
        QString secCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#9a9aa2";
        m_btnClose->setStyleSheet(QString("QPushButton { background: transparent; color: %1; border: none; font-family: 'Segoe UI', sans-serif; font-size: 12pt; } QPushButton:hover { color: %2; }").arg(secCol, textCol));
    }
    if (m_btnNewTab) {
        QString secCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#9a9aa2";
        m_btnNewTab->setStyleSheet(QString("QPushButton { background: transparent; color: %1; border: none; font-size: 11pt; } QPushButton:hover { color: %2; }").arg(secCol, textCol));
    }

    QString listBg = m_palette.playlistBackground.isValid() ? m_palette.playlistBackground.darker(108).name() : "#16161a";
    if (m_searchBox) {
        m_searchBox->setStyleSheet(QString(
            "QLineEdit { background: %1; color: %2; border: none; border-bottom: 1px solid %3; "
            "font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; padding: 2px 8px; } "
            "QLineEdit:focus { border-bottom: 1px solid %4; }"
        ).arg(listBg, textCol, borderCol, accentCol));
    }

    if (m_listView) {
        QString itemHoverBg = m_palette.playlistItemHover.isValid() ? m_palette.playlistItemHover.name() : "#222228";
        QString itemSelBg = m_palette.playlistItemSelected.isValid() ? m_palette.playlistItemSelected.name() : "#1e4b66";

        m_listView->setStyleSheet(QString(
            "QListView { background: %1; color: %2; border: none; font-family: 'Segoe UI', sans-serif; font-size: 9pt; outline: 0; } "
            "QListView::item { padding: 5px 46px 5px 10px; border-bottom: 1px solid %3; } "
            "QListView::item:hover { background: %4; } "
            "QListView::item:selected { background: %5; color: %6; font-weight: 600; }"
        ).arg(listBg, textCol, borderCol, itemHoverBg, itemSelBg, accentCol));
    }

    QString btnBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.name() : "#26262c";
    QString btnText = m_palette.buttonText.isValid() ? m_palette.buttonText.name() : "#d4d4da";
    QString btnHoverBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.lighter(115).name() : "#32323a";
    QString btnHoverText = m_palette.buttonHoverText.isValid() ? m_palette.buttonHoverText.name() : "#ffffff";

    QString btnStyle = QString(
        "QPushButton { background: %1; color: %2; border: 1px solid %3; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; border-radius: 2px; padding: 0 7px; } "
        "QPushButton:hover { background: %4; color: %5; }"
    ).arg(btnBg, btnText, borderCol, btnHoverBg, btnHoverText);

    for (auto* b : {m_btnUp, m_btnDown, m_btnAdd, m_btnRemove, m_btnSort, m_btnOrder}) {
        if (b) b->setStyleSheet(btnStyle);
    }
}

void PlaylistDrawer::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void PlaylistDrawer::dropEvent(QDropEvent* event) {
    if (!m_controller) return;
    const auto urls = event->mimeData()->urls();
    QStringList paths;
    for (const auto& u : urls) {
        QString p = u.toLocalFile();
        if (!p.isEmpty()) paths.append(p);
    }
    m_controller->addPaths(paths);
}

} // namespace Jonaki
