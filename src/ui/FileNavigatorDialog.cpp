#include "FileNavigatorDialog.h"
#include "../playlist/PlaylistController.h"
#include "../theme/ThemeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QKeyEvent>
#include <QDir>
#include <QFileInfo>

namespace Jonaki {

FileNavigatorDialog::FileNavigatorDialog(const QStringList& favorites,
                                         const QStringList& recentFiles,
                                         const QString& initialDir,
                                         QWidget* parent)
    : QDialog(parent)
    , m_favorites(favorites)
    , m_recentFiles(recentFiles) {
    setupUi(initialDir);
    if (auto m = ThemeManager::instance().activeModel()) {
        const auto& p = m->palette;
        QString bg = p.windowBackground.isValid() ? p.windowBackground.name() : "#1e1e24";
        QString fg = p.primaryText.isValid() ? p.primaryText.name() : "#e2e2e8";
        QString listBg = p.playlistBackground.isValid() ? p.playlistBackground.name() : "#15151a";
        QString border = p.borderColor.isValid() ? p.borderColor.name() : "#383842";
        setStyleSheet(QString("QDialog { background: %1; color: %2; } "
                              "QLabel, QCheckBox { color: %2; } "
                              "QListWidget, QLineEdit { background: %3; color: %2; border: 1px solid %4; }")
                          .arg(bg, fg, listBg, border));
    }
}

void FileNavigatorDialog::setupUi(const QString& initialDir) {
    setWindowTitle("File Navigator (F12)");
    resize(740, 470);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(8);

    auto* top = new QHBoxLayout();
    auto* btnUp = new QPushButton("Up", this);
    btnUp->setAutoDefault(false);
    btnUp->setDefault(false);
    m_lblPath = new QLabel("-", this);
    m_txtFilter = new QLineEdit(this);
    m_txtFilter->setPlaceholderText("Filter files or folders...");
    m_txtFilter->setClearButtonEnabled(true);
    top->addWidget(btnUp);
    top->addWidget(m_lblPath, 1);
    top->addWidget(m_txtFilter);
    root->addLayout(top);

    auto* body = new QHBoxLayout();
    m_lstPlaces = new QListWidget(this);
    m_lstPlaces->setFixedWidth(185);
    m_lstFiles = new QListWidget(this);
    body->addWidget(m_lstPlaces);
    body->addWidget(m_lstFiles, 1);
    root->addLayout(body, 1);

    auto addPlace = [this](const QString& name, const QString& dataTag) {
        auto* it = new QListWidgetItem(name);
        it->setData(Qt::UserRole, dataTag);
        m_lstPlaces->addItem(it);
    };
    addPlace("Recent Files", "__RECENT__");
    addPlace("Favorites", "__FAVORITES__");
    addPlace("Home", QDir::homePath());
    for (auto loc : {QStandardPaths::MoviesLocation, QStandardPaths::MusicLocation,
                     QStandardPaths::DownloadLocation, QStandardPaths::DesktopLocation}) {
        QString p = QStandardPaths::writableLocation(loc);
        if (!p.isEmpty() && QFileInfo::exists(p)) {
            addPlace(QFileInfo(p).fileName(), p);
        }
    }
    for (const QStorageInfo& vol : QStorageInfo::mountedVolumes()) {
        if (vol.isValid() && vol.isReady()) {
            QString rp = vol.rootPath();
            QString disp = vol.displayName().isEmpty() ? rp : QString("%1 (%2)").arg(vol.displayName(), rp);
            addPlace(disp, rp);
        }
    }

    auto* bot = new QHBoxLayout();
    m_chkKeepOpen = new QCheckBox("Keep open after Play", this);
    auto* btnPlay = new QPushButton("Play", this);
    auto* btnEnqueue = new QPushButton("Add to Playlist", this);
    auto* btnClose = new QPushButton("Close", this);
    for (auto* b : {btnPlay, btnEnqueue, btnClose}) {
        b->setAutoDefault(false);
        b->setDefault(false);
    }
    bot->addWidget(m_chkKeepOpen);
    bot->addStretch();
    bot->addWidget(btnPlay);
    bot->addWidget(btnEnqueue);
    bot->addWidget(btnClose);
    root->addLayout(bot);

    m_lstFiles->installEventFilter(this);

    connect(btnUp, &QPushButton::clicked, this, &FileNavigatorDialog::navigateUp);
    connect(m_lstPlaces, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        if (!it) return;
        QString tag = it->data(Qt::UserRole).toString();
        if (tag == "__RECENT__") showSpecialList("Recent Files", m_recentFiles);
        else if (tag == "__FAVORITES__") showSpecialList("Favorites", m_favorites);
        else navigateToFolder(tag);
    });
    connect(m_txtFilter, &QLineEdit::textChanged, this, [this]() {
        if (m_specialMode) showSpecialList(m_lblPath->text(), m_specialPaths);
        else navigateToFolder(m_currentDir);
    });
    connect(m_lstFiles, &QListWidget::itemActivated, this, [this](QListWidgetItem*) {
        activateCurrentItem(false);
    });
    connect(btnPlay, &QPushButton::clicked, this, [this]() { activateCurrentItem(false); });
    connect(btnEnqueue, &QPushButton::clicked, this, [this]() { activateCurrentItem(true); });
    connect(btnClose, &QPushButton::clicked, this, &QDialog::accept);

    QString start = (!initialDir.isEmpty() && QFileInfo::exists(initialDir)) ? initialDir : QDir::homePath();
    navigateToFolder(start);
}

void FileNavigatorDialog::navigateToFolder(const QString& dirPath) {
    m_specialMode = false;
    QDir d(dirPath);
    if (!d.exists()) return;
    m_currentDir = d.absolutePath();
    if (m_lblPath) m_lblPath->setText(m_currentDir);
    m_lstFiles->clear();

    const QString filter = m_txtFilter ? m_txtFilter->text().trimmed() : QString();
    const QFileInfoList dirs = d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : dirs) {
        if (!filter.isEmpty() && !fi.fileName().contains(filter, Qt::CaseInsensitive)) continue;
        auto* it = new QListWidgetItem("[DIR] " + fi.fileName());
        it->setData(Qt::UserRole, fi.absoluteFilePath());
        it->setData(Qt::UserRole + 1, true);
        m_lstFiles->addItem(it);
    }

    const QFileInfoList files = d.entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : files) {
        if (!PlaylistController::isSupportedMediaFile(fi.absoluteFilePath())) continue;
        if (!filter.isEmpty() && !fi.fileName().contains(filter, Qt::CaseInsensitive)) continue;
        auto* it = new QListWidgetItem(fi.fileName());
        it->setData(Qt::UserRole, fi.absoluteFilePath());
        it->setData(Qt::UserRole + 1, false);
        m_lstFiles->addItem(it);
    }
}

void FileNavigatorDialog::showSpecialList(const QString& label, const QStringList& paths) {
    m_specialMode = true;
    m_specialPaths = paths;
    if (m_lblPath) m_lblPath->setText(label);
    m_lstFiles->clear();
    const QString filter = m_txtFilter ? m_txtFilter->text().trimmed() : QString();
    for (const QString& p : paths) {
        QFileInfo fi(p);
        QString disp = p.contains("://") ? p : QString("%1  (%2)").arg(fi.fileName(), fi.absolutePath());
        if (!filter.isEmpty() && !disp.contains(filter, Qt::CaseInsensitive)) continue;
        auto* it = new QListWidgetItem(disp);
        it->setData(Qt::UserRole, p);
        it->setData(Qt::UserRole + 1, !p.contains("://") && fi.isDir());
        m_lstFiles->addItem(it);
    }
}

void FileNavigatorDialog::activateCurrentItem(bool enqueueOnly) {
    auto* it = m_lstFiles ? m_lstFiles->currentItem() : nullptr;
    if (!it) return;
    const QString target = it->data(Qt::UserRole).toString();
    const bool isDir = it->data(Qt::UserRole + 1).toBool();
    if (isDir && !enqueueOnly) {
        navigateToFolder(target);
        return;
    }
    if (enqueueOnly) {
        emit enqueuePathRequested(target);
    } else {
        emit playPathRequested(target);
        if (!m_chkKeepOpen || !m_chkKeepOpen->isChecked()) {
            accept();
        }
    }
}

void FileNavigatorDialog::navigateUp() {
    if (m_specialMode) return;
    QDir d(m_currentDir);
    if (d.cdUp()) navigateToFolder(d.absolutePath());
}

bool FileNavigatorDialog::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_lstFiles && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Backspace) {
            navigateUp();
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

} // namespace Jonaki
