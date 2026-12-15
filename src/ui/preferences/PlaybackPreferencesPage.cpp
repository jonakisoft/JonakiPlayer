#include "PlaybackPreferencesPage.h"
#include "../../settings/SettingsTransaction.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QGroupBox>

namespace Jonaki {

PlaybackPreferencesPage::PlaybackPreferencesPage(QWidget* parent)
    : PreferencesPageBase(parent) {
    setupUi();
}

void PlaybackPreferencesPage::markDirty() {
    m_dirty = true;
    emit pageModified();
}

void PlaybackPreferencesPage::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    m_subStack = new QStackedWidget(this);

    // ==========================================
    // Sub-page 0: Playback Settings (Dialog 358)
    // ==========================================
    auto* page0 = new QWidget(this);
    auto* l0 = new QVBoxLayout(page0);
    l0->setContentsMargins(0, 0, 0, 0);

    auto* grp0 = new QGroupBox("Playback History & Window Behavior", page0);
    auto* v0 = new QVBoxLayout(grp0);
    m_chkRememberVideoPositions = new QCheckBox("Remember video playback positions in SQLite database", grp0);
    m_chkRememberAudioPositions = new QCheckBox("Remember audio playback positions", grp0);
    m_chkPreventScreenSaver = new QCheckBox("Prevent screensaver and display sleep during playback", grp0);
    m_chkAutoAddSimilarFiles = new QCheckBox("Automatically add similar files in directory to playlist", grp0);
    m_chkHideCursor = new QCheckBox("Hide mouse cursor during idle windowed playback", grp0);
    m_chkKeepAudioSync = new QCheckBox("Keep audio sync delay when switching files", grp0);
    m_chkKeepSubSync = new QCheckBox("Keep subtitle sync delay when switching files", grp0);
    m_chkRecursiveFolder = new QCheckBox("Scan subfolders recursively when opening folders", grp0);
    m_chkPlaylistAutoHide = new QCheckBox("Auto-hide playlist drawer when mouse leaves panel", grp0);
    m_chkRestoreLastPlaylist = new QCheckBox("Restore last active playlist on startup", grp0);

    v0->addWidget(m_chkRememberVideoPositions);
    v0->addWidget(m_chkRememberAudioPositions);
    v0->addWidget(m_chkPreventScreenSaver);
    v0->addWidget(m_chkAutoAddSimilarFiles);
    v0->addWidget(m_chkHideCursor);
    v0->addWidget(m_chkKeepAudioSync);
    v0->addWidget(m_chkKeepSubSync);
    v0->addWidget(m_chkRecursiveFolder);
    v0->addWidget(m_chkPlaylistAutoHide);
    v0->addWidget(m_chkRestoreLastPlaylist);
    v0->addStretch();
    l0->addWidget(grp0);

    // ==========================================
    // Sub-page 1: Time Jump (Dialog 364)
    // ==========================================
    auto* page1 = new QWidget(this);
    auto* l1 = new QVBoxLayout(page1);
    l1->setContentsMargins(0, 0, 0, 0);

    auto* grp1 = new QGroupBox("Timeline Seeking & Jump Step Intervals", page1);
    auto* f1 = new QFormLayout(grp1);
    m_chkJumpKeyframe = new QCheckBox("Jump to nearest keyframe for instantaneous seeks (recommended)", grp1);
    m_spnShortJumpSec = new QSpinBox(grp1);
    m_spnShortJumpSec->setRange(1, 60);
    m_spnShortJumpSec->setSuffix(" sec (Left/Right Arrows)");
    m_spnMediumJumpSec = new QSpinBox(grp1);
    m_spnMediumJumpSec->setRange(5, 300);
    m_spnMediumJumpSec->setSuffix(" sec (Ctrl+Left/Right Arrows)");
    m_spnLongJumpSec = new QSpinBox(grp1);
    m_spnLongJumpSec->setRange(10, 600);
    m_spnLongJumpSec->setSuffix(" sec (Shift+Left/Right Arrows)");
    m_spnSpeedStepPct = new QSpinBox(grp1);
    m_spnSpeedStepPct->setRange(5, 50);
    m_spnSpeedStepPct->setSingleStep(5);
    m_spnSpeedStepPct->setSuffix("% (C/X speed adjust step)");

    f1->addRow("", m_chkJumpKeyframe);
    f1->addRow("Short Jump Interval:", m_spnShortJumpSec);
    f1->addRow("Medium Jump Interval:", m_spnMediumJumpSec);
    f1->addRow("Long Jump Interval:", m_spnLongJumpSec);
    f1->addRow("Playback Speed Step:", m_spnSpeedStepPct);
    l1->addWidget(grp1);

    auto* grpSeek = new QGroupBox("Seek Bar Display Options", page1);
    auto* vSeek = new QVBoxLayout(grpSeek);
    m_chkSeekThumbnails = new QCheckBox("Show preview thumbnails when hovering over seek bar", grpSeek);
    m_chkSeekChapters = new QCheckBox("Show chapter tick markers on seek bar", grpSeek);
    m_chkSeekBookmarks = new QCheckBox("Show bookmark markers on seek bar", grpSeek);
    m_chkSeekTimeTooltip = new QCheckBox("Show hover time tooltip on seek bar", grpSeek);
    vSeek->addWidget(m_chkSeekThumbnails);
    vSeek->addWidget(m_chkSeekChapters);
    vSeek->addWidget(m_chkSeekBookmarks);
    vSeek->addWidget(m_chkSeekTimeTooltip);
    l1->addWidget(grpSeek);
    l1->addStretch();

    // ==========================================
    // Sub-page 2: Repeat & Resume (Dialog 358/377)
    // ==========================================
    auto* page2 = new QWidget(this);
    auto* l2 = new QVBoxLayout(page2);
    l2->setContentsMargins(0, 0, 0, 0);

    auto* grp2 = new QGroupBox("Repeat Modes & Auto-Resume Thresholds", page2);
    auto* f2 = new QFormLayout(grp2);
    m_cmbRepeatMode = new QComboBox(grp2);
    m_cmbRepeatMode->addItems({"0: Do Not Repeat (Stop at end)", "1: Repeat Current Track", "2: Repeat Entire Playlist", "3: Shuffle Playlist"});
    m_chkAutoResume = new QCheckBox("Automatically resume playback from recorded position", grp2);
    m_spnMinResumeThresholdSec = new QSpinBox(grp2);
    m_spnMinResumeThresholdSec->setRange(1, 120);
    m_spnMinResumeThresholdSec->setSuffix(" sec");

    f2->addRow("Default Repeat Mode:", m_cmbRepeatMode);
    f2->addRow("", m_chkAutoResume);
    f2->addRow("Minimum Duration to Record Resume Position:", m_spnMinResumeThresholdSec);
    l2->addWidget(grp2);

    auto* grpSkip = new QGroupBox("Auto-Skip Intro / Outro & Chapters", page2);
    auto* fSkip = new QFormLayout(grpSkip);
    m_chkSkipEnabled = new QCheckBox("Enable automatic Intro / Outro skip during playback", grpSkip);
    m_spnSkipIntroSec = new QSpinBox(grpSkip);
    m_spnSkipIntroSec->setRange(0, 600);
    m_spnSkipIntroSec->setSuffix(" sec (0 = disabled)");
    m_spnSkipOutroSec = new QSpinBox(grpSkip);
    m_spnSkipOutroSec->setRange(0, 600);
    m_spnSkipOutroSec->setSuffix(" sec before end (0 = disabled)");
    m_chkSkipChapters = new QCheckBox("Auto-skip chapters titled Intro / OP / ED / Outro / Credits", grpSkip);

    fSkip->addRow("", m_chkSkipEnabled);
    fSkip->addRow("Skip Opening / Intro:", m_spnSkipIntroSec);
    fSkip->addRow("Skip Ending / Outro:", m_spnSkipOutroSec);
    fSkip->addRow("", m_chkSkipChapters);
    l2->addWidget(grpSkip);
    l2->addStretch();

    m_subStack->addWidget(page0);
    m_subStack->addWidget(page1);
    m_subStack->addWidget(page2);

    mainLayout->addWidget(m_subStack);

    // Signals
    connect(m_chkRememberVideoPositions, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkRememberAudioPositions, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkPreventScreenSaver, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkAutoAddSimilarFiles, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkHideCursor, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkKeepAudioSync, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkKeepSubSync, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkRecursiveFolder, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkPlaylistAutoHide, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkRestoreLastPlaylist, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_spnSpeedStepPct, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkJumpKeyframe, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkSeekThumbnails, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkSeekChapters, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkSeekBookmarks, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkSeekTimeTooltip, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkAutoResume, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkSkipEnabled, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);
    connect(m_chkSkipChapters, &QCheckBox::toggled, this, &PlaybackPreferencesPage::markDirty);

    connect(m_spnShortJumpSec, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_spnMediumJumpSec, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_spnLongJumpSec, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_cmbRepeatMode, &QComboBox::currentIndexChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_spnMinResumeThresholdSec, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_spnSkipIntroSec, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
    connect(m_spnSkipOutroSec, &QSpinBox::valueChanged, this, &PlaybackPreferencesPage::markDirty);
}

void PlaybackPreferencesPage::showSubPage(int subPageIndex) {
    if (subPageIndex >= 0 && subPageIndex < m_subStack->count()) {
        m_subStack->setCurrentIndex(subPageIndex);
    }
}

void PlaybackPreferencesPage::loadFrom(const SettingsTransaction& tx) {
    m_chkRememberVideoPositions->setChecked(tx.getBool("Playback", "RememberVideoPositions", true));
    m_chkRememberAudioPositions->setChecked(tx.getBool("Playback", "RememberAudioPositions", true));
    m_chkPreventScreenSaver->setChecked(tx.getBool("Playback", "PreventScreenSaver", true));
    m_chkAutoAddSimilarFiles->setChecked(tx.getBool("Playback", "AutoAddSimilarFiles", true));
    m_chkHideCursor->setChecked(tx.getBool("Playback", "HideCursorDuringPlayback", true));
    m_chkKeepAudioSync->setChecked(tx.getBool("Playback", "KeepAudioSync", false));
    m_chkKeepSubSync->setChecked(tx.getBool("Playback", "KeepSubSync", false));
    m_chkRecursiveFolder->setChecked(tx.getBool("Playback", "RecursiveFolderAdd", true));
    m_chkPlaylistAutoHide->setChecked(tx.getBool("Playlist", "AutoHide", false));
    m_chkRestoreLastPlaylist->setChecked(tx.getBool("Playback", "RestoreLastPlaylist", true));

    m_chkJumpKeyframe->setChecked(tx.getBool("Playback", "JumpKeyframe", true));
    m_spnShortJumpSec->setValue(tx.getInt("Playback", "ShortJumpSec", 5));
    m_spnMediumJumpSec->setValue(tx.getInt("Playback", "MediumJumpSec", 30));
    m_spnLongJumpSec->setValue(tx.getInt("Playback", "LongJumpSec", 60));
    m_spnSpeedStepPct->setValue(std::clamp(static_cast<int>(std::llround(tx.getDouble("Playback", "SpeedStep", 0.1) * 100.0)), 5, 50));
    m_chkSeekThumbnails->setChecked(tx.getBool("Seekbar", "ShowThumbnails", true));
    m_chkSeekChapters->setChecked(tx.getBool("Seekbar", "ShowChapters", true));
    m_chkSeekBookmarks->setChecked(tx.getBool("Seekbar", "ShowBookmarks", true));
    m_chkSeekTimeTooltip->setChecked(tx.getBool("Seekbar", "ShowTimeTooltip", true));

    m_cmbRepeatMode->setCurrentIndex(tx.getInt("Playback", "RepeatMode", 0));
    m_chkAutoResume->setChecked(tx.getBool("Playback", "AutoResume", true));
    m_spnMinResumeThresholdSec->setValue(tx.getInt("Playback", "MinResumeThresholdSec", 10));
    m_chkSkipEnabled->setChecked(tx.getBool("Playback", "SkipEnabled", false));
    m_spnSkipIntroSec->setValue(tx.getInt("Playback", "SkipIntroSec", 0));
    m_spnSkipOutroSec->setValue(tx.getInt("Playback", "SkipOutroSec", 0));
    m_chkSkipChapters->setChecked(tx.getBool("Playback", "SkipChapters", false));

    m_dirty = false;
}

void PlaybackPreferencesPage::saveTo(SettingsTransaction& tx) {
    tx.setBool("Playback", "RememberVideoPositions", m_chkRememberVideoPositions->isChecked());
    tx.setBool("Playback", "RememberAudioPositions", m_chkRememberAudioPositions->isChecked());
    tx.setBool("Playback", "PreventScreenSaver", m_chkPreventScreenSaver->isChecked());
    if (!tx.isKeyDirty("Playback", "FileOpenAddMode")) {
        const bool addSim = m_chkAutoAddSimilarFiles->isChecked();
        tx.setBool("Playback", "AutoAddSimilarFiles", addSim);
        tx.setInt("Playback", "FileOpenAddMode", addSim ? std::max(1, tx.getInt("Playback", "FileOpenAddMode", 1)) : 0);
    }
    tx.setBool("Playback", "HideCursorDuringPlayback", m_chkHideCursor->isChecked());
    tx.setBool("Playback", "KeepAudioSync", m_chkKeepAudioSync->isChecked());
    tx.setBool("Playback", "KeepSubSync", m_chkKeepSubSync->isChecked());
    tx.setBool("Playback", "RecursiveFolderAdd", m_chkRecursiveFolder->isChecked());
    tx.setBool("Playlist", "AutoHide", m_chkPlaylistAutoHide->isChecked());
    tx.setBool("Playback", "RestoreLastPlaylist", m_chkRestoreLastPlaylist->isChecked());

    tx.setBool("Playback", "JumpKeyframe", m_chkJumpKeyframe->isChecked());
    tx.setInt("Playback", "ShortJumpSec", m_spnShortJumpSec->value());
    tx.setInt("Playback", "MediumJumpSec", m_spnMediumJumpSec->value());
    tx.setInt("Playback", "LongJumpSec", m_spnLongJumpSec->value());
    tx.setDouble("Playback", "SpeedStep", m_spnSpeedStepPct->value() / 100.0);
    tx.setBool("Seekbar", "ShowThumbnails", m_chkSeekThumbnails->isChecked());
    tx.setBool("Seekbar", "ShowChapters", m_chkSeekChapters->isChecked());
    tx.setBool("Seekbar", "ShowBookmarks", m_chkSeekBookmarks->isChecked());
    tx.setBool("Seekbar", "ShowTimeTooltip", m_chkSeekTimeTooltip->isChecked());

    tx.setInt("Playback", "RepeatMode", m_cmbRepeatMode->currentIndex());
    tx.setBool("Playback", "AutoResume", m_chkAutoResume->isChecked());
    tx.setInt("Playback", "MinResumeThresholdSec", m_spnMinResumeThresholdSec->value());
    tx.setBool("Playback", "SkipEnabled", m_chkSkipEnabled->isChecked());
    tx.setInt("Playback", "SkipIntroSec", m_spnSkipIntroSec->value());
    tx.setInt("Playback", "SkipOutroSec", m_spnSkipOutroSec->value());
    tx.setBool("Playback", "SkipChapters", m_chkSkipChapters->isChecked());

    m_dirty = false;
}

void PlaybackPreferencesPage::resetToDefaults(SettingsTransaction& tx) {
    tx.setBool("Playback", "RememberVideoPositions", true);
    tx.setBool("Playback", "RememberAudioPositions", true);
    tx.setBool("Playback", "PreventScreenSaver", true);
    tx.setBool("Playback", "AutoAddSimilarFiles", true);
    tx.setBool("Playback", "HideCursorDuringPlayback", true);
    tx.setBool("Playback", "KeepAudioSync", false);
    tx.setBool("Playback", "KeepSubSync", false);
    tx.setBool("Playback", "RecursiveFolderAdd", true);
    tx.setBool("Playlist", "AutoHide", false);
    tx.setBool("Playback", "RestoreLastPlaylist", true);
    tx.setBool("Playback", "JumpKeyframe", true);
    tx.setInt("Playback", "ShortJumpSec", 5);
    tx.setInt("Playback", "MediumJumpSec", 30);
    tx.setInt("Playback", "LongJumpSec", 60);
    tx.setDouble("Playback", "SpeedStep", 0.1);
    tx.setBool("Seekbar", "ShowThumbnails", true);
    tx.setBool("Seekbar", "ShowChapters", true);
    tx.setBool("Seekbar", "ShowBookmarks", true);
    tx.setBool("Seekbar", "ShowTimeTooltip", true);
    tx.setInt("Playback", "RepeatMode", 0);
    tx.setBool("Playback", "AutoResume", true);
    tx.setInt("Playback", "MinResumeThresholdSec", 10);
    tx.setBool("Playback", "SkipEnabled", false);
    tx.setInt("Playback", "SkipIntroSec", 0);
    tx.setInt("Playback", "SkipOutroSec", 0);
    tx.setBool("Playback", "SkipChapters", false);

    loadFrom(tx);
    markDirty();
}

bool PlaybackPreferencesPage::isDirty() const {
    return m_dirty;
}

} // namespace Jonaki
