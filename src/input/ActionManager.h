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
    ReloadSubtitles,
    SubtitleBrowser,
    CycleAudioTrack,
    CycleSubtitleTrack,
    ToggleSubtitles,
    SubDelaySlower,
    SubDelayFaster,
    SubDelayReset,
    AudioDelaySlower,
    AudioDelayFaster,
    AudioDelayReset,
    ToggleEqualizer,
    ToggleNormalizer,
    CycleAspectRatio,
    CycleDeinterlacing,
    CaptureSourceFrame,
    CaptureScreenFrame,
    CopySourceFrame,
    CopyScreenFrame,
    ToggleSequentialCapture,
    ToggleRecording,
    CycleShader,
    LoopSetA,
    LoopSetB,
    LoopToggle,
    AddBookmark,
    ZoomIn,
    ZoomOut,
    ZoomReset,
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

    // Matches a Qt key event against effective hotkeys (custom overrides first, or all registered).
    bool matchAction(const QKeyEvent* event, PlayerAction& outAction, bool customOnly = false) const;

private:
    ActionManager();
    std::vector<ActionDefinition> m_actions;
    std::unordered_map<std::string, std::string> m_customHotkeys;
};

} // namespace Jonaki
