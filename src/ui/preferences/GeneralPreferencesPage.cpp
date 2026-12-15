#include "GeneralPreferencesPage.h"
#include "../../core/AppPaths.h"
#include "../../input/ActionManager.h"
#include "../../settings/SettingsTransaction.h"
#include "../../theme/ThemeManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QPixmap>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QFileDialog>
#include <QColorDialog>
#include <QMessageBox>

namespace Jonaki {

GeneralPreferencesPage::GeneralPreferencesPage(QWidget* parent)
    : PreferencesPageBase(parent) {
    setupUi();
}

void GeneralPreferencesPage::markDirty() {
    m_dirty = true;
    emit pageModified();
}

void GeneralPreferencesPage::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    m_subStack = new QStackedWidget(this);

    // ==========================================
    // Sub-page 0: General Settings (Dialog 354)
    // ==========================================
    auto* page0 = new QWidget(this);
    auto* l0 = new QVBoxLayout(page0);
    l0->setContentsMargins(0, 0, 0, 0);

    auto* grp0 = new QGroupBox("General Window & Behavioral Settings", page0);
    auto* v0 = new QVBoxLayout(grp0);
    m_chkSnapToEdge = new QCheckBox("Snap window to edge of screen and adjacent windows", grp0);
    m_chkSnapToEdge->setObjectName("chkSnapToEdge");
    m_chkShowTooltips = new QCheckBox("Show informative tooltips on control bar buttons", grp0);
    m_chkStoreIniFile = new QCheckBox("Store settings into .ini file (portable mode)", grp0);
    if (QFileInfo::exists(QCoreApplication::applicationDirPath() + "/portable.flag")) {
        m_chkStoreIniFile->setText("Store settings into .ini file (locked by portable.flag)");
        m_chkStoreIniFile->setEnabled(false);
    }
    m_chkPauseOnFocusLost = new QCheckBox("Pause playback when window loses focus", grp0);
    m_chkPauseOnMinimize = new QCheckBox("Pause playback when window is minimized", grp0);
    m_chkAutoRotate = new QCheckBox("Auto-rotate video based on container metadata", grp0);
    m_chkMultipleInstances = new QCheckBox("Allow multiple instances (open new player window per launch)", grp0);
    m_cmbTrayBehavior = new QComboBox(grp0);
    m_cmbTrayBehavior->addItems({"Never (Standard Window)", "Minimize to System Tray", "Minimize & Close to Tray", "Always Show in System Tray"});
    m_cmbFileOpenMode = new QComboBox(grp0);
    m_cmbFileOpenMode->addItems({
        "Add only selected files to playlist",
        "Add together similar files to playlist",
        "Add together all media files in folder"
    });

    v0->addWidget(m_chkSnapToEdge);
    v0->addWidget(m_chkShowTooltips);
    v0->addWidget(m_chkStoreIniFile);
    v0->addWidget(m_chkPauseOnFocusLost);
    v0->addWidget(m_chkPauseOnMinimize);
    v0->addWidget(m_chkAutoRotate);
    v0->addWidget(m_chkMultipleInstances);
    auto* trayRow = new QHBoxLayout();
    trayRow->addWidget(new QLabel("System Tray Icon:", grp0));
    trayRow->addWidget(m_cmbTrayBehavior, 1);
    v0->addLayout(trayRow);
    auto* openModeRow = new QHBoxLayout();
    openModeRow->addWidget(new QLabel("When Files Opened:", grp0));
    openModeRow->addWidget(m_cmbFileOpenMode, 1);
    v0->addLayout(openModeRow);
    v0->addStretch();
    l0->addWidget(grp0);

    // ==========================================
    // Sub-page 1: Startup (Dialog 354/355/457)
    // ==========================================
    auto* page1 = new QWidget(this);
    auto* l1 = new QVBoxLayout(page1);
    l1->setContentsMargins(0, 0, 0, 0);

    auto* grp1 = new QGroupBox("Startup & Initial Geometry", page1);
    auto* f1 = new QFormLayout(grp1);
    m_cmbStartupWindowSize = new QComboBox(grp1);
    m_cmbStartupWindowSize->addItems({"960x540 (Default)", "723x399 (PotPlayer Baseline)", "Last Closed Size", "Fit to Video Size"});
    m_chkRestorePosition = new QCheckBox("Restore last window position on startup", grp1);
    m_chkRestoreWindowState = new QCheckBox("Restore window state (Maximized/Minimized) on startup", grp1);
    m_chkPlayLastPlayed = new QCheckBox("Play the last played item on startup", grp1);
    m_spnDefaultVolume = new QSpinBox(grp1);
    m_spnDefaultVolume->setRange(0, 200);
    m_spnDefaultVolume->setSuffix(" %");
    m_spnDefaultVolume->setValue(100);

    f1->addRow("Startup Window Size:", m_cmbStartupWindowSize);
    f1->addRow("", m_chkRestorePosition);
    f1->addRow("", m_chkRestoreWindowState);
    f1->addRow("", m_chkPlayLastPlayed);
    f1->addRow("Default Volume on Startup:", m_spnDefaultVolume);
    l1->addWidget(grp1);
    l1->addStretch();

    // ==========================================
    // Sub-page 2: OSD (Dialog 375)
    // ==========================================
    auto* page2 = new QWidget(this);
    auto* l2 = new QVBoxLayout(page2);
    l2->setContentsMargins(0, 0, 0, 0);

    auto* grp2 = new QGroupBox("On-Screen Display (OSD) Preferences", page2);
    auto* f2 = new QFormLayout(grp2);
    m_chkOsdShowFilename = new QCheckBox("Show file name when opening media", grp2);
    m_chkOsdShowPlaybackTime = new QCheckBox("Show current playback time & duration on seek", grp2);
    m_chkOsdShowCodecInfo = new QCheckBox("Show video codec and hardware decoder in OSD", grp2);
    m_spnOsdDurationMs = new QSpinBox(grp2);
    m_spnOsdDurationMs->setRange(300, 5000);
    m_spnOsdDurationMs->setSingleStep(100);
    m_spnOsdDurationMs->setSuffix(" ms");
    m_fntOsdFont = new QFontComboBox(grp2);
    m_spnOsdFontSize = new QSpinBox(grp2);
    m_spnOsdFontSize->setRange(12, 48);
    m_spnOsdHideDelayMs = new QSpinBox(grp2);
    m_spnOsdHideDelayMs->setRange(500, 10000);
    m_spnOsdHideDelayMs->setSingleStep(250);
    m_spnOsdHideDelayMs->setSuffix(" ms");

    f2->addRow(m_chkOsdShowFilename);
    f2->addRow(m_chkOsdShowPlaybackTime);
    f2->addRow(m_chkOsdShowCodecInfo);
    f2->addRow("Display Duration:", m_spnOsdDurationMs);
    f2->addRow("OSD Font Family:", m_fntOsdFont);
    f2->addRow("OSD Font Size:", m_spnOsdFontSize);
    f2->addRow("Idle Fullscreen / Cursor Hide Delay:", m_spnOsdHideDelayMs);
    l2->addWidget(grp2);
    l2->addStretch();

    // ==========================================
    // Sub-page 3: Logo (Dialog 378)
    // ==========================================
    auto* page3 = new QWidget(this);
    auto* l3 = new QVBoxLayout(page3);
    l3->setContentsMargins(0, 0, 0, 0);

    auto* grp3 = new QGroupBox("Logo & Branding", page3);
    auto* f3 = new QFormLayout(grp3);
    m_cmbLogoType = new QComboBox(grp3);
    m_cmbLogoType->addItems({"Jonaki Default", "PotPlayer Classic Skinned", "Custom Image", "Blank"});
    m_edtCustomLogoPath = new QLineEdit(grp3);
    m_edtCustomLogoPath->setPlaceholderText("Path to PNG / JPG / WebP logo image...");
    m_btnBrowseLogo = new QPushButton("Browse...", grp3);
    auto* logoPathRow = new QHBoxLayout();
    logoPathRow->addWidget(m_edtCustomLogoPath, 1);
    logoPathRow->addWidget(m_btnBrowseLogo);
    m_chkLogoShowOnLoad = new QCheckBox("Show animated logo during file loading", grp3);
    m_chkLogoRandomOnLoad = new QCheckBox("Randomize built-in logo style on playback start/stop", grp3);
    m_edtLogoBgColor = new QLineEdit(grp3);
    m_edtLogoBgColor->setPlaceholderText("Default (Follow Theme Canvas) or #RRGGBB");
    m_btnLogoBgColor = new QPushButton("Choose...", grp3);
    m_btnResetLogoBgColor = new QPushButton("Reset", grp3);
    auto* logoBgRow = new QHBoxLayout();
    logoBgRow->addWidget(m_edtLogoBgColor, 1);
    logoBgRow->addWidget(m_btnLogoBgColor);
    logoBgRow->addWidget(m_btnResetLogoBgColor);

    connect(m_btnLogoBgColor, &QPushButton::clicked, this, [this]() {
        QColor initCol(m_edtLogoBgColor->text().trimmed());
        QColor chosen = QColorDialog::getColor(initCol.isValid() ? initCol : QColor("#121216"), this, "Idle Logo Canvas Background");
        if (chosen.isValid()) {
            m_edtLogoBgColor->setText(chosen.name());
            markDirty();
        }
    });
    connect(m_btnResetLogoBgColor, &QPushButton::clicked, this, [this]() {
        m_edtLogoBgColor->clear();
        markDirty();
    });
    connect(m_edtLogoBgColor, &QLineEdit::textChanged, this, &GeneralPreferencesPage::markDirty);

    connect(m_btnBrowseLogo, &QPushButton::clicked, this, [this]() {
        QString file = QFileDialog::getOpenFileName(this, "Choose Idle Logo Image", "", "Images (*.png *.jpg *.jpeg *.bmp *.webp);;All Files (*.*)");
        if (!file.isEmpty()) {
            m_edtCustomLogoPath->setText(file);
            int customIdx = m_cmbLogoType->findText("Custom Image");
            if (customIdx >= 0) m_cmbLogoType->setCurrentIndex(customIdx);
            markDirty();
        }
    });
    connect(m_edtCustomLogoPath, &QLineEdit::textChanged, this, &GeneralPreferencesPage::markDirty);

    f3->addRow("Idle Logo Display:", m_cmbLogoType);
    f3->addRow("Custom Logo Image:", logoPathRow);
    f3->addRow("Idle Canvas Background:", logoBgRow);
    f3->addRow("", m_chkLogoShowOnLoad);
    f3->addRow("", m_chkLogoRandomOnLoad);
    l3->addWidget(grp3);
    l3->addStretch();

    // ==========================================
    // Sub-page 4: Mouse (Dialog 366)
    // ==========================================
    auto* page4 = new QWidget(this);
    auto* l4 = new QVBoxLayout(page4);
    l4->setContentsMargins(0, 0, 0, 0);

    auto* grp4 = new QGroupBox("Mouse Click & Gesture Actions", page4);
    auto* f4 = new QFormLayout(grp4);
    m_cmbMouseLeftSingle = new QComboBox(grp4);
    m_cmbMouseLeftSingle->addItems({"Play/Pause", "Fullscreen", "Mute", "Toggle Playlist", "Control Box", "None"});
    m_cmbMouseLeftDouble = new QComboBox(grp4);
    m_cmbMouseLeftDouble->addItems({"Fullscreen", "Play/Pause", "Mute", "Toggle Playlist", "Control Box", "None"});
    m_cmbMouseMiddleClick = new QComboBox(grp4);
    m_cmbMouseMiddleClick->addItems({"Fullscreen", "Play/Pause", "Mute", "Toggle Playlist", "Control Box", "Boss Key", "Capture Frame", "None"});
    m_cmbMouseWheel = new QComboBox(grp4);
    m_cmbMouseWheel->addItems({"Volume", "Seek (5 sec)", "Zoom", "Playback Speed", "None"});
    m_chkMousePreventOutsideDrag = new QCheckBox("Prevent window dragging outside title bar", grp4);

    f4->addRow("Left Button - Single Click:", m_cmbMouseLeftSingle);
    f4->addRow("Left Button - Double Click:", m_cmbMouseLeftDouble);
    f4->addRow("Middle Button - Click:", m_cmbMouseMiddleClick);
    f4->addRow("Mouse Wheel:", m_cmbMouseWheel);
    f4->addRow("", m_chkMousePreventOutsideDrag);
    l4->addWidget(grp4);
    l4->addStretch();

    // ==========================================
    // Sub-page 5: Keyboard / Hotkeys (Dialog 367)
    // ==========================================
    auto* page5 = new QWidget(this);
    auto* l5 = new QVBoxLayout(page5);
    l5->setContentsMargins(0, 0, 0, 0);

    auto* grp5 = new QGroupBox("Keyboard Shortcut Mappings", page5);
    auto* v5 = new QVBoxLayout(grp5);
    m_chkGlobalMediaKeys = new QCheckBox("Enable global multimedia control keys (Play, Pause, Stop)", grp5);
    m_chkDisableDefaultHotkeys = new QCheckBox("Disable built-in default hotkeys (use custom shortcuts only)", grp5);
    v5->addWidget(m_chkGlobalMediaKeys);
    v5->addWidget(m_chkDisableDefaultHotkeys);

    auto* searchRow = new QHBoxLayout();
    m_edtShortcutSearch = new QLineEdit(grp5);
    m_edtShortcutSearch->setPlaceholderText("Filter actions or shortcuts...");
    m_edtShortcutSearch->setClearButtonEnabled(true);
    m_lblHotkeyConflict = new QLabel(grp5);
    m_lblHotkeyConflict->setStyleSheet("color: #ffaa44; font-size: 11px;");
    searchRow->addWidget(m_edtShortcutSearch, 1);
    searchRow->addWidget(m_lblHotkeyConflict);
    v5->addLayout(searchRow);
    connect(m_edtShortcutSearch, &QLineEdit::textChanged, this, &GeneralPreferencesPage::filterShortcutTable);

    m_tblShortcuts = new QTableWidget(0, 2, grp5);
    m_tblShortcuts->setHorizontalHeaderLabels({"Action", "Shortcut"});
    m_tblShortcuts->horizontalHeader()->setStretchLastSection(true);
    m_tblShortcuts->setColumnWidth(0, 260);
    m_tblShortcuts->verticalHeader()->setVisible(false);
    m_tblShortcuts->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tblShortcuts->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tblShortcuts->setEditTriggers(QAbstractItemView::NoEditTriggers);
    v5->addWidget(m_tblShortcuts, 1);

    auto* hkEditRow = new QHBoxLayout();
    m_keySeqEdit = new QKeySequenceEdit(grp5);
    m_btnAssignHotkey = new QPushButton("Assign", grp5);
    m_btnClearHotkey = new QPushButton("Clear", grp5);
    m_btnResetHotkeys = new QPushButton("Reset All", grp5);
    hkEditRow->addWidget(new QLabel("New Shortcut:", grp5));
    hkEditRow->addWidget(m_keySeqEdit, 1);
    hkEditRow->addWidget(m_btnAssignHotkey);
    hkEditRow->addWidget(m_btnClearHotkey);
    hkEditRow->addWidget(m_btnResetHotkeys);
    v5->addLayout(hkEditRow);

    populateShortcutTable();

    connect(m_tblShortcuts, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
        if (!m_tblShortcuts || row < 0) return;
        if (auto* keyItem = m_tblShortcuts->item(row, 1)) {
            m_keySeqEdit->setKeySequence(QKeySequence::fromString(keyItem->text(), QKeySequence::PortableText));
        }
    });
    connect(m_btnAssignHotkey, &QPushButton::clicked, this, [this]() {
        int row = m_tblShortcuts->currentRow();
        if (row < 0) return;
        QString id = m_tblShortcuts->item(row, 0)->data(Qt::UserRole).toString();
        QString seq = m_keySeqEdit->keySequence().toString(QKeySequence::PortableText);
        if (!seq.isEmpty()) {
            for (int r = 0; r < m_tblShortcuts->rowCount(); ++r) {
                if (r == row) continue;
                auto* otherKeyItem = m_tblShortcuts->item(r, 1);
                if (otherKeyItem && otherKeyItem->text().compare(seq, Qt::CaseInsensitive) == 0) {
                    QString otherName = m_tblShortcuts->item(r, 0)->text();
                    auto ans = QMessageBox::question(
                        this,
                        "Shortcut Conflict",
                        QString("'%1' is already assigned to '%2'. Reassign it to '%3'?")
                            .arg(seq, otherName, m_tblShortcuts->item(row, 0)->text()));
                    if (ans != QMessageBox::Yes) return;
                    QString otherId = m_tblShortcuts->item(r, 0)->data(Qt::UserRole).toString();
                    ActionManager::instance().setCustomHotkey(otherId.toStdString(), "");
                    otherKeyItem->setText("");
                }
            }
        }
        ActionManager::instance().setCustomHotkey(id.toStdString(), seq.toStdString());
        m_tblShortcuts->item(row, 1)->setText(seq);
        refreshConflictBanner();
        markDirty();
    });
    connect(m_btnClearHotkey, &QPushButton::clicked, this, [this]() {
        int row = m_tblShortcuts->currentRow();
        if (row < 0) return;
        QString id = m_tblShortcuts->item(row, 0)->data(Qt::UserRole).toString();
        ActionManager::instance().setCustomHotkey(id.toStdString(), "");
        m_tblShortcuts->item(row, 1)->setText("");
        m_keySeqEdit->clear();
        refreshConflictBanner();
        markDirty();
    });
    connect(m_btnResetHotkeys, &QPushButton::clicked, this, [this]() {
        ActionManager::instance().resetAllHotkeys();
        populateShortcutTable();
        markDirty();
    });

    l5->addWidget(grp5);

    // ==========================================
    // Sub-page 6: Skin / Theme (Dialog 376)
    // ==========================================
    auto* page6 = new QWidget(this);
    auto* l6 = new QVBoxLayout(page6);
    l6->setContentsMargins(0, 0, 0, 0);

    auto* grp6 = new QGroupBox("Skin && Visual Theme Configuration", page6);
    auto* f6 = new QFormLayout(grp6);
    f6->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    f6->setContentsMargins(12, 14, 12, 12);
    f6->setSpacing(8);

    m_cmbActiveSkin = new QComboBox(grp6);
    m_cmbActiveSkin->setObjectName("cmbActiveSkin");
    m_cmbActiveSkin->setMinimumWidth(260);

    m_lblActiveStatus = new QLabel(grp6);
    m_lblActiveStatus->setObjectName("lblActiveStatus");

    m_lblThemeName = new QLabel(grp6);
    m_lblThemeName->setObjectName("lblThemeName");
    QFont boldFont = m_lblThemeName->font();
    boldFont.setBold(true);
    m_lblThemeName->setFont(boldFont);

    m_lblThemeId = new QLabel(grp6);
    m_lblThemeId->setObjectName("lblThemeId");
    m_lblThemeId->setStyleSheet("color: #888890; font-family: monospace; font-size: 11px;");

    m_lblThemeAuthorVersion = new QLabel(grp6);
    m_lblThemeAuthorVersion->setObjectName("lblThemeAuthorVersion");
    m_lblThemeAuthorVersion->setStyleSheet("color: #a0a0a5; font-size: 11px;");

    m_lblThemeCompatibility = new QLabel(grp6);
    m_lblThemeCompatibility->setObjectName("lblThemeCompatibility");
    m_lblThemeCompatibility->setStyleSheet("color: #4cd964; font-size: 11px; font-weight: bold;");

    m_lblThemeDescription = new QLabel(grp6);
    m_lblThemeDescription->setObjectName("lblThemeDescription");
    m_lblThemeDescription->setWordWrap(true);
    m_lblThemeDescription->setStyleSheet("color: #c0c0c5; font-size: 11px;");

    m_lblThemePreview = new QLabel(grp6);
    m_lblThemePreview->setObjectName("lblThemePreview");
    m_lblThemePreview->setFixedSize(240, 135);
    m_lblThemePreview->setScaledContents(true);
    m_lblThemePreview->setStyleSheet("border: 1px solid #444448; border-radius: 4px; background: #141416;");

    m_lblThemeError = new QLabel(grp6);
    m_lblThemeError->setObjectName("lblThemeError");
    m_lblThemeError->setStyleSheet("color: #ff5555; font-weight: bold; font-size: 11px; padding: 4px; background: rgba(255, 50, 50, 0.1); border: 1px solid #ff5555; border-radius: 3px;");
    m_lblThemeError->setVisible(false);

    // Button Grid for Theme Operations (2x2 to prevent clipping at 751x564)
    auto* btnGridLayout = new QGridLayout();
    btnGridLayout->setSpacing(6);

    m_btnApplyThemeNow = new QPushButton("Apply Theme Now", grp6);
    m_btnApplyThemeNow->setObjectName("btnApplyThemeNow");

    m_btnResetDefault = new QPushButton("Restore Default Dark", grp6);
    m_btnResetDefault->setObjectName("btnResetDefault");

    m_btnRefreshThemes = new QPushButton("⟳ Rescan Themes", grp6);
    m_btnRefreshThemes->setObjectName("btnRefreshThemes");

    m_btnImportTheme = new QPushButton("Import Theme / Skin...", grp6);
    m_btnImportTheme->setObjectName("btnImportTheme");

    btnGridLayout->addWidget(m_btnApplyThemeNow, 0, 0);
    btnGridLayout->addWidget(m_btnResetDefault, 0, 1);
    btnGridLayout->addWidget(m_btnRefreshThemes, 1, 0);
    btnGridLayout->addWidget(m_btnImportTheme, 1, 1);

    m_chkDarkMode = new QCheckBox("Enforce system dark palette on menus && dialogs", grp6);
    m_chkDarkMode->setObjectName("chkDarkMode");
    m_chkTouchMode = new QCheckBox("Enable enlarged touchscreen control bar buttons", grp6);
    m_chkTouchMode->setObjectName("chkTouchMode");

    f6->addRow("Theme Selection:", m_cmbActiveSkin);
    f6->addRow("Active Status:", m_lblActiveStatus);
    f6->addRow("Theme Name:", m_lblThemeName);
    f6->addRow("Theme ID:", m_lblThemeId);
    f6->addRow("Author && Version:", m_lblThemeAuthorVersion);
    f6->addRow("Compatibility:", m_lblThemeCompatibility);
    f6->addRow("Description:", m_lblThemeDescription);
    f6->addRow("Preview:", m_lblThemePreview);
    f6->addRow("Actions:", btnGridLayout);
    f6->addRow("", m_lblThemeError);
    f6->addRow("", m_chkDarkMode);
    f6->addRow("", m_chkTouchMode);

    l6->addWidget(grp6);
    l6->addStretch();

    populateThemeList();

    // Add all 7 sub-pages to the internal stack
    m_subStack->addWidget(page0);
    m_subStack->addWidget(page1);
    m_subStack->addWidget(page2);
    m_subStack->addWidget(page3);
    m_subStack->addWidget(page4);
    m_subStack->addWidget(page5);
    m_subStack->addWidget(page6);

    mainLayout->addWidget(m_subStack);

    // Wire modification signals
    auto connectWidget = [this](auto* w) {
        connect(w, &QCheckBox::toggled, this, &GeneralPreferencesPage::markDirty);
    };
    connectWidget(m_chkSnapToEdge);
    connectWidget(m_chkShowTooltips);
    connectWidget(m_chkStoreIniFile);
    connectWidget(m_chkPauseOnFocusLost);
    connectWidget(m_chkPauseOnMinimize);
    connectWidget(m_chkAutoRotate);
    connectWidget(m_chkMultipleInstances);
    connect(m_cmbTrayBehavior, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbFileOpenMode, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connectWidget(m_chkRestorePosition);
    connectWidget(m_chkRestoreWindowState);
    connectWidget(m_chkPlayLastPlayed);
    connectWidget(m_chkOsdShowFilename);
    connectWidget(m_chkOsdShowPlaybackTime);
    connectWidget(m_chkOsdShowCodecInfo);
    connectWidget(m_chkLogoShowOnLoad);
    connectWidget(m_chkLogoRandomOnLoad);
    connectWidget(m_chkMousePreventOutsideDrag);
    connectWidget(m_chkGlobalMediaKeys);
    connectWidget(m_chkDisableDefaultHotkeys);
    connectWidget(m_chkDarkMode);
    connectWidget(m_chkTouchMode);

    connect(m_cmbStartupWindowSize, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_spnDefaultVolume, &QSpinBox::valueChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_spnOsdDurationMs, &QSpinBox::valueChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_fntOsdFont, &QFontComboBox::currentFontChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_spnOsdFontSize, &QSpinBox::valueChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_spnOsdHideDelayMs, &QSpinBox::valueChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbLogoType, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbMouseLeftSingle, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbMouseLeftDouble, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbMouseMiddleClick, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbMouseWheel, &QComboBox::currentIndexChanged, this, &GeneralPreferencesPage::markDirty);
    connect(m_cmbActiveSkin, &QComboBox::currentIndexChanged, this, [this]() {
        updateThemeDetails();
        markDirty();
    });

    connect(m_btnApplyThemeNow, &QPushButton::clicked, this, [this]() {
        QString sel = m_cmbActiveSkin->currentData().toString();
        if (sel.isEmpty()) sel = m_cmbActiveSkin->currentText();
        QString err;
        if (ThemeManager::instance().applyTheme(sel, &err)) {
            if (m_lblThemeError) m_lblThemeError->setVisible(false);
            updateThemeDetails();
            markDirty();
        } else {
            if (m_lblThemeError) {
                m_lblThemeError->setText("Apply error: " + err);
                m_lblThemeError->setVisible(true);
            }
        }
    });

    connect(m_btnResetDefault, &QPushButton::clicked, this, [this]() {
        int idx = m_cmbActiveSkin->findData("default_dark");
        if (idx >= 0) {
            m_cmbActiveSkin->setCurrentIndex(idx);
            QString err;
            ThemeManager::instance().applyTheme("default_dark", &err);
            if (m_lblThemeError) m_lblThemeError->setVisible(false);
            updateThemeDetails();
            markDirty();
        }
    });

    connect(m_btnRefreshThemes, &QPushButton::clicked, this, [this]() {
        ThemeManager::instance().scanThemes();
        populateThemeList();
        if (m_lblThemeError) m_lblThemeError->setVisible(false);
    });

    connect(m_btnImportTheme, &QPushButton::clicked, this, [this]() {
        QString path = QFileDialog::getOpenFileName(this, "Import PotPlayer Skin (.dsf) or Directory",
                                                    "", "Skin Files (*.dsf);;All Files (*.*)");
        if (path.isEmpty()) return;
        QString err;
        if (ThemeManager::instance().loadPotPlayerSkin(path, &err)) {
            if (m_lblThemeError) m_lblThemeError->setVisible(false);
            populateThemeList();
            updateThemeDetails();
            markDirty();
            QMessageBox::information(this, "Skin Imported", "PotPlayer skin imported and activated successfully.");
        } else {
            if (m_lblThemeError) {
                m_lblThemeError->setText("Import error: " + err);
                m_lblThemeError->setVisible(true);
            }
            QMessageBox::warning(this, "Skin Import Error", "Failed to import skin:\n" + err);
        }
    });

    updateThemeDetails();
}

void GeneralPreferencesPage::populateShortcutTable() {
    if (!m_tblShortcuts) return;
    const auto& actions = ActionManager::instance().getAllActions();
    m_tblShortcuts->setRowCount(static_cast<int>(actions.size()));
    for (int i = 0; i < static_cast<int>(actions.size()); ++i) {
        const auto& a = actions[i];
        auto* nameItem = new QTableWidgetItem(QString::fromStdString(a.displayName));
        nameItem->setData(Qt::UserRole, QString::fromStdString(a.identifier));
        auto* keyItem = new QTableWidgetItem(QString::fromStdString(ActionManager::instance().effectiveHotkey(a.identifier)));
        m_tblShortcuts->setItem(i, 0, nameItem);
        m_tblShortcuts->setItem(i, 1, keyItem);
    }
    if (m_edtShortcutSearch) filterShortcutTable(m_edtShortcutSearch->text());
    refreshConflictBanner();
}

void GeneralPreferencesPage::filterShortcutTable(const QString& text) {
    if (!m_tblShortcuts) return;
    QString q = text.trimmed();
    for (int r = 0; r < m_tblShortcuts->rowCount(); ++r) {
        auto* aIt = m_tblShortcuts->item(r, 0);
        auto* kIt = m_tblShortcuts->item(r, 1);
        bool match = q.isEmpty() ||
                     (aIt && aIt->text().contains(q, Qt::CaseInsensitive)) ||
                     (kIt && kIt->text().contains(q, Qt::CaseInsensitive));
        m_tblShortcuts->setRowHidden(r, !match);
    }
}

void GeneralPreferencesPage::refreshConflictBanner() {
    if (!m_lblHotkeyConflict) return;
    auto conflicts = ActionManager::instance().findHotkeyConflicts();
    if (conflicts.empty()) {
        m_lblHotkeyConflict->setText("No conflicts");
        m_lblHotkeyConflict->setStyleSheet("color: #6ccf7a; font-size: 11px;");
    } else {
        m_lblHotkeyConflict->setText(QString("%1 conflict(s)").arg(conflicts.size()));
        m_lblHotkeyConflict->setStyleSheet("color: #ff6655; font-size: 11px; font-weight: bold;");
    }
}

void GeneralPreferencesPage::populateThemeList() {
    if (!m_cmbActiveSkin) return;
    QString currentSel = m_cmbActiveSkin->currentData().toString();
    m_cmbActiveSkin->blockSignals(true);
    m_cmbActiveSkin->clear();

    auto themes = ThemeManager::instance().availableThemes();
    if (themes.isEmpty()) {
        ThemeManager::instance().scanThemes();
        themes = ThemeManager::instance().availableThemes();
    }
    for (const auto& th : themes) {
        m_cmbActiveSkin->addItem(th.name + " (" + th.id + ")", th.id);
    }
    if (m_cmbActiveSkin->count() == 0) {
        m_cmbActiveSkin->addItem("Default Dark (default_dark)", "default_dark");
        m_cmbActiveSkin->addItem("Classic Navy (classic_navy)", "classic_navy");
        m_cmbActiveSkin->addItem("Clean Light (clean_light)", "clean_light");
    }

    int idx = m_cmbActiveSkin->findData(currentSel);
    if (idx >= 0) {
        m_cmbActiveSkin->setCurrentIndex(idx);
    } else {
        int actIdx = m_cmbActiveSkin->findData(ThemeManager::instance().activeThemeId());
        if (actIdx >= 0) m_cmbActiveSkin->setCurrentIndex(actIdx);
        else m_cmbActiveSkin->setCurrentIndex(0);
    }
    m_cmbActiveSkin->blockSignals(false);

    updateThemeDetails();
}

void GeneralPreferencesPage::updateThemeDetails() {
    if (!m_cmbActiveSkin) return;
    QString themeId = m_cmbActiveSkin->currentData().toString();
    if (themeId.isEmpty()) {
        themeId = m_cmbActiveSkin->currentText();
    }

    QString activeId = ThemeManager::instance().activeThemeId();
    bool isActive = (themeId == activeId);

    if (m_lblActiveStatus) {
        if (isActive) {
            m_lblActiveStatus->setText("● Active");
            m_lblActiveStatus->setStyleSheet("color: #4cd964; font-weight: bold;");
        } else {
            m_lblActiveStatus->setText("○ Available (Not Active)");
            m_lblActiveStatus->setStyleSheet("color: #ff9500;");
        }
    }

    const auto* manifest = ThemeManager::instance().findManifest(themeId);
    if (manifest) {
        if (m_lblThemeName) m_lblThemeName->setText(manifest->name);
        if (m_lblThemeId) m_lblThemeId->setText(manifest->id);
        if (m_lblThemeAuthorVersion) {
            m_lblThemeAuthorVersion->setText(QString("Author: %1 | Version: %2")
                                                .arg(manifest->author, manifest->version));
        }
        if (m_lblThemeCompatibility) {
            m_lblThemeCompatibility->setText(QString("Schema: %1 | Min App: %2 | Status: Verified Native")
                                                .arg(manifest->schemaVersion, manifest->minAppVersion));
            m_lblThemeCompatibility->setStyleSheet("color: #4cd964; font-size: 11px;");
        }
        if (m_lblThemeDescription) m_lblThemeDescription->setText(manifest->description);

        if (m_lblThemePreview) {
            if (!manifest->previewImage.isEmpty()) {
                QString prevPath = manifest->themeDirectory + "/" + manifest->previewImage;
                if (QFile::exists(prevPath)) {
                    m_lblThemePreview->setPixmap(QPixmap(prevPath));
                } else {
                    m_lblThemePreview->clear();
                }
            } else {
                m_lblThemePreview->clear();
            }
        }
    } else {
        if (m_lblThemeName) m_lblThemeName->setText(themeId);
        if (m_lblThemeId) m_lblThemeId->setText(themeId);
        if (m_lblThemeAuthorVersion) m_lblThemeAuthorVersion->setText("Embedded clean-room fallback");
        if (m_lblThemeCompatibility) {
            m_lblThemeCompatibility->setText("Embedded Built-in Theme");
            m_lblThemeCompatibility->setStyleSheet("color: #0a84ff; font-size: 11px;");
        }
        if (m_lblThemeDescription) m_lblThemeDescription->setText("Clean-room fallback theme embedded in binary.");
        if (m_lblThemePreview) m_lblThemePreview->clear();
    }
}

void GeneralPreferencesPage::showSubPage(int subPageIndex) {
    if (subPageIndex >= 0 && subPageIndex < m_subStack->count()) {
        m_subStack->setCurrentIndex(subPageIndex);
    }
}

void GeneralPreferencesPage::loadFrom(const SettingsTransaction& tx) {
    m_chkSnapToEdge->setChecked(tx.getBool("General", "SnapToEdge", true));
    m_chkShowTooltips->setChecked(tx.getBool("General", "ShowTooltips", true));
    const bool lockedPortable = QFileInfo::exists(QCoreApplication::applicationDirPath() + "/portable.flag");
    m_chkStoreIniFile->setChecked(lockedPortable ? true : tx.getBool("General", "StoreIniFile", AppPaths::isPortableMode()));
    m_chkPauseOnFocusLost->setChecked(tx.getBool("General", "PauseOnFocusLost", false));
    m_chkPauseOnMinimize->setChecked(tx.getBool("General", "PauseOnMinimize", true));
    m_chkAutoRotate->setChecked(tx.getBool("General", "AutoRotate", true));
    m_chkMultipleInstances->setChecked(tx.getBool("General", "MultipleInstances", false));
    m_cmbTrayBehavior->setCurrentIndex(std::clamp(tx.getInt("General", "TrayBehavior", 0), 0, 3));
    const int openMode = tx.getBool("Playback", "AutoAddSimilarFiles", true)
                             ? std::clamp(tx.getInt("Playback", "FileOpenAddMode", 1), 1, 2)
                             : 0;
    m_cmbFileOpenMode->setCurrentIndex(openMode);

    m_cmbStartupWindowSize->setCurrentText(QString::fromStdString(tx.getString("Startup", "WindowSize", "723x399 (PotPlayer Baseline)")));
    m_chkRestorePosition->setChecked(tx.getBool("Startup", "RestorePosition", true));
    m_chkRestoreWindowState->setChecked(tx.getBool("Startup", "RestoreWindowState", false));
    m_chkPlayLastPlayed->setChecked(tx.getBool("Startup", "PlayLastPlayed", false));
    m_spnDefaultVolume->setValue(tx.getInt("Startup", "DefaultVolume", 100));

    m_chkOsdShowFilename->setChecked(tx.getBool("OSD", "ShowFilename", true));
    m_chkOsdShowPlaybackTime->setChecked(tx.getBool("OSD", "ShowPlaybackTime", true));
    m_chkOsdShowCodecInfo->setChecked(tx.getBool("OSD", "ShowCodecInfo", false));
    m_spnOsdDurationMs->setValue(tx.getInt("OSD", "DurationMs", 1500));
    m_fntOsdFont->setCurrentFont(QFont(QString::fromStdString(tx.getString("OSD", "FontName", "Segoe UI"))));
    m_spnOsdFontSize->setValue(tx.getInt("OSD", "FontSize", 20));
    m_spnOsdHideDelayMs->setValue(tx.getInt("OSD", "HideDelayMs", 2500));

    m_cmbLogoType->setCurrentText(QString::fromStdString(tx.getString("Logo", "Type", "Jonaki Default")));
    m_edtCustomLogoPath->setText(QString::fromStdString(tx.getString("Logo", "CustomImagePath", "")));
    m_chkLogoShowOnLoad->setChecked(tx.getBool("Logo", "ShowOnLoad", true));
    m_chkLogoRandomOnLoad->setChecked(tx.getBool("Logo", "RandomOnLoad", false));
    m_edtLogoBgColor->setText(QString::fromStdString(tx.getString("Logo", "CustomBgColor", "")));

    m_cmbMouseLeftSingle->setCurrentText(QString::fromStdString(tx.getString("Mouse", "LeftSingleClick", "Play/Pause")));
    m_cmbMouseLeftDouble->setCurrentText(QString::fromStdString(tx.getString("Mouse", "LeftDoubleClick", "Fullscreen")));
    m_cmbMouseMiddleClick->setCurrentText(QString::fromStdString(tx.getString("Mouse", "MiddleClick", "Fullscreen")));
    m_cmbMouseWheel->setCurrentText(QString::fromStdString(tx.getString("Mouse", "WheelAction", "Volume")));
    m_chkMousePreventOutsideDrag->setChecked(tx.getBool("Mouse", "PreventOutsideDrag", false));

    m_chkGlobalMediaKeys->setChecked(tx.getBool("Keyboard", "GlobalMediaKeys", true));
    m_chkDisableDefaultHotkeys->setChecked(tx.getBool("Keyboard", "DisableDefaultHotkeys", false));
    ActionManager::instance().loadFromSettings();
    populateShortcutTable();

    populateThemeList();
    std::string savedTheme = tx.getString("General", "Theme", "default_dark");
    int idx = m_cmbActiveSkin->findData(QString::fromStdString(savedTheme));
    if (idx < 0) {
        idx = m_cmbActiveSkin->findText(QString::fromStdString(savedTheme), Qt::MatchContains);
    }
    if (idx >= 0) {
        m_cmbActiveSkin->setCurrentIndex(idx);
    }
    m_chkDarkMode->setChecked(tx.getBool("Skin", "DarkMode", true));
    m_chkTouchMode->setChecked(tx.getBool("Skin", "TouchMode", false));
    updateThemeDetails();

    m_dirty = false;
}

void GeneralPreferencesPage::saveTo(SettingsTransaction& tx) {
    tx.setBool("General", "SnapToEdge", m_chkSnapToEdge->isChecked());
    tx.setBool("General", "ShowTooltips", m_chkShowTooltips->isChecked());
    tx.setBool("General", "StoreIniFile", m_chkStoreIniFile->isChecked());
    tx.setBool("General", "PauseOnFocusLost", m_chkPauseOnFocusLost->isChecked());
    tx.setBool("General", "PauseOnMinimize", m_chkPauseOnMinimize->isChecked());
    tx.setBool("General", "AutoRotate", m_chkAutoRotate->isChecked());
    tx.setBool("General", "MultipleInstances", m_chkMultipleInstances->isChecked());
    tx.setInt("General", "TrayBehavior", m_cmbTrayBehavior->currentIndex());
    tx.setInt("Playback", "FileOpenAddMode", m_cmbFileOpenMode->currentIndex());
    tx.setBool("Playback", "AutoAddSimilarFiles", m_cmbFileOpenMode->currentIndex() != 0);

    tx.setString("Startup", "WindowSize", m_cmbStartupWindowSize->currentText().toStdString());
    tx.setBool("Startup", "RestorePosition", m_chkRestorePosition->isChecked());
    tx.setBool("Startup", "RestoreWindowState", m_chkRestoreWindowState->isChecked());
    tx.setBool("Startup", "PlayLastPlayed", m_chkPlayLastPlayed->isChecked());
    tx.setInt("Startup", "DefaultVolume", m_spnDefaultVolume->value());

    tx.setBool("OSD", "ShowFilename", m_chkOsdShowFilename->isChecked());
    tx.setBool("OSD", "ShowPlaybackTime", m_chkOsdShowPlaybackTime->isChecked());
    tx.setBool("OSD", "ShowCodecInfo", m_chkOsdShowCodecInfo->isChecked());
    tx.setInt("OSD", "DurationMs", m_spnOsdDurationMs->value());
    tx.setString("OSD", "FontName", m_fntOsdFont->currentFont().family().toStdString());
    tx.setInt("OSD", "FontSize", m_spnOsdFontSize->value());
    tx.setInt("OSD", "HideDelayMs", m_spnOsdHideDelayMs->value());

    tx.setString("Logo", "Type", m_cmbLogoType->currentText().toStdString());
    tx.setString("Logo", "CustomImagePath", m_edtCustomLogoPath->text().trimmed().toStdString());
    tx.setBool("Logo", "ShowOnLoad", m_chkLogoShowOnLoad->isChecked());
    tx.setBool("Logo", "RandomOnLoad", m_chkLogoRandomOnLoad->isChecked());
    tx.setString("Logo", "CustomBgColor", m_edtLogoBgColor->text().trimmed().toStdString());

    tx.setString("Mouse", "LeftSingleClick", m_cmbMouseLeftSingle->currentText().toStdString());
    tx.setString("Mouse", "LeftDoubleClick", m_cmbMouseLeftDouble->currentText().toStdString());
    tx.setString("Mouse", "MiddleClick", m_cmbMouseMiddleClick->currentText().toStdString());
    tx.setString("Mouse", "WheelAction", m_cmbMouseWheel->currentText().toStdString());
    tx.setBool("Mouse", "PreventOutsideDrag", m_chkMousePreventOutsideDrag->isChecked());

    tx.setBool("Keyboard", "GlobalMediaKeys", m_chkGlobalMediaKeys->isChecked());
    tx.setBool("Keyboard", "DisableDefaultHotkeys", m_chkDisableDefaultHotkeys->isChecked());
    ActionManager::instance().saveToSettings();

    QString selTheme = m_cmbActiveSkin->currentData().toString();
    if (selTheme.isEmpty()) selTheme = m_cmbActiveSkin->currentText();
    if (!m_chkDarkMode->isChecked() && selTheme == "default_dark") {
        selTheme = "clean_light";
    } else if (m_chkDarkMode->isChecked() && selTheme == "clean_light") {
        selTheme = "default_dark";
    }
    tx.setString("General", "Theme", selTheme.toStdString());
    tx.setString("Skin", "ActiveSkin", selTheme.toStdString());
    tx.setBool("Skin", "DarkMode", m_chkDarkMode->isChecked());
    tx.setBool("Skin", "TouchMode", m_chkTouchMode->isChecked());

    QString err;
    ThemeManager::instance().applyTheme(selTheme, &err);

    m_dirty = false;
}

void GeneralPreferencesPage::resetToDefaults(SettingsTransaction& tx) {
    tx.setBool("General", "SnapToEdge", true);
    tx.setBool("General", "ShowTooltips", true);
    tx.setBool("General", "StoreIniFile", true);
    tx.setBool("General", "PauseOnFocusLost", false);
    tx.setBool("General", "PauseOnMinimize", true);
    tx.setBool("General", "AutoRotate", true);
    tx.setBool("General", "MultipleInstances", false);
    tx.setInt("General", "TrayBehavior", 0);
    tx.setInt("Playback", "FileOpenAddMode", 1);
    tx.setBool("Playback", "AutoAddSimilarFiles", true);

    tx.setString("Startup", "WindowSize", "723x399 (PotPlayer Baseline)");
    tx.setBool("Startup", "RestorePosition", true);
    tx.setBool("Startup", "RestoreWindowState", false);
    tx.setBool("Startup", "PlayLastPlayed", false);
    tx.setInt("Startup", "DefaultVolume", 100);

    tx.setBool("OSD", "ShowFilename", true);
    tx.setBool("OSD", "ShowPlaybackTime", true);
    tx.setBool("OSD", "ShowCodecInfo", false);
    tx.setInt("OSD", "DurationMs", 1500);
    tx.setString("OSD", "FontName", "Segoe UI");
    tx.setInt("OSD", "FontSize", 20);
    tx.setInt("OSD", "HideDelayMs", 2500);

    tx.setString("Logo", "Type", "Jonaki Default");
    tx.setString("Logo", "CustomImagePath", "");
    tx.setBool("Logo", "ShowOnLoad", true);
    tx.setBool("Logo", "RandomOnLoad", false);
    tx.setString("Logo", "CustomBgColor", "");

    tx.setString("Mouse", "LeftSingleClick", "Play/Pause");
    tx.setString("Mouse", "LeftDoubleClick", "Fullscreen");
    tx.setString("Mouse", "MiddleClick", "Fullscreen");
    tx.setString("Mouse", "WheelAction", "Volume");
    tx.setBool("Mouse", "PreventOutsideDrag", false);

    tx.setBool("Keyboard", "GlobalMediaKeys", true);
    tx.setBool("Keyboard", "DisableDefaultHotkeys", false);

    tx.setString("General", "Theme", "default_dark");
    tx.setString("Skin", "ActiveSkin", "default_dark");
    tx.setBool("Skin", "DarkMode", true);
    tx.setBool("Skin", "TouchMode", false);

    loadFrom(tx);
    markDirty();
}

bool GeneralPreferencesPage::isDirty() const {
    return m_dirty;
}

} // namespace Jonaki
