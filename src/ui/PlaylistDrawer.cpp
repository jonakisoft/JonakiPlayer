#include "PlaylistDrawer.h"
#include "../playlist/PlaylistController.h"
#include "../settings/SettingsManager.h"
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
#include <QDesktopServices>
#include <QGuiApplication>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QMessageBox>
#include <QProcess>
#include <QShortcut>
#include <QTimer>
#include <QDateTime>
#include <QUrl>
#include <algorithm>
#include <random>

namespace Jonaki {

class PlaylistItemDelegate : public QStyledItemDelegate {
public:
    explicit PlaylistItemDelegate(PlaylistController* ctrl, QSortFilterProxyModel* proxy, const QSet<QString>* playedPaths, QObject* parent = nullptr)
        : QStyledItemDelegate(parent), m_controller(ctrl), m_proxy(proxy), m_playedPaths(playedPaths) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QStyledItemDelegate::paint(painter, option, index);
        int64_t durMs = index.data(PlaylistModel::DurationRole).toLongLong();
        int qPos = -1;
        bool isPlayed = false;
        if (m_controller && m_proxy) {
            QModelIndex src = m_proxy->mapToSource(index);
            if (src.isValid()) {
                qPos = m_controller->queuePosition(src.row());
                if (m_playedPaths && src.row() != m_controller->currentIndex()) {
                    const QString path = index.data(PlaylistModel::FilePathRole).toString();
                    isPlayed = !path.isEmpty() && m_playedPaths->contains(path);
                }
            }
        }
        QString rightTag;
        if (isPlayed) rightTag += "✓ ";
        if (qPos > 0) rightTag += QString("[Q%1] ").arg(qPos);
        if (durMs > 0) {
            int totalSec = static_cast<int>(durMs / 1000);
            rightTag += (totalSec >= 3600)
                            ? QString::asprintf("%d:%02d:%02d", totalSec / 3600, (totalSec % 3600) / 60, totalSec % 60)
                            : QString::asprintf("%02d:%02d", totalSec / 60, totalSec % 60);
        }
        if (!rightTag.isEmpty()) {
            painter->save();
            QColor col = (qPos > 0)
                             ? QColor(240, 180, 20)
                             : ((option.state & QStyle::State_Selected) ? option.palette.highlightedText().color() : QColor(145, 145, 155));
            painter->setPen(col);
            QFont f = option.font;
            f.setPointSizeF(std::max(7.5, f.pointSizeF() - 0.5));
            painter->setFont(f);
            QRect r = option.rect.adjusted(0, 0, -8, 0);
            painter->drawText(r, Qt::AlignRight | Qt::AlignVCenter, rightTag);
            painter->restore();
        }
    }

private:
    PlaylistController* m_controller = nullptr;
    QSortFilterProxyModel* m_proxy = nullptr;
    const QSet<QString>* m_playedPaths = nullptr;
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
    connect(m_albumTabs, &QTabBar::tabBarDoubleClicked, this, &PlaylistDrawer::renameAlbumTab);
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

    m_btnAutoHide = new QPushButton("Pin", m_tabHeader);
    m_btnAutoHide->setCheckable(true);
    m_btnAutoHide->setFixedSize(30, 22);
    m_btnAutoHide->setFocusPolicy(Qt::NoFocus);
    m_btnAutoHide->setCursor(Qt::PointingHandCursor);
    m_btnAutoHide->setToolTip("Auto-Hide Playlist Drawer on Mouse Leave");
    m_btnAutoHide->setStyleSheet(
        "QPushButton { background: transparent; color: #9a9aa2; border: 1px solid transparent; font-size: 7.5pt; } "
        "QPushButton:checked { color: #f0b414; border-color: #4a4a52; } "
        "QPushButton:hover { color: #ffffff; }"
    );
    connect(m_btnAutoHide, &QPushButton::toggled, this, [this](bool on) {
        setAutoHideEnabled(on);
    });
    headerLayout->addWidget(m_btnAutoHide);

    m_btnClose = new QPushButton("×", m_tabHeader);
    m_btnClose->setFixedSize(22, 22);
    m_btnClose->setFocusPolicy(Qt::NoFocus);
    m_btnClose->setCursor(Qt::PointingHandCursor);
    m_btnClose->setToolTip("Hide Playlist (F8)");
    m_btnClose->setStyleSheet("QPushButton { background: transparent; color: #9a9aa2; border: none; font-family: 'Segoe UI', sans-serif; font-size: 12pt; } QPushButton:hover { background: rgba(255,255,255,15); color: #ffffff; }");
    connect(m_btnClose, &QPushButton::clicked, this, &PlaylistDrawer::closeRequested);
    headerLayout->addWidget(m_btnClose);
    mainLayout->addWidget(m_tabHeader);

    for (QWidget* w : {static_cast<QWidget*>(m_btnNewTab), static_cast<QWidget*>(m_btnAutoHide), static_cast<QWidget*>(m_btnClose)}) {
        if (w) w->installEventFilter(this);
    }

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

    // Filtered List View with multi-selection, internal drag-reorder & duration delegate
    m_listView = new QListView(this);
    m_listView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_listView->setDragEnabled(true);
    m_listView->setAcceptDrops(true);
    m_listView->setDropIndicatorShown(true);
    m_listView->setDragDropMode(QAbstractItemView::InternalMove);
    m_listView->setDefaultDropAction(Qt::MoveAction);
    m_listView->setDragDropOverwriteMode(false);
    m_listView->setContextMenuPolicy(Qt::CustomContextMenu);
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
    connect(m_searchBox, &QLineEdit::textChanged, this, [this](const QString& txt) {
        if (m_listView) m_listView->setDragEnabled(txt.isEmpty());
    });

    m_listView->setItemDelegate(new PlaylistItemDelegate(m_controller, m_proxyModel, &m_playedPaths, m_listView));

    auto* searchShortcut = new QShortcut(QKeySequence("Ctrl+S"), this);
    searchShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(searchShortcut, &QShortcut::activated, this, [this]() {
        if (m_searchBox) {
            m_searchBox->setFocus();
            m_searchBox->selectAll();
        }
    });
    m_searchBox->installEventFilter(this);

    if (m_controller) {
        connect(m_controller, &PlaylistController::queueChanged, m_listView, [this]() {
            if (m_listView && m_listView->viewport()) m_listView->viewport()->update();
        });
        m_proxyModel->setSourceModel(m_controller->model());
        m_listView->setModel(m_proxyModel);
        connect(m_listView, &QListView::doubleClicked, this, [this](const QModelIndex& proxyIdx) {
            if (!m_controller) return;
            QModelIndex srcIdx = m_proxyModel->mapToSource(proxyIdx);
            if (srcIdx.isValid()) {
                m_controller->playIndex(srcIdx.row());
            }
        });
        connect(m_controller, &PlaylistController::currentItemChanged, this, [this](int idx, const PlaylistItem* item) {
            if (!m_activeTrackPath.isEmpty()) {
                m_playedPaths.insert(m_activeTrackPath);
            }
            m_activeTrackPath = item ? QString::fromStdString(item->filePath) : QString();
            if (m_listView && idx >= 0 && m_proxyModel && m_controller) {
                QModelIndex srcIdx = m_controller->model()->index(idx, 0);
                QModelIndex proxyIdx = m_proxyModel->mapFromSource(srcIdx);
                if (proxyIdx.isValid()) {
                    m_listView->setCurrentIndex(proxyIdx);
                }
                if (m_listView->viewport()) m_listView->viewport()->update();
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
            menu.addAction("Add to Playback Queue", [this]() {
                if (!m_controller || !m_listView || !m_proxyModel) return;
                for (const QModelIndex& pIdx : m_listView->selectionModel()->selectedRows()) {
                    QModelIndex sIdx = m_proxyModel->mapToSource(pIdx);
                    if (sIdx.isValid()) m_controller->enqueueIndex(sIdx.row());
                }
            });
            if (!m_controller->playbackQueue().empty()) {
                menu.addAction("Clear Playback Queue", [this]() { m_controller->clearQueue(); });
            }
            menu.addSeparator();
            if (const PlaylistItem* item = m_controller->model()->getItem(srcRow)) {
                QString pStr = QString::fromStdString(item->filePath);
                if (QFileInfo::exists(pStr)) {
                    menu.addAction("Open File Location", [pStr]() {
                        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(pStr).absolutePath()));
                    });
                }
                menu.addAction("Copy File Path", [pStr]() {
                    QGuiApplication::clipboard()->setText(pStr);
                });
                menu.addAction("Play in New Instance", [pStr]() {
                    QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--new-instance", pStr});
                });
            }
            menu.addAction("Edit Item Title...", [this]() { editSelectedTitle(); });
            menu.addAction("Move Up\tCtrl+Up", [this]() { moveSelected(-1); });
            menu.addAction("Move Down\tCtrl+Down", [this]() { moveSelected(1); });
            menu.addAction("Move to Top", [this]() { moveSelectedToEdge(true); });
            menu.addAction("Move to Bottom", [this]() { moveSelectedToEdge(false); });
            menu.addAction("Remove Selected\tDel", [this]() { removeSelectedItems(); });
            menu.addAction("Remove Unselected\tCtrl+Del", [this]() { removeUnselectedItems(); });
            menu.addAction("Move File to Trash\tShift+Del", [this]() { trashSelectedFiles(); });
            menu.addAction("Rename File on Disk...", [this]() { renameSelectedFileOnDisk(); });
            menu.addAction("Copy Selected Path(s)\tCtrl+C", [this]() { copySelectedPaths(); });
            menu.addAction("Paste Path(s) from Clipboard\tCtrl+V", [this]() { pastePathsFromClipboard(); });
            menu.addSeparator();
        }
        menu.addAction("Select All\tCtrl+A", [this]() {
            if (m_listView) m_listView->selectAll();
        });
        menu.addAction("Invert Selection", [this]() { invertSelection(); });
        menu.addSeparator();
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
            QString f = QFileDialog::getOpenFileName(this, "Open Playlist", "", "Playlists (*.dpl *.m3u *.m3u8 *.pls *.asx *.wax *.wpl *.zpl *.cue *.xspf);;All Files (*.*)");
            if (!f.isEmpty() && m_controller) m_controller->addPath(f);
        });
        menu.addAction("Save Playlist As...", [this]() { savePlaylistDialog(); });
        menu.addAction("Rename Active Album...", [this]() { renameAlbumTab(m_activeAlbumIdx); });
        menu.addSeparator();
        auto* sortMenu = menu.addMenu("Sort By");
        sortMenu->addAction("Name (A -> Z)", [this]() { sortPlaylist(SortMode::NameAsc); });
        sortMenu->addAction("Name (Z -> A)", [this]() { sortPlaylist(SortMode::NameDesc); });
        sortMenu->addAction("Full File Path", [this]() { sortPlaylist(SortMode::FilePath); });
        sortMenu->addAction("Duration", [this]() { sortPlaylist(SortMode::Duration); });
        sortMenu->addAction("File Extension", [this]() { sortPlaylist(SortMode::Extension); });
        sortMenu->addAction("File Size", [this]() { sortPlaylist(SortMode::FileSize); });
        sortMenu->addAction("Modified Date", [this]() { sortPlaylist(SortMode::ModifiedDate); });
        sortMenu->addAction("Randomize", [this]() { sortPlaylist(SortMode::Random); });
        sortMenu->addAction("Reverse Order", [this]() { sortPlaylist(SortMode::Reverse); });
        menu.addAction("Remove Duplicates", [this]() { removeDuplicates(); });
        menu.addAction("Remove Nonexistent Files", [this]() { removeNonexistentFiles(); });
        if (!m_undoStack.empty()) {
            menu.addAction("Undo Playlist Edit\tCtrl+Z", [this]() { undoLastRemoval(); });
        }
        auto* autoHideAct = menu.addAction("Auto-Hide Playlist Drawer");
        autoHideAct->setCheckable(true);
        autoHideAct->setChecked(m_autoHide);
        connect(autoHideAct, &QAction::toggled, this, &PlaylistDrawer::setAutoHideEnabled);
        menu.addAction("Clear Playlist", [this]() {
            pushUndoSnapshot();
            m_controller->clearQueue();
            m_controller->model()->clear();
        });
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

    for (QWidget* w : {static_cast<QWidget*>(m_btnUp), static_cast<QWidget*>(m_btnDown),
                       static_cast<QWidget*>(m_btnAdd), static_cast<QWidget*>(m_btnRemove),
                       static_cast<QWidget*>(m_btnSort), static_cast<QWidget*>(m_btnOrder)}) {
        if (w) w->installEventFilter(this);
    }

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
            if (!data.playName.empty()) {
                for (int i = 0; i < static_cast<int>(tab.items.size()); ++i) {
                    if (tab.items[i].filePath == data.playName) {
                        tab.currentIndex = i;
                        break;
                    }
                }
            }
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

    if (m_controller && m_controller->model()->rowCount() == 0 && !m_albums[0].items.empty() &&
        SettingsManager::instance().getBool("Playback", "RestoreLastPlaylist", true)) {
        m_controller->model()->setItems(m_albums[0].items);
        if (m_albums[0].currentIndex >= 0) {
            m_controller->setCurrentIndexExplicit(m_albums[0].currentIndex);
        }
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
        int cur = m_albums[m_activeAlbumIdx].currentIndex;
        if (cur >= 0 && cur < static_cast<int>(data.items.size())) {
            data.playName = data.items[cur].filePath;
        }
        DplPlaylistParser::serializeToFile(m_albums[m_activeAlbumIdx].dplPath.toStdString(), data);
    }
}

void PlaylistDrawer::switchAlbumTab(int tabIdx) {
    if (!m_controller || tabIdx < 0 || tabIdx >= static_cast<int>(m_albums.size()) || tabIdx == m_activeAlbumIdx) return;
    saveActiveAlbum();
    m_activeAlbumIdx = tabIdx;
    m_controller->model()->setItems(m_albums[tabIdx].items);
    m_controller->setCurrentIndexExplicit(m_albums[tabIdx].currentIndex);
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
    if (m_controller) {
        m_controller->model()->clear();
        m_controller->setCurrentIndexExplicit(-1);
    }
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

void PlaylistDrawer::moveSelectedToEdge(bool toTop) {
    if (!m_controller || !m_listView || !m_proxyModel) return;
    QModelIndex proxyIdx = m_listView->currentIndex();
    if (!proxyIdx.isValid()) return;
    int srcRow = m_proxyModel->mapToSource(proxyIdx).row();
    int total = m_controller->model()->rowCount();
    if (total < 2) return;
    int targetRow = toTop ? 0 : (total - 1);
    if (srcRow == targetRow) return;
    m_controller->model()->moveItem(srcRow, targetRow);
    QModelIndex newProxy = m_proxyModel->mapFromSource(m_controller->model()->index(targetRow, 0));
    if (newProxy.isValid()) m_listView->setCurrentIndex(newProxy);
}

void PlaylistDrawer::editSelectedTitle() {
    if (!m_controller || !m_listView || !m_proxyModel) return;
    QModelIndex proxyIdx = m_listView->currentIndex();
    if (!proxyIdx.isValid()) return;
    int srcRow = m_proxyModel->mapToSource(proxyIdx).row();
    const PlaylistItem* item = m_controller->model()->getItem(srcRow);
    if (!item) return;
    bool ok = false;
    QString next = QInputDialog::getText(this, "Edit Playlist Item Title", "Title:",
                                         QLineEdit::Normal, QString::fromStdString(item->title), &ok).trimmed();
    if (ok && !next.isEmpty()) {
        m_controller->model()->updateTitle(srcRow, next.toStdString());
    }
}

void PlaylistDrawer::invertSelection() {
    if (!m_listView || !m_listView->selectionModel() || !m_proxyModel) return;
    QItemSelectionModel* sel = m_listView->selectionModel();
    int rows = m_proxyModel->rowCount();
    for (int r = 0; r < rows; ++r) {
        QModelIndex idx = m_proxyModel->index(r, 0);
        sel->select(idx, sel->isSelected(idx) ? QItemSelectionModel::Deselect : QItemSelectionModel::Select);
    }
}

void PlaylistDrawer::removeDuplicates() {
    if (!m_controller || !m_controller->model()) return;
    const auto& items = m_controller->model()->items();
    std::vector<PlaylistItem> kept;
    kept.reserve(items.size());
    QStringList seen;
    for (const auto& it : items) {
        QString key = QString::fromStdString(it.filePath);
        if (!key.contains("://") && QFileInfo::exists(key)) {
            key = QFileInfo(key).canonicalFilePath();
        }
        if (!seen.contains(key, Qt::CaseInsensitive)) {
            seen.append(key);
            kept.push_back(it);
        }
    }
    if (kept.size() != items.size()) {
        pushUndoSnapshot();
        m_controller->clearQueue();
        m_controller->model()->setItems(kept);
    }
}

void PlaylistDrawer::pushUndoSnapshot() {
    if (!m_controller || !m_controller->model()) return;
    const auto& items = m_controller->model()->items();
    if (items.empty()) return;
    m_undoStack.push_back(items);
    if (m_undoStack.size() > 10) {
        m_undoStack.erase(m_undoStack.begin());
    }
}

void PlaylistDrawer::undoLastRemoval() {
    if (m_undoStack.empty() || !m_controller || !m_controller->model()) return;
    auto prev = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    m_controller->clearQueue();
    m_controller->model()->setItems(prev);
}

void PlaylistDrawer::removeSelectedItems() {
    if (!m_controller || !m_listView || !m_proxyModel) return;
    const auto selected = m_listView->selectionModel()->selectedRows();
    if (selected.isEmpty()) return;
    pushUndoSnapshot();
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

void PlaylistDrawer::removeUnselectedItems() {
    if (!m_controller || !m_listView || !m_proxyModel) return;
    const auto selected = m_listView->selectionModel()->selectedRows();
    if (selected.isEmpty()) return;
    pushUndoSnapshot();
    std::vector<int> keepRows;
    for (const QModelIndex& proxyIdx : selected) {
        QModelIndex src = m_proxyModel->mapToSource(proxyIdx);
        if (src.isValid()) keepRows.push_back(src.row());
    }
    const auto& curItems = m_controller->model()->items();
    std::vector<PlaylistItem> kept;
    for (int i = 0; i < static_cast<int>(curItems.size()); ++i) {
        if (std::find(keepRows.begin(), keepRows.end(), i) != keepRows.end()) {
            kept.push_back(curItems[i]);
        }
    }
    m_controller->model()->setItems(kept);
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
        case SortMode::FilePath:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                return QString::fromStdString(a.filePath).compare(QString::fromStdString(b.filePath), Qt::CaseInsensitive) < 0;
            });
            break;
        case SortMode::Duration:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                return a.durationMs < b.durationMs;
            });
            break;
        case SortMode::Extension:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                QString ea = QFileInfo(QString::fromStdString(a.filePath)).suffix().toLower();
                QString eb = QFileInfo(QString::fromStdString(b.filePath)).suffix().toLower();
                return ea.compare(eb) < 0;
            });
            break;
        case SortMode::FileSize:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                return QFileInfo(QString::fromStdString(a.filePath)).size() <
                       QFileInfo(QString::fromStdString(b.filePath)).size();
            });
            break;
        case SortMode::ModifiedDate:
            std::sort(items.begin(), items.end(), [](const PlaylistItem& a, const PlaylistItem& b) {
                return QFileInfo(QString::fromStdString(a.filePath)).lastModified() <
                       QFileInfo(QString::fromStdString(b.filePath)).lastModified();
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

void PlaylistDrawer::removeNonexistentFiles() {
    if (!m_controller || !m_controller->model()) return;
    const auto& items = m_controller->model()->items();
    std::vector<PlaylistItem> kept;
    kept.reserve(items.size());
    for (const auto& it : items) {
        QString p = QString::fromStdString(it.filePath);
        if (p.contains("://") || QFileInfo::exists(p)) {
            kept.push_back(it);
        }
    }
    if (kept.size() != items.size()) {
        pushUndoSnapshot();
        m_controller->clearQueue();
        m_controller->model()->setItems(kept);
    }
}

void PlaylistDrawer::renameAlbumTab(int tabIdx) {
    if (tabIdx < 0 || tabIdx >= static_cast<int>(m_albums.size())) return;
    bool ok = false;
    QString newName = QInputDialog::getText(this, "Rename Playlist Album", "Album name:",
                                            QLineEdit::Normal, m_albums[tabIdx].name, &ok);
    newName = newName.trimmed();
    if (!ok || newName.isEmpty()) return;
    m_albums[tabIdx].name = newName;
    if (m_albumTabs) m_albumTabs->setTabText(tabIdx, newName);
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

void PlaylistDrawer::setTooltipsEnabled(bool enabled) {
    m_tooltipsEnabled = enabled;
}

bool PlaylistDrawer::eventFilter(QObject* watched, QEvent* event) {
    if (!m_tooltipsEnabled && event->type() == QEvent::ToolTip) {
        return true;
    }
    if (watched == m_searchBox && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            m_searchBox->clear();
            if (m_listView) m_listView->setFocus();
            return true;
        }
    }
    if (watched == m_listView && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->matches(QKeySequence::Undo)) {
            undoLastRemoval();
            return true;
        }
        if (ke->key() == Qt::Key_Delete) {
            if (ke->modifiers() & Qt::ControlModifier) {
                removeUnselectedItems();
            } else if (ke->modifiers() & Qt::ShiftModifier) {
                trashSelectedFiles();
            } else {
                removeSelectedItems();
            }
            return true;
        }
        if (ke->matches(QKeySequence::Copy)) {
            copySelectedPaths();
            return true;
        }
        if (ke->matches(QKeySequence::Paste)) {
            pastePathsFromClipboard();
            return true;
        }
        if (ke->modifiers() & Qt::ControlModifier) {
            if (ke->key() == Qt::Key_Up) {
                moveSelected(-1);
                return true;
            }
            if (ke->key() == Qt::Key_Down) {
                moveSelected(1);
                return true;
            }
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

void PlaylistDrawer::setAutoHideEnabled(bool enabled) {
    if (m_autoHide != enabled) {
        m_autoHide = enabled;
        SettingsManager::instance().setBool("Playlist", "AutoHide", enabled);
        emit autoHideChanged(enabled);
    }
    if (m_btnAutoHide) {
        m_btnAutoHide->blockSignals(true);
        m_btnAutoHide->setChecked(enabled);
        m_btnAutoHide->setText(enabled ? "Auto" : "Pin");
        m_btnAutoHide->blockSignals(false);
    }
}

void PlaylistDrawer::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    if (!m_autoHide || !isVisible()) return;
    if (QApplication::activePopupWidget() || QApplication::activeModalWidget()) {
        QTimer::singleShot(150, this, [this]() {
            if (!m_autoHide || !isVisible()) return;
            if (QApplication::activePopupWidget() || QApplication::activeModalWidget() || underMouse()) return;
            emit drawerHoveredLeave();
        });
        return;
    }
    emit drawerHoveredLeave();
}

void PlaylistDrawer::trashSelectedFiles() {
    if (!m_listView || !m_controller || !m_proxyModel) return;
    QModelIndexList sel = m_listView->selectionModel()->selectedRows();
    if (sel.isEmpty()) return;

    QList<int> srcRows;
    QStringList filePaths;
    for (const auto& proxyIdx : sel) {
        QModelIndex src = m_proxyModel->mapToSource(proxyIdx);
        if (src.isValid()) {
            srcRows.append(src.row());
            const auto& items = m_controller->model()->items();
            if (src.row() < static_cast<int>(items.size())) {
                QString p = QString::fromStdString(items[src.row()].filePath);
                if (QFileInfo::exists(p) && QFileInfo(p).isFile()) {
                    filePaths.append(p);
                }
            }
        }
    }
    if (filePaths.isEmpty()) return;

    QString prompt = filePaths.size() == 1
                         ? QString("Move this file to Trash / Recycle Bin?\n\n%1").arg(filePaths.first())
                         : QString("Move %1 selected files to Trash / Recycle Bin?").arg(filePaths.size());
    if (QMessageBox::question(this, "Move to Trash", prompt,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    int trashed = 0;
    for (const QString& p : filePaths) {
        if (QFile::moveToTrash(p)) {
            ++trashed;
        }
    }
    if (trashed > 0) {
        std::sort(srcRows.begin(), srcRows.end(), std::greater<int>());
        for (int r : srcRows) {
            const auto& items = m_controller->model()->items();
            if (r >= 0 && r < static_cast<int>(items.size())) {
                QString p = QString::fromStdString(items[r].filePath);
                if (!QFileInfo::exists(p)) {
                    m_controller->model()->removeRow(r);
                }
            }
        }
        saveActiveAlbum();
    }
}

void PlaylistDrawer::renameSelectedFileOnDisk() {
    if (!m_listView || !m_controller || !m_proxyModel) return;
    QModelIndex curProxy = m_listView->currentIndex();
    if (!curProxy.isValid()) return;
    QModelIndex src = m_proxyModel->mapToSource(curProxy);
    if (!src.isValid()) return;
    const auto& items = m_controller->model()->items();
    if (src.row() < 0 || src.row() >= static_cast<int>(items.size())) return;

    QString oldPath = QString::fromStdString(items[src.row()].filePath);
    QFileInfo fi(oldPath);
    if (!fi.exists() || !fi.isFile()) return;

    bool ok = false;
    QString newName = QInputDialog::getText(this, "Rename File on Disk", "New file name:",
                                            QLineEdit::Normal, fi.fileName(), &ok).trimmed();
    if (!ok || newName.isEmpty() || newName == fi.fileName()) return;
    if (newName.contains('/') || newName.contains('\\')) return;

    QString newPath = fi.dir().filePath(newName);
    if (QFileInfo::exists(newPath)) {
        QMessageBox::warning(this, "Rename Failed", "A file with that name already exists.");
        return;
    }
    if (!QFile::rename(oldPath, newPath)) {
        QMessageBox::warning(this, "Rename Failed", "Could not rename the file on disk (it may be locked or in use).");
        return;
    }

    auto updated = items;
    updated[src.row()].filePath = newPath.toStdString();
    updated[src.row()].title = QFileInfo(newPath).completeBaseName().toStdString();
    m_controller->model()->setItems(updated);
    saveActiveAlbum();
}

void PlaylistDrawer::copySelectedPaths() {
    if (!m_listView || !m_controller || !m_proxyModel) return;
    QModelIndexList sel = m_listView->selectionModel()->selectedRows();
    if (sel.isEmpty()) return;
    QStringList lines;
    const auto& items = m_controller->model()->items();
    for (const auto& proxyIdx : sel) {
        QModelIndex src = m_proxyModel->mapToSource(proxyIdx);
        if (src.isValid() && src.row() < static_cast<int>(items.size())) {
            lines.append(QString::fromStdString(items[src.row()].filePath));
        }
    }
    if (!lines.isEmpty()) {
        QGuiApplication::clipboard()->setText(lines.join('\n'));
    }
}

void PlaylistDrawer::pastePathsFromClipboard() {
    if (!m_controller) return;
    const QClipboard* cb = QGuiApplication::clipboard();
    if (!cb) return;
    QStringList paths;
    if (const auto* mime = cb->mimeData(); mime && mime->hasUrls()) {
        for (const QUrl& u : mime->urls()) {
            if (u.isLocalFile()) paths.append(u.toLocalFile());
            else if (!u.toString().isEmpty()) paths.append(u.toString());
        }
    }
    if (paths.isEmpty()) {
        const QString raw = cb->text();
        for (const QString& line : raw.split('\n', Qt::SkipEmptyParts)) {
            QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) paths.append(trimmed);
        }
    }
    if (!paths.isEmpty()) {
        m_controller->addPaths(paths);
        saveActiveAlbum();
    }
}

} // namespace Jonaki
