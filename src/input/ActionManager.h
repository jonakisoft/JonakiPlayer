#pragma once

#include <string>
#include <vector>
#include <unordered_map>

class QKeyEvent;

namespace Jonaki {

/**
 * @brief Independent Command IDs decoupled from proprietary internals.
 */
enum class PlayerAction {
    Play,
    Pause,
    TogglePlayPause,
    Stop,
    JumpToBeginning,
    JumpToTime,
    SeekForwardSmall,   // 5s
    SeekBackwardSmall,  // 5s
    SeekForwardMedium,  // 30s
    SeekBackwardMedium, // 30s
    SeekForwardLarge,   // 60s
    SeekBackwardLarge,  // 60s
    StepFrameForward,
    StepFrameBackward,
    VolumeUp,
    VolumeDown,
    ToggleMute,
    SpeedUp,
    SpeedDown,
    SpeedReset,
    NextTrack,
    PreviousTrack,
    ToggleFullscreen,
    ToggleFillMode,
    ToggleAlwaysOnTop,
    ToggleDesktopMode,
    TogglePlaylist,
    ToggleControlBox,
    OpenPreferences,
    OpenMediaInfo,
    ShowPlaybackInfoOsd,
    OpenFile,
    OpenFolder,
    OpenUrl,
    LoadSubtitle,
    AddSubtitle,
    ReloadSubtitles,
    SubtitleBrowser,
    CycleAudioTrack,
    CycleSubtitleTrack,
    ToggleSubtitles,
    SubDelaySlower,
    SubDelayFaster,
    SubDelayReset,
    AdjustSubtitleSync,
    SubPosUp,
    SubPosDown,
    SubPosReset,
    SubSpacingHInc,
    SubSpacingHDec,
    SubSpacingVInc,
    SubSpacingVDec,
    SubFontSizeUp,
    SubFontSizeDown,
    SubBoldToggle,
    AudioDelaySlower,
    AudioDelayFaster,
    AudioDelayReset,
    ToggleEqualizer,
    ToggleNormalizer,
    CycleAspectRatio,
    CycleDeinterlacing,
    Cycle3DMode,
    CycleExtendCrop,
    ToggleSubBottomMargin,
    VideoStretchHorizInc,
    VideoStretchHorizDec,
    VideoStretchVertInc,
    VideoStretchVertDec,
    CaptureSourceFrame,
    CaptureScreenFrame,
    CopySourceFrame,
    CopyScreenFrame,
    ToggleSequentialCapture,
    ToggleRecording,
    CycleShader,
    LoopSetA,
    LoopSetB,
    LoopClearA,
    LoopClearB,
    LoopToggle,
    LoopShiftABack01s,
    LoopShiftAFwd01s,
    LoopShiftBBack01s,
    LoopShiftBFwd01s,
    RepeatMarkedSection,
    AddBookmark,
    ZoomIn,
    ZoomOut,
    ZoomReset,
    VideoPanUp,
    VideoPanDown,
    VideoPanLeft,
    VideoPanRight,
    VideoPanReset,
    VideoColorReset,
    VideoBrightnessDown,
    VideoBrightnessUp,
    VideoContrastDown,
    VideoContrastUp,
    VideoSaturationDown,
    VideoSaturationUp,
    VideoHueDown,
    VideoHueUp,
    FlipHorizontal,
    FlipVertical,
    CycleRotation,
    WindowScale05x,
    WindowScale10x,
    WindowScale15x,
    WindowScale20x,
    WindowMinSize,
    WindowMaxSize,
    WindowDesktopMax,
    WindowFitAspect,
    WindowRecallCustomSize,
    CustomWindowSize,
    ClosePlayback,
    ReopenLast,
    ShowAbout,
    CopyCurrentSubtitle,
    SubtitleSave,
    SubtitleSaveAs,
    SubtitleSaveAsVideoName,
    SubtitleConvertFps,
    CopyMediaPath,
    CopyMediaName,
    CopyMediaPathAndName,
    AddToPlaybackQueue,
    ClearPlaybackQueue,
    ManageFilters,
    CompactAudioMode,
    CreateThumbnailSheet,
    PlaybackFinishedSettings,
    ToggleSkipIntroOutro,
    SkipSetup,
    RecordAudioOnly,
    ConfigureSeqCapture,
    PasteClipboard,
    CycleSecondarySubtitle,
    ShowShortInfoOsd,
    WindowCenter,
    WindowSizeGrow,
    WindowSizeShrink,
    AudioFxCrystal,
    AudioFxDenoise,
    AudioFxEcho,
    AudioFxVoiceRemoval,
    AudioFxVoiceEmphasis,
    AudioFxSwapStereo,
    CycleAudioChannelMode,
    PreAmpUp,
    PreAmpDown,
    VideoFxSharpen,
    VideoFxSoften,
    VideoFxDeblock,
    VideoFxDenoise,
    VideoFxGradualDenoise,
    VideoFxDeband,
    VideoFxMotionBlur,
    VideoFxLevels,
    ChapterPrevious,
    ChapterNext,
    JumpMiddlePoint,
    Jump30sBeforeEnd,
    SubJumpPrevCue,
    SubJumpNextCue,
    SubJumpCurrentCue,
    SubPosLeft,
    SubPosCenter,
    SubPosRight,
    BossKey,
    AddToFavorites,
    AddFolderToFavorites,
    ManageFavorites,
    ChapterBookmarkManager,
    SceneBrowserTime,
    SceneBrowserChapters,
    AbRepeatList,
    RepeatCurrentSubtitle,
    ShiftAbLoopLeft,
    ShiftAbLoopRight,
    ShaderPreResizeStack,
    ShaderPostResizeStack,
    ExtendCropSettings,
    FileNavigator,
    ToggleVr360,
    AudioStretchToggle,
    SeekPreviousKeyframe,
    SeekNextKeyframe,
    VideoZoomInNumpad,
    VideoZoomOutNumpad,
    WindowMaximizeToggle,
    FullscreenKeepRatio,
    FullscreenStretch,
    FullscreenNextMonitor,
    WindowSnapTopLeft,
    WindowSnapTop,
    WindowSnapTopRight,
    WindowSnapLeft,
    WindowSnapRight,
    WindowSnapBottomLeft,
    WindowSnapBottom,
    WindowSnapBottomRight,
    DeleteCurrentMedia,
    ExitApplication
};

struct ActionDefinition {
    PlayerAction action;
    std::string identifier;
    std::string defaultHotkey;
    std::string displayName;
};

class ActionManager {
public:
    static ActionManager& instance();

    const std::vector<ActionDefinition>& getAllActions() const;
    const ActionDefinition* getAction(PlayerAction action) const;
    const ActionDefinition* findByIdentifier(const std::string& id) const;

    std::string effectiveHotkey(const std::string& id) const;
    std::string effectiveHotkey(PlayerAction action) const;
    void setCustomHotkey(const std::string& id, const std::string& keySeq);
    void resetAllHotkeys();

    void loadFromSettings();
    void saveToSettings() const;

    // Returns duplicate effective hotkey conflicts as pairs of (hotkey, list of action identifiers).
    std::vector<std::pair<std::string, std::vector<std::string>>> findHotkeyConflicts() const;

    // Matches a Qt key event against effective hotkeys (custom overrides first, or all registered).
    bool matchAction(const QKeyEvent* event, PlayerAction& outAction, bool customOnly = false) const;

private:
    ActionManager();
    std::vector<ActionDefinition> m_actions;
    std::unordered_map<std::string, std::string> m_customHotkeys;
};

} // namespace Jonaki
