#include "PlaylistDrawer.h"
#include "../playlist/PlaylistController.h"
#include <QHBoxLayout>
#include <QFileDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>

namespace Jonaki {

PlaylistDrawer::PlaylistDrawer(PlaylistController* controller, QWidget* parent)
    : QWidget(parent), m_controller(controller) {
    setFixedWidth(280);
    setAcceptDrops(true);
    setupUi();
}

void PlaylistDrawer::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    // Header bar
    auto* header = new QWidget(this);
    header->setFixedHeight(28);
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(4, 0, 4, 0);

    m_lblTitle = new QLabel("Playlist", header);
    m_lblTitle->setStyleSheet("color: #dcdce2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; font-weight: 600; background: transparent;");
    headerLayout->addWidget(m_lblTitle);
    headerLayout->addStretch(1);

    m_btnClose = new QPushButton("×", header);
    m_btnClose->setFixedSize(20, 20);
    m_btnClose->setCursor(Qt::PointingHandCursor);
    m_btnClose->setStyleSheet("QPushButton { background: transparent; color: #9a9aa2; border: none; font-family: 'Segoe UI', sans-serif; font-size: 12pt; border-radius: 3px; } QPushButton:hover { background: rgba(255,255,255,15); color: #ffffff; }");
    connect(m_btnClose, &QPushButton::clicked, this, &PlaylistDrawer::closeRequested);
    headerLayout->addWidget(m_btnClose);
    mainLayout->addWidget(header);

    // List view
    m_listView = new QListView(this);
    m_listView->setStyleSheet(
        "QListView { background: #141418; color: #dcdce2; border: 1px solid #282830; border-radius: 3px; font-family: 'Segoe UI', sans-serif; font-size: 9pt; outline: 0; } "
        "QListView::item { padding: 6px 8px; border-bottom: 1px solid #1e1e24; } "
        "QListView::item:hover { background: #222228; } "
        "QListView::item:selected { background: #2c2c34; color: #f0b414; font-weight: 600; }"
    );

    if (m_controller) {
        m_listView->setModel(m_controller->model());
        connect(m_listView, &QListView::doubleClicked, this, [this](const QModelIndex& index) {
            if (m_controller) {
                m_controller->playIndex(index.row());
            }
        });
        connect(m_controller, &PlaylistController::currentItemChanged, this, [this](int idx, const PlaylistItem*) {
            if (m_listView && idx >= 0) {
                QModelIndex modelIdx = m_controller->model()->index(idx, 0);
                m_listView->setCurrentIndex(modelIdx);
            }
        });
    }
    mainLayout->addWidget(m_listView, 1);

    // Bottom toolbar
    auto* toolBar = new QWidget(this);
    toolBar->setFixedHeight(32);
    auto* toolLayout = new QHBoxLayout(toolBar);
    toolLayout->setContentsMargins(0, 0, 0, 0);
    toolLayout->setSpacing(4);

    auto makeBtn = [](const QString& text) {
        auto* btn = new QPushButton(text);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QPushButton { background: #24242a; color: #d0d0d6; border: 1px solid #363640; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; border-radius: 3px; padding: 4px 8px; } "
            "QPushButton:hover { background: #303038; color: #ffffff; border-color: #464652; }"
        );
        return btn;
    };

    m_btnAdd = makeBtn("+ Add");
    connect(m_btnAdd, &QPushButton::clicked, this, [this]() {
        QStringList files = QFileDialog::getOpenFileNames(this, "Add Files to Playlist");
        if (!files.isEmpty() && m_controller) {
            m_controller->addPaths(files);
        }
    });
    toolLayout->addWidget(m_btnAdd);

    m_btnRemove = makeBtn("- Del");
    connect(m_btnRemove, &QPushButton::clicked, this, [this]() {
        QModelIndex idx = m_listView->currentIndex();
        if (idx.isValid() && m_controller) {
            m_controller->model()->removeItem(idx.row());
        }
    });
    toolLayout->addWidget(m_btnRemove);

    m_btnClear = makeBtn("Clear");
    connect(m_btnClear, &QPushButton::clicked, this, [this]() {
        if (m_controller) {
            m_controller->model()->clear();
        }
    });
    toolLayout->addWidget(m_btnClear);

    m_btnOrder = makeBtn("Seq");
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

    setStyleSheet("background: #202022; border-left: 1px solid #303034;");
}

void PlaylistDrawer::applyTheme(const SkinThemeModel& model) {
    m_palette = model.palette;

    QString winBg = m_palette.playlistBackground.isValid() ? m_palette.playlistBackground.name() : "#202022";
    QString borderCol = m_palette.borderColor.isValid() ? m_palette.borderColor.name() : "#303034";
    setStyleSheet(QString("background: %1; border-left: 1px solid %2;").arg(winBg, borderCol));

    if (m_lblTitle) {
        QString textCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#dcdce2";
        m_lblTitle->setStyleSheet(QString("color: %1; font-family: 'Segoe UI', sans-serif; font-size: 9pt; font-weight: 600; background: transparent;").arg(textCol));
    }

    if (m_btnClose) {
        QString textCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#9a9aa2";
        m_btnClose->setStyleSheet(QString("QPushButton { background: transparent; color: %1; border: none; font-family: 'Segoe UI', sans-serif; font-size: 12pt; border-radius: 3px; } QPushButton:hover { color: #ffffff; }").arg(textCol));
    }

    if (m_listView) {
        QString listBg = m_palette.playlistBackground.isValid() ? m_palette.playlistBackground.darker(110).name() : "#141418";
        QString itemHoverBg = m_palette.playlistItemHover.isValid() ? m_palette.playlistItemHover.name() : "#222228";
        QString itemSelBg = m_palette.playlistItemSelected.isValid() ? m_palette.playlistItemSelected.name() : "#2c2c34";
        QString textCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#dcdce2";
        QString accentCol = m_palette.accentColor.isValid() ? m_palette.accentColor.name() : "#f0b414";

        m_listView->setStyleSheet(QString(
            "QListView { background: %1; color: %2; border: 1px solid %3; border-radius: 3px; font-family: 'Segoe UI', sans-serif; font-size: 9pt; outline: 0; } "
            "QListView::item { padding: 6px 8px; border-bottom: 1px solid %4; } "
            "QListView::item:hover { background: %5; } "
            "QListView::item:selected { background: %6; color: %7; font-weight: 600; }"
        ).arg(listBg, textCol, borderCol, borderCol, itemHoverBg, itemSelBg, accentCol));
    }

    // Style bottom toolbar buttons
    QString btnBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.name() : "#24242a";
    QString btnText = m_palette.buttonText.isValid() ? m_palette.buttonText.name() : "#d0d0d6";
    QString btnHoverBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.lighter(115).name() : "#303038";
    QString btnHoverText = m_palette.buttonHoverText.isValid() ? m_palette.buttonHoverText.name() : "#ffffff";

    QString btnStyle = QString(
        "QPushButton { background: %1; color: %2; border: 1px solid %3; font-family: 'Segoe UI', sans-serif; font-size: 8.5pt; border-radius: 3px; padding: 4px 8px; } "
        "QPushButton:hover { background: %4; color: %5; }"
    ).arg(btnBg, btnText, borderCol, btnHoverBg, btnHoverText);

    QList<QPushButton*> btns = {m_btnAdd, m_btnRemove, m_btnClear, m_btnOrder};
    for (auto* b : btns) {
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
