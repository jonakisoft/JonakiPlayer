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
    m_lblTitle->setStyleSheet("color: #d0d0d0; font-family: Tahoma; font-size: 11px; font-weight: bold;");
    headerLayout->addWidget(m_lblTitle);
    headerLayout->addStretch(1);

    m_btnClose = new QPushButton("✕", header);
    m_btnClose->setFixedSize(18, 18);
    m_btnClose->setStyleSheet("QPushButton { background: transparent; color: #a0a0a0; border: none; } QPushButton:hover { color: #ffffff; }");
    connect(m_btnClose, &QPushButton::clicked, this, &PlaylistDrawer::closeRequested);
    headerLayout->addWidget(m_btnClose);
    mainLayout->addWidget(header);

    // List view
    m_listView = new QListView(this);
    m_listView->setStyleSheet(
        "QListView { background: #18181a; color: #d0d0d0; border: 1px solid #2a2a2e; font-family: Tahoma; font-size: 11px; } "
        "QListView::item { padding: 4px; border-bottom: 1px solid #202022; } "
        "QListView::item:hover { background: #26262a; } "
        "QListView::item:selected { background: #3c3c42; color: #f0b414; font-weight: bold; }"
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
        btn->setStyleSheet(
            "QPushButton { background: #26262a; color: #c0c0c0; border: 1px solid #3a3a3e; font-family: Tahoma; font-size: 10px; border-radius: 2px; padding: 3px 6px; } "
            "QPushButton:hover { background: #323238; color: #ffffff; }"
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
        QString textCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#d0d0d0";
        m_lblTitle->setStyleSheet(QString("color: %1; font-family: Tahoma; font-size: 11px; font-weight: bold;").arg(textCol));
    }

    if (m_btnClose) {
        QString textCol = m_palette.secondaryText.isValid() ? m_palette.secondaryText.name() : "#a0a0a0";
        m_btnClose->setStyleSheet(QString("QPushButton { background: transparent; color: %1; border: none; } QPushButton:hover { color: #ffffff; }").arg(textCol));
    }

    if (m_listView) {
        QString listBg = m_palette.playlistBackground.isValid() ? m_palette.playlistBackground.darker(110).name() : "#18181a";
        QString itemHoverBg = m_palette.playlistItemHover.isValid() ? m_palette.playlistItemHover.name() : "#26262a";
        QString itemSelBg = m_palette.playlistItemSelected.isValid() ? m_palette.playlistItemSelected.name() : "#3c3c42";
        QString textCol = m_palette.primaryText.isValid() ? m_palette.primaryText.name() : "#d0d0d0";
        QString accentCol = m_palette.accentColor.isValid() ? m_palette.accentColor.name() : "#f0b414";

        m_listView->setStyleSheet(QString(
            "QListView { background: %1; color: %2; border: 1px solid %3; font-family: Tahoma; font-size: 11px; } "
            "QListView::item { padding: 4px; border-bottom: 1px solid %4; } "
            "QListView::item:hover { background: %5; } "
            "QListView::item:selected { background: %6; color: %7; font-weight: bold; }"
        ).arg(listBg, textCol, borderCol, borderCol, itemHoverBg, itemSelBg, accentCol));
    }

    // Style bottom toolbar buttons
    QString btnBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.name() : "#26262a";
    QString btnText = m_palette.buttonText.isValid() ? m_palette.buttonText.name() : "#c0c0c0";
    QString btnHoverBg = m_palette.buttonHoverBackground.isValid() ? m_palette.buttonHoverBackground.lighter(115).name() : "#323238";

    QString btnStyle = QString(
        "QPushButton { background: %1; color: %2; border: 1px solid %3; font-family: Tahoma; font-size: 10px; border-radius: 2px; padding: 3px 6px; } "
        "QPushButton:hover { background: %4; color: #ffffff; }"
    ).arg(btnBg, btnText, borderCol, btnHoverBg);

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
