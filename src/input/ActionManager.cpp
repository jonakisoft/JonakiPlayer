#include "ActionManager.h"
#include "../settings/SettingsManager.h"
#include <QKeyEvent>
#include <QKeySequence>
#include <algorithm>

namespace Jonaki {

ActionManager& ActionManager::instance() {
    static ActionManager s_instance;
    return s_instance;
}

ActionManager::ActionManager() {
    m_actions = {
        {PlayerAction::Play, "playback.play", "", "Play"},
        {PlayerAction::Pause, "playback.pause", "", "Pause"},
        {PlayerAction::TogglePlayPause, "playback.toggle_play_pause", "Space", "Play / Pause"},
        {PlayerAction::Stop, "playback.stop", "Ctrl+Space", "Stop"},
        {PlayerAction::JumpToBeginning, "playback.jump_start", "Backspace", "Jump to Beginning"},
        {PlayerAction::JumpToTime, "playback.jump_time", "G", "Jump to Time..."},
        {PlayerAction::SeekForwardSmall, "playback.seek_forward_5s", "Right", "Seek Forward (Short)"},
        {PlayerAction::SeekBackwardSmall, "playback.seek_backward_5s", "Left", "Seek Backward (Short)"},
        {PlayerAction::SeekForwardMedium, "playback.seek_forward_30s", "Ctrl+Right", "Seek Forward (Medium)"},
        {PlayerAction::SeekBackwardMedium, "playback.seek_backward_30s", "Ctrl+Left", "Seek Backward (Medium)"},
        {PlayerAction::SeekForwardLarge, "playback.seek_forward_60s", "Shift+Right", "Seek Forward (Long)"},
        {PlayerAction::SeekBackwardLarge, "playback.seek_backward_60s", "Shift+Left", "Seek Backward (Long)"},
        {PlayerAction::StepFrameForward, "playback.step_forward", "F", "Next Frame"},
        {PlayerAction::StepFrameBackward, "playback.step_backward", "D", "Previous Frame"},
        {PlayerAction::SpeedUp, "playback.speed_up", "C", "Speed Up (+0.1x)"},
        {PlayerAction::SpeedDown, "playback.speed_down", "X", "Slow Down (-0.1x)"},
        {PlayerAction::SpeedReset, "playback.speed_reset", "Z", "Reset Speed (1.0x)"},
        {PlayerAction::NextTrack, "playlist.next", "PgDown", "Next Playlist Item"},
        {PlayerAction::PreviousTrack, "playlist.prev", "PgUp", "Previous Playlist Item"},
        {PlayerAction::AddBookmark, "playback.add_bookmark", "H", "Add Bookmark"},
        {PlayerAction::VolumeUp, "audio.volume_up", "Up", "Volume Up"},
        {PlayerAction::VolumeDown, "audio.volume_down", "Down", "Volume Down"},
        {PlayerAction::ToggleMute, "audio.mute", "M", "Mute Audio"},
        {PlayerAction::CycleAudioTrack, "audio.cycle_track", "Alt+A", "Cycle Audio Track"},
        {PlayerAction::ToggleEqualizer, "audio.equalizer", "Shift+E", "Toggle Equalizer"},
        {PlayerAction::ToggleNormalizer, "audio.normalizer", "Shift+N", "Toggle Normalizer"},
        {PlayerAction::AudioDelaySlower, "audio.delay_slower", "Shift+<", "Audio Sync -0.05s"},
        {PlayerAction::AudioDelayFaster, "audio.delay_faster", "Shift+>", "Audio Sync +0.05s"},
        {PlayerAction::AudioDelayReset, "audio.delay_reset", "Shift+?", "Audio Sync Reset"},
        {PlayerAction::CycleSubtitleTrack, "subtitles.cycle_track", "Alt+L", "Cycle Subtitle Track"},
        {PlayerAction::ToggleSubtitles, "subtitles.toggle", "Alt+H", "Show / Hide Subtitles"},
        {PlayerAction::LoadSubtitle, "subtitles.load", "Alt+O", "Load Subtitle..."},
        {PlayerAction::ReloadSubtitles, "subtitles.reload", "Ctrl+Alt+Y", "Reload Subtitles"},
        {PlayerAction::SubtitleBrowser, "subtitles.browser", "Alt+E", "Subtitle Browser / Sync..."},
        {PlayerAction::SubDelaySlower, "subtitles.delay_slower", "<", "Subtitle Sync Slower"},
        {PlayerAction::SubDelayFaster, "subtitles.delay_faster", ">", "Subtitle Sync Faster"},
        {PlayerAction::SubDelayReset, "subtitles.delay_reset", "/", "Subtitle Sync Reset"},
        {PlayerAction::CycleAspectRatio, "video.cycle_ar", "Ctrl+F6", "Cycle Aspect Ratio"},
        {PlayerAction::CycleDeinterlacing, "video.cycle_deint", "Ctrl+I", "Cycle Deinterlacing"},
        {PlayerAction::CycleShader, "video.cycle_shader", "S", "Cycle Pixel Shader"},
        {PlayerAction::CaptureSourceFrame, "video.capture_source", "Ctrl+E", "Save Source Frame"},
        {PlayerAction::CaptureScreenFrame, "video.capture_screen", "Ctrl+Alt+E", "Save Screen Frame"},
        {PlayerAction::CopySourceFrame, "video.copy_source", "Ctrl+C", "Copy Source Frame"},
        {PlayerAction::CopyScreenFrame, "video.copy_screen", "Ctrl+Alt+C", "Copy Screen Frame"},
        {PlayerAction::ToggleSequentialCapture, "video.seq_capture", "Ctrl+G", "Toggle Sequential Capture"},
        {PlayerAction::ToggleRecording, "video.record", "Ctrl+A", "Toggle Stream Recording"},
        {PlayerAction::LoopSetA, "playback.loop_a", "[", "A-B Repeat: Set A"},
        {PlayerAction::LoopSetB, "playback.loop_b", "]", "A-B Repeat: Set B"},
        {PlayerAction::LoopToggle, "playback.loop_toggle", "\\", "A-B Repeat: Toggle"},
        {PlayerAction::ZoomIn, "video.zoom_in", "+", "Zoom In"},
        {PlayerAction::ZoomOut, "video.zoom_out", "-", "Zoom Out"},
        {PlayerAction::ZoomReset, "video.zoom_reset", "Ctrl+0", "Reset Zoom & Pan"},
        {PlayerAction::ToggleFullscreen, "window.fullscreen", "Return", "Toggle Fullscreen"},
        {PlayerAction::ToggleFillMode, "window.fill_mode", "Ctrl+Return", "Toggle Stretch / Fill"},
        {PlayerAction::ToggleAlwaysOnTop, "window.always_on_top", "Ctrl+T", "Always on Top"},
        {PlayerAction::ToggleDesktopMode, "window.desktop_mode", "Shift+Return", "Desktop Wallpaper Mode"},
        {PlayerAction::TogglePlaylist, "window.playlist", "F8", "Toggle Playlist"},
        {PlayerAction::ToggleControlBox, "window.control_box", "F7", "Toggle Control Box"},
        {PlayerAction::OpenPreferences, "window.preferences", "F5", "Preferences..."},
        {PlayerAction::OpenMediaInfo, "window.media_info", "Ctrl+F1", "Media / System Info..."},
        {PlayerAction::ShowPlaybackInfoOsd, "window.playback_osd", "Tab", "Show Playback OSD"},
        {PlayerAction::OpenFile, "media.open_file", "Ctrl+O", "Open File..."},
        {PlayerAction::OpenFolder, "media.open_folder", "F2", "Open Folder..."},
        {PlayerAction::OpenUrl, "media.open_url", "Ctrl+U", "Open URL..."},
        {PlayerAction::ExitApplication, "application.exit", "Alt+F4", "Exit"}
    };
}

const std::vector<ActionDefinition>& ActionManager::getAllActions() const {
    return m_actions;
}

const ActionDefinition* ActionManager::getAction(PlayerAction action) const {
    for (const auto& a : m_actions) {
        if (a.action == action) return &a;
    }
    return nullptr;
}

const ActionDefinition* ActionManager::findByIdentifier(const std::string& id) const {
    for (const auto& a : m_actions) {
        if (a.identifier == id) return &a;
    }
    return nullptr;
}

std::string ActionManager::effectiveHotkey(const std::string& id) const {
    auto it = m_customHotkeys.find(id);
    if (it != m_customHotkeys.end()) {
        return it->second;
    }
    if (const auto* def = findByIdentifier(id)) {
        return def->defaultHotkey;
    }
    return "";
}

std::string ActionManager::effectiveHotkey(PlayerAction action) const {
    if (const auto* def = getAction(action)) {
        return effectiveHotkey(def->identifier);
    }
    return "";
}

void ActionManager::setCustomHotkey(const std::string& id, const std::string& keySeq) {
    if (const auto* def = findByIdentifier(id)) {
        if (keySeq == def->defaultHotkey) {
            m_customHotkeys.erase(id);
        } else {
            m_customHotkeys[id] = keySeq;
        }
    }
}

void ActionManager::resetAllHotkeys() {
    m_customHotkeys.clear();
    for (const auto& a : m_actions) {
        SettingsManager::instance().setString("Hotkeys", a.identifier, a.defaultHotkey);
    }
}

void ActionManager::loadFromSettings() {
    m_customHotkeys.clear();
    auto& sm = SettingsManager::instance();
    for (const auto& a : m_actions) {
        std::string saved = sm.getString("Hotkeys", a.identifier, a.defaultHotkey);
        if (saved != a.defaultHotkey) {
            m_customHotkeys[a.identifier] = saved;
        }
    }
}

void ActionManager::saveToSettings() const {
    auto& sm = SettingsManager::instance();
    for (const auto& a : m_actions) {
        sm.setString("Hotkeys", a.identifier, effectiveHotkey(a.identifier));
    }
}

bool ActionManager::matchAction(const QKeyEvent* event, PlayerAction& outAction, bool customOnly) const {
    if (!event) return false;
    int key = event->key();
    if (key == Qt::Key_unknown || key == Qt::Key_Control || key == Qt::Key_Shift ||
        key == Qt::Key_Alt || key == Qt::Key_Meta) {
        return false;
    }
    Qt::KeyboardModifiers mods = event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    QKeySequence pressed(key | static_cast<int>(mods));

    for (const auto& a : m_actions) {
        auto it = m_customHotkeys.find(a.identifier);
        if (customOnly && it == m_customHotkeys.end()) continue;
        const std::string& seqStr = (it != m_customHotkeys.end()) ? it->second : a.defaultHotkey;
        if (seqStr.empty()) continue;
        QKeySequence target = QKeySequence::fromString(QString::fromStdString(seqStr), QKeySequence::PortableText);
        if (!target.isEmpty() && target == pressed) {
            outAction = a.action;
            return true;
        }
    }
    return false;
}

} // namespace Jonaki
