#include "PlaylistDrawer.h"
#include "../playlist/PlaylistController.h"
#include <QHBoxLayout>
#include <QFileDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QMenu>
#include <algorithm>

namespace Jonaki {

PlaylistDrawer::PlaylistDrawer(PlaylistController* controller, QWidget* parent)
    : QWidget(parent), m_controller(controller) {
    setFixedWidth(280);
    setAcceptDrops(true);
    setupUi();
}

void PlaylistDrawer::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // PotPlayer-style Playlist Tab Header
    m_tabHeader = new QWidget(this);
    m_tabHeader->setFixedHeight(30);
    m_tabHeader->setStyleSheet("background: #1b1b1f; border-bottom: 1px solid #2c2c32;");
    auto* headerLayout = new QHBoxLayout(m_tabHeader);
    headerLayout->setContentsMargins(8, 0, 6, 0);
    headerLayout->setSpacing(6);

    m_lblTitle = new QLabel("Playlist", m_tabHeader);
    m_lblTitle->setStyleSheet(
        "color: #ececf2; background: #26262c; border-bottom: 2px solid #f0b414; "
        "font-family: 'Segoe UI', sans-serif; font-size: 9pt; font-weight: 600; "
        "padding: 4px 12px;"
    );
    headerLayout->addWidget(m_lblTitle);
    headerLayout->addStretch(1);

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

    // Filtered List View
    m_listView = new QListView(this);
    m_listView->setContextMenuPolicy(Qt::CustomContextMenu);
    m_listView->setStyleSheet(
        "QListView { background: #16161a; color: #dcdce2; border: none; font-family: 'Segoe UI', sans-serif; font-size: 9pt; outline: 0; } "
        "QListView::item { padding: 5px 10px; border-bottom: 1px solid #1d1d22; } "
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
            menu.addAction("Remove Item", [this, srcRow]() { m_controller->model()->removeItem(srcRow); });
            menu.addSeparator();
        }
        menu.addAction("Add Files...", [this]() { m_btnAdd->click(); });
        menu.addAction("Sort by Name", [this]() { sortPlaylist(); });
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

    m_btnAdd = makeBtn("+ Add", "Add Media Files");
    connect(m_btnAdd, &QPushButton::clicked, this, [this]() {
        QStringList files = QFileDialog::getOpenFileNames(this, "Add Files to Playlist");
        if (!files.isEmpty() && m_controller) {
            m_controller->addPaths(files);
        }
    });
    toolLayout->addWidget(m_btnAdd);

    m_btnRemove = makeBtn("- Del", "Remove Selected Item");
    connect(m_btnRemove, &QPushButton::clicked, this, [this]() {
        QModelIndex proxyIdx = m_listView->currentIndex();
        if (proxyIdx.isValid() && m_controller && m_proxyModel) {
            int row = m_proxyModel->mapToSource(proxyIdx).row();
            m_controller->model()->removeItem(row);
        }
    });
    toolLayout->addWidget(m_btnRemove);

    m_btnSort = makeBtn("Sort", "Sort Playlist by Name");
    connect(m_btnSort, &QPushButton::clicked, this, &PlaylistDrawer::sortPlaylist);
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

void PlaylistDrawer::sortPlaylist() {
    if (!m_controller || !m_controller->model()) return;
    auto items = m_controller->model()->items();
    if (items.size() < 2) return;
    std::sort(items.begin(), items.end(), [this](const PlaylistItem& a, const PlaylistItem& b) {
        QString na = QString::fromStdString(!a.title.empty() ? a.title : a.filePath);
        QString nb = QString::fromStdString(!b.title.empty() ? b.title : b.filePath);
        return m_sortAscending ? (na.compare(nb, Qt::CaseInsensitive) < 0)
                               : (na.compare(nb, Qt::CaseInsensitive) > 0);
    });
    m_sortAscending = !m_sortAscending;
    m_controller->model()->setItems(items);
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

    if (m_lblTitle) {
        QString tabBg = m_palette.titleBarBackground.isValid() ? m_palette.titleBarBackground.name() : "#26262c";
        m_lblTitle->setStyleSheet(QString(
            "color: %1; background: %2; border-bottom: 2px solid %3; "
            "font-family: 'Segoe UI', sans-serif; font-size: 9pt; font-weight: 600; padding: 4px 12px;"
        ).arg(textCol, tabBg, accentCol));
    }

    if (m_btnClose) {
        QString secCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#9a9aa2";
        m_btnClose->setStyleSheet(QString("QPushButton { background: transparent; color: %1; border: none; font-family: 'Segoe UI', sans-serif; font-size: 12pt; } QPushButton:hover { color: %2; }").arg(secCol, textCol));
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
            "QListView::item { padding: 5px 10px; border-bottom: 1px solid %3; } "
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
