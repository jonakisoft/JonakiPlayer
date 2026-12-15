#include "PreferencesDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "preferences/GeneralPreferencesPage.h"
#include "preferences/PlaybackPreferencesPage.h"
#include "preferences/VideoPreferencesPage.h"
#include "preferences/AudioPreferencesPage.h"
#include "preferences/SubtitlePreferencesPage.h"
#include "preferences/FilterControlPreferencesPage.h"
#include "../settings/SettingsManager.h"
#include "../theme/ThemeManager.h"
#include "../core/AppPaths.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QFileDialog>
#include <QMessageBox>
#include <QIcon>
#include <QHeaderView>

namespace Jonaki {

PreferencesDialog::PreferencesDialog(QWidget* parent)
    : QDialog(parent)
    , m_tx(SettingsManager::instance()) {
    setupUi();
    buildCategoryTree();

    // Load transactional settings into all pages
    m_generalPage->loadFrom(m_tx);
    m_playbackPage->loadFrom(m_tx);
    m_videoPage->loadFrom(m_tx);
    m_audioPage->loadFrom(m_tx);
    m_subtitlePage->loadFrom(m_tx);
    m_filterPage->loadFrom(m_tx);

    updateApplyButtonState();
}

void PreferencesDialog::setupUi() {
    setWindowTitle("Preferences");
    setWindowIcon(QIcon(":/icons/app_icon.png"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    // Set 751x564 baseline geometry at standard 96 DPI
    resize(751, 564);
    setMinimumSize(640, 480);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(8);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    // Left navigation tree
    m_categoryTree = new QTreeWidget(splitter);
    m_categoryTree->setHeaderHidden(true);
    m_categoryTree->setMinimumWidth(180);
    m_categoryTree->setMaximumWidth(280);
    m_categoryTree->setRootIsDecorated(true);
    m_categoryTree->setAnimated(true);

    // Right page stack
    m_pageStack = new QStackedWidget(splitter);
    m_generalPage = new GeneralPreferencesPage(m_pageStack);
    m_playbackPage = new PlaybackPreferencesPage(m_pageStack);
    m_videoPage = new VideoPreferencesPage(m_pageStack);
    m_audioPage = new AudioPreferencesPage(m_pageStack);
    m_subtitlePage = new SubtitlePreferencesPage(m_pageStack);
    m_filterPage = new FilterControlPreferencesPage(m_pageStack);

    m_pageStack->addWidget(m_generalPage);
    m_pageStack->addWidget(m_playbackPage);
    m_pageStack->addWidget(m_videoPage);
    m_pageStack->addWidget(m_audioPage);
    m_pageStack->addWidget(m_subtitlePage);
    m_pageStack->addWidget(m_filterPage);

    splitter->addWidget(m_categoryTree);
    splitter->addWidget(m_pageStack);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    rootLayout->addWidget(splitter);

    // Bottom action bar (Dialog 324 layout)
    auto* bottomLayout = new QHBoxLayout();
    bottomLayout->setContentsMargins(0, 4, 0, 0);

    m_btnReset = new QPushButton("&Reset", this);
    m_btnImport = new QPushButton("&Import Settings...", this);
    m_btnExport = new QPushButton("&Export Settings...", this);

    m_btnOk = new QPushButton("OK", this);
    m_btnOk->setDefault(true);
    m_btnCancel = new QPushButton("Cancel", this);
    m_btnApply = new QPushButton("&Apply", this);

    bottomLayout->addWidget(m_btnReset);
    bottomLayout->addWidget(m_btnImport);
    bottomLayout->addWidget(m_btnExport);
    bottomLayout->addStretch();
    bottomLayout->addWidget(m_btnOk);
    bottomLayout->addWidget(m_btnCancel);
    bottomLayout->addWidget(m_btnApply);

    rootLayout->addLayout(bottomLayout);

    // Wire tree navigation
    connect(m_categoryTree, &QTreeWidget::currentItemChanged, this, &PreferencesDialog::onTreeItemChanged);

    // Wire bottom actions
    connect(m_btnApply, &QPushButton::clicked, this, &PreferencesDialog::applySettings);
    connect(m_btnOk, &QPushButton::clicked, this, &PreferencesDialog::accept);
    connect(m_btnCancel, &QPushButton::clicked, this, &PreferencesDialog::reject);
    connect(m_btnReset, &QPushButton::clicked, this, &PreferencesDialog::resetCurrentPage);
    connect(m_btnImport, &QPushButton::clicked, this, &PreferencesDialog::importSettings);
    connect(m_btnExport, &QPushButton::clicked, this, &PreferencesDialog::exportSettings);

    // Initial theme styling & live updates
    if (auto m = ThemeManager::instance().activeModel()) {
        applyTheme(*m);
    }
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this](const QString&, const SkinThemeModel& model) {
        applyTheme(model);
    });

    // Wire dirty change notification from pages
    auto connectPage = [this](PreferencesPageBase* page) {
        connect(page, &PreferencesPageBase::pageModified, this, &PreferencesDialog::onPageModified);
    };
    connectPage(m_generalPage);
    connectPage(m_playbackPage);
    connectPage(m_videoPage);
    connectPage(m_audioPage);
    connectPage(m_subtitlePage);
    connectPage(m_filterPage);
}

void PreferencesDialog::buildCategoryTree() {
    m_categoryTree->clear();

    struct TreeDef {
        int catIdx;
        const char* catName;
        std::vector<const char*> subPages;
    };

    const std::vector<TreeDef> defs = {
        {0, "General", {
            "General Settings",
            "Startup",
            "OSD",
            "Logo",
            "Mouse",
            "Keyboard / Hotkeys",
            "Skin / Theme"
        }},
        {1, "Playback", {
            "Playback Settings",
            "Time Jump",
            "Repeat & Resume"
        }},
        {2, "Video", {
            "Video Settings",
            "Video Renderer & HWDEC",
            "Color & Level Control",
            "Resizing & Cropping"
        }},
        {3, "Audio", {
            "Audio Output & Speakers",
            "Volume Normalizer",
            "10-Band Equalizer",
            "Audio Delay & Codec"
        }},
        {4, "Subtitles", {
            "Subtitle Language & Priority",
            "Font & Styling",
            "Sync & Placement"
        }},
        {5, "Filter Control", {
            "Source / Splitter",
            "Video Decoder Profiles",
            "Audio Decoder Profiles"
        }}
    };

    for (const auto& d : defs) {
        auto* topItem = new QTreeWidgetItem(m_categoryTree);
        topItem->setText(0, d.catName);
        topItem->setData(0, Qt::UserRole, d.catIdx);
        topItem->setData(0, Qt::UserRole + 1, 0); // subPage 0

        for (size_t s = 0; s < d.subPages.size(); ++s) {
            auto* childItem = new QTreeWidgetItem(topItem);
            childItem->setText(0, d.subPages[s]);
            childItem->setData(0, Qt::UserRole, d.catIdx);
            childItem->setData(0, Qt::UserRole + 1, static_cast<int>(s));
        }

        topItem->setExpanded(true);
    }

    if (m_categoryTree->topLevelItemCount() > 0) {
        m_categoryTree->setCurrentItem(m_categoryTree->topLevelItem(0));
    }
}

void PreferencesDialog::onTreeItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous) {
    (void)previous;
    if (!current) return;

    int catIdx = current->data(0, Qt::UserRole).toInt();
    int subIdx = current->data(0, Qt::UserRole + 1).toInt();

    if (catIdx >= 0 && catIdx < m_pageStack->count()) {
        m_pageStack->setCurrentIndex(catIdx);
        auto* page = qobject_cast<PreferencesPageBase*>(m_pageStack->widget(catIdx));
        if (page) {
            page->showSubPage(subIdx);
        }
    }
}

void PreferencesDialog::setPlaybackEngine(IPlaybackEngine* engine) {
    if (m_videoPage) {
        m_videoPage->setPlaybackEngine(engine);
    }
    if (m_audioPage) {
        m_audioPage->setPlaybackEngine(engine);
    }
}

void PreferencesDialog::selectCategoryAndSubPage(int categoryIndex, int subPageIndex) {
    if (categoryIndex < 0 || categoryIndex >= m_categoryTree->topLevelItemCount()) return;

    auto* topItem = m_categoryTree->topLevelItem(categoryIndex);
    if (!topItem) return;

    if (subPageIndex >= 0 && subPageIndex < topItem->childCount()) {
        m_categoryTree->setCurrentItem(topItem->child(subPageIndex));
    } else {
        m_categoryTree->setCurrentItem(topItem);
    }
}

void PreferencesDialog::onPageModified() {
    updateApplyButtonState();
}

bool PreferencesDialog::hasUnappliedChanges() const {
    return m_generalPage->isDirty() ||
           m_playbackPage->isDirty() ||
           m_videoPage->isDirty() ||
           m_audioPage->isDirty() ||
           m_subtitlePage->isDirty() ||
           m_filterPage->isDirty() ||
           m_tx.isDirty();
}

void PreferencesDialog::updateApplyButtonState() {
    m_btnApply->setEnabled(hasUnappliedChanges());
}

void PreferencesDialog::applySettings() {
    m_generalPage->saveTo(m_tx);
    m_playbackPage->saveTo(m_tx);
    m_videoPage->saveTo(m_tx);
    m_audioPage->saveTo(m_tx);
    m_subtitlePage->saveTo(m_tx);
    m_filterPage->saveTo(m_tx);

    m_tx.commit();
    AppPaths::appDataDir();
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());

    std::string themeId = SettingsManager::instance().getString("General", "Theme", "default_dark");
    ThemeManager::instance().applyTheme(QString::fromStdString(themeId));

    updateApplyButtonState();
    emit settingsApplied();
}

void PreferencesDialog::accept() {
    if (hasUnappliedChanges()) {
        applySettings();
    }
    QDialog::accept();
}

void PreferencesDialog::reject() {
    m_tx.discard();
    QDialog::reject();
}

void PreferencesDialog::resetCurrentPage() {
    int curIdx = m_pageStack->currentIndex();
    auto* curPage = qobject_cast<PreferencesPageBase*>(m_pageStack->widget(curIdx));
    if (curPage) {
        curPage->resetToDefaults(m_tx);
        updateApplyButtonState();
    }
}

void PreferencesDialog::exportSettings() {
    QString path = QFileDialog::getSaveFileName(
        this,
        "Export Preferences to INI",
        "JonakiPlayer.ini",
        "Configuration Files (*.ini);;All Files (*)"
    );

    if (path.isEmpty()) return;

    // Save page edits into transaction before exporting
    m_generalPage->saveTo(m_tx);
    m_playbackPage->saveTo(m_tx);
    m_videoPage->saveTo(m_tx);
    m_audioPage->saveTo(m_tx);
    m_subtitlePage->saveTo(m_tx);
    m_filterPage->saveTo(m_tx);

    if (m_tx.exportToFile(path.toStdString())) {
        QMessageBox::information(this, "Export Succeeded", "Settings successfully exported to:\n" + path);
    } else {
        QMessageBox::critical(this, "Export Failed", "Failed to write settings to:\n" + path);
    }
}

void PreferencesDialog::importSettings() {
    QString path = QFileDialog::getOpenFileName(
        this,
        "Import Preferences from INI",
        "",
        "Configuration Files (*.ini);;All Files (*)"
    );
    if (path.isEmpty()) return;

    if (!SettingsManager::instance().loadFromFile(path.toStdString())) {
        QMessageBox::critical(this, "Import Failed", "Failed to read configuration from:\n" + path);
        return;
    }
    m_tx.discard();
    m_generalPage->loadFrom(m_tx);
    m_playbackPage->loadFrom(m_tx);
    m_videoPage->loadFrom(m_tx);
    m_audioPage->loadFrom(m_tx);
    m_subtitlePage->loadFrom(m_tx);
    m_filterPage->loadFrom(m_tx);

    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
    std::string themeId = SettingsManager::instance().getString("General", "Theme", "default_dark");
    ThemeManager::instance().applyTheme(QString::fromStdString(themeId));
    updateApplyButtonState();
    emit settingsApplied();
    QMessageBox::information(this, "Import Succeeded", "Settings imported and applied from:\n" + path);
}

void PreferencesDialog::applyTheme(const SkinThemeModel& model) {
    const auto& pal = model.palette;
    const QString winBg = pal.windowBackground.name();
    const QString fg = pal.primaryText.name();
    const QString inputBg = pal.playlistBackground.isValid() ? pal.playlistBackground.name() : winBg;
    const QString border = pal.borderColor.name();
    const QString selBg = pal.playlistItemSelected.isValid() ? pal.playlistItemSelected.name() : pal.accentColor.name();
    const QString hoverText = pal.buttonHoverText.name();
    const QString hoverRow = pal.playlistItemHover.isValid() ? pal.playlistItemHover.name() : pal.windowBackground.lighter(115).name();
    const QString btnBg = (pal.buttonBackground.isValid() && pal.buttonBackground != Qt::transparent) ? pal.buttonBackground.name() : pal.windowBackground.lighter(120).name();
    const QString btnFg = pal.buttonText.name();
    const QString btnHoverBg = (pal.buttonHoverBackground.isValid() && pal.buttonHoverBackground != Qt::transparent) ? pal.buttonHoverBackground.name() : pal.windowBackground.lighter(140).name();

    setStyleSheet(QString(
        "QDialog { background: %1; color: %2; font-family: 'Segoe UI', sans-serif; font-size: 9pt; } "
        "QLabel, QCheckBox { color: %2; } "
        "QTreeWidget { background: %3; color: %2; border: 1px solid %4; border-radius: 4px; padding: 4px; outline: 0; } "
        "QTreeWidget::item { padding: 3px 4px; } "
        "QTreeWidget::item:selected { background: %5; color: %6; } "
        "QTreeWidget::item:hover:!selected { background: %7; } "
        "QGroupBox { font-weight: 600; color: %2; border: 1px solid %4; border-radius: 4px; margin-top: 10px; padding-top: 12px; } "
        "QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 8px; padding: 0 4px; color: %2; } "
        "QComboBox, QLineEdit, QSpinBox, QDoubleSpinBox, QFontComboBox { background: %3; color: %2; border: 1px solid %4; border-radius: 3px; padding: 3px 6px; min-height: 20px; } "
        "QComboBox QAbstractItemView { background: %3; color: %2; border: 1px solid %4; selection-background-color: %5; selection-color: %6; } "
        "QTableWidget { background: %3; color: %2; border: 1px solid %4; gridline-color: %4; } "
        "QHeaderView::section { background: %8; color: %9; border: 1px solid %4; padding: 4px; } "
        "QPushButton { background: %8; color: %9; border: 1px solid %4; border-radius: 3px; padding: 4px 10px; min-width: 60px; } "
        "QPushButton:hover { background: %10; color: %6; } "
        "QPushButton:disabled { color: #606065; border-color: #38383c; } "
    ).arg(winBg, fg, inputBg, border, selBg, hoverText, hoverRow, btnBg, btnFg, btnHoverBg));
}

} // namespace Jonaki
