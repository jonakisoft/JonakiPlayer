#pragma once

#include "PreferencesPageBase.h"
#include <QStackedWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QFontComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QKeySequenceEdit>

namespace Jonaki {

class GeneralPreferencesPage : public PreferencesPageBase {
    Q_OBJECT

public:
    explicit GeneralPreferencesPage(QWidget* parent = nullptr);

    void loadFrom(const SettingsTransaction& tx) override;
    void saveTo(SettingsTransaction& tx) override;
    void resetToDefaults(SettingsTransaction& tx) override;
    bool isDirty() const override;
    void showSubPage(int subPageIndex) override;

private:
    void setupUi();

    QStackedWidget* m_subStack = nullptr;

    // Sub-page 0: General Settings (Dialog 354)
    QCheckBox* m_chkSnapToEdge = nullptr;
    QCheckBox* m_chkShowTooltips = nullptr;
    QCheckBox* m_chkStoreIniFile = nullptr;
    QCheckBox* m_chkPauseOnFocusLost = nullptr;
    QCheckBox* m_chkPauseOnMinimize = nullptr;
    QCheckBox* m_chkAutoRotate = nullptr;
    QCheckBox* m_chkMultipleInstances = nullptr;
    QComboBox* m_cmbTrayBehavior = nullptr;
    QComboBox* m_cmbFileOpenMode = nullptr;

    // Sub-page 1: Startup (Dialog 354/355/457)
    QComboBox* m_cmbStartupWindowSize = nullptr;
    QCheckBox* m_chkRestorePosition = nullptr;
    QCheckBox* m_chkRestoreWindowState = nullptr;
    QCheckBox* m_chkPlayLastPlayed = nullptr;
    QSpinBox* m_spnDefaultVolume = nullptr;

    // Sub-page 2: OSD (Dialog 375)
    QCheckBox* m_chkOsdShowFilename = nullptr;
    QCheckBox* m_chkOsdShowPlaybackTime = nullptr;
    QCheckBox* m_chkOsdShowCodecInfo = nullptr;
    QSpinBox* m_spnOsdDurationMs = nullptr;
    QFontComboBox* m_fntOsdFont = nullptr;
    QSpinBox* m_spnOsdFontSize = nullptr;
    QSpinBox* m_spnOsdHideDelayMs = nullptr;

    // Sub-page 3: Logo (Dialog 378)
    QComboBox* m_cmbLogoType = nullptr;
    QLineEdit* m_edtCustomLogoPath = nullptr;
    QPushButton* m_btnBrowseLogo = nullptr;
    QCheckBox* m_chkLogoShowOnLoad = nullptr;
    QCheckBox* m_chkLogoRandomOnLoad = nullptr;
    QLineEdit* m_edtLogoBgColor = nullptr;
    QPushButton* m_btnLogoBgColor = nullptr;
    QPushButton* m_btnResetLogoBgColor = nullptr;

    // Sub-page 4: Mouse (Dialog 366)
    QComboBox* m_cmbMouseLeftSingle = nullptr;
    QComboBox* m_cmbMouseLeftDouble = nullptr;
    QComboBox* m_cmbMouseMiddleClick = nullptr;
    QComboBox* m_cmbMouseWheel = nullptr;
    QCheckBox* m_chkMousePreventOutsideDrag = nullptr;

    // Sub-page 5: Keyboard / Hotkeys (Dialog 367)
    QCheckBox* m_chkGlobalMediaKeys = nullptr;
    QCheckBox* m_chkDisableDefaultHotkeys = nullptr;
    QLineEdit* m_edtShortcutSearch = nullptr;
    QLabel* m_lblHotkeyConflict = nullptr;
    QTableWidget* m_tblShortcuts = nullptr;
    QKeySequenceEdit* m_keySeqEdit = nullptr;
    QPushButton* m_btnAssignHotkey = nullptr;
    QPushButton* m_btnClearHotkey = nullptr;
    QPushButton* m_btnResetHotkeys = nullptr;
    void populateShortcutTable();
    void filterShortcutTable(const QString& text);
    void refreshConflictBanner();

    // Sub-page 6: Skin / Theme (Dialog 376)
    QComboBox* m_cmbActiveSkin = nullptr;
    QCheckBox* m_chkDarkMode = nullptr;
    QCheckBox* m_chkTouchMode = nullptr;
    QLabel* m_lblThemeName = nullptr;
    QLabel* m_lblThemeId = nullptr;
    QLabel* m_lblThemeAuthorVersion = nullptr;
    QLabel* m_lblThemeDescription = nullptr;
    QLabel* m_lblThemeCompatibility = nullptr;
    QLabel* m_lblActiveStatus = nullptr;
    QLabel* m_lblThemeError = nullptr;
    QLabel* m_lblThemePreview = nullptr;

    QPushButton* m_btnApplyThemeNow = nullptr;
    QPushButton* m_btnResetDefault = nullptr;
    QPushButton* m_btnRefreshThemes = nullptr;
    QPushButton* m_btnImportTheme = nullptr;

    void updateThemeDetails();
    void populateThemeList();

    bool m_dirty = false;
    void markDirty();
};

} // namespace Jonaki
