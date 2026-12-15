#include "ActionManager.h"
#include "../settings/SettingsManager.h"
#include <QKeyEvent>
#include <QKeySequence>
#include <algorithm>
#include <cctype>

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
        {PlayerAction::ChapterBookmarkManager, "playback.chapter_bookmark_manager", "H", "Chapters & Bookmarks..."},
        {PlayerAction::AddBookmark, "playback.add_bookmark", "Ctrl+H", "Add Quick Bookmark"},
        {PlayerAction::SceneBrowserTime, "playback.scene_browser_time", "Shift+Z", "Scene Browser (Interval)..."},
        {PlayerAction::SceneBrowserChapters, "playback.scene_browser_chapters", "Alt+Z", "Scene Browser (Chapters/Bookmarks)..."},
        {PlayerAction::AbRepeatList, "playback.ab_repeat_list", "Shift+\\", "A-B Repeat Sections & Loop Count..."},
        {PlayerAction::RepeatCurrentSubtitle, "subtitles.repeat_current", "Ctrl+\\", "Repeat Current Subtitle Cue"},
        {PlayerAction::ShiftAbLoopLeft, "playback.loop_shift_left", "Ctrl+Alt+[", "Shift A-B Loop Earlier (-1s)"},
        {PlayerAction::ShiftAbLoopRight, "playback.loop_shift_right", "Ctrl+Alt+]", "Shift A-B Loop Later (+1s)"},
        {PlayerAction::FileNavigator, "media.file_navigator", "F12", "File Navigator..."},
        {PlayerAction::SeekPreviousKeyframe, "playback.prev_keyframe", "Ctrl+Shift+Left", "Previous Keyframe"},
        {PlayerAction::SeekNextKeyframe, "playback.next_keyframe", "Ctrl+Shift+Right", "Next Keyframe"},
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
        {PlayerAction::AddSubtitle, "subtitles.add", "", "Add Subtitle (Keep Existing)..."},
        {PlayerAction::ReloadSubtitles, "subtitles.reload", "Ctrl+Alt+Y", "Reload Subtitles"},
        {PlayerAction::SubtitleBrowser, "subtitles.browser", "Alt+E", "Subtitle Browser / Sync..."},
        {PlayerAction::SubDelaySlower, "subtitles.delay_slower", "<", "Subtitle Sync Slower"},
        {PlayerAction::SubDelayFaster, "subtitles.delay_faster", ">", "Subtitle Sync Faster"},
        {PlayerAction::SubDelayReset, "subtitles.delay_reset", "/", "Subtitle Sync Reset"},
        {PlayerAction::AdjustSubtitleSync, "subtitles.adjust_sync", "", "Adjust Subtitle Sync (ms)..."},
        {PlayerAction::SubPosUp, "subtitles.pos_up", "Alt+Up", "Move Subtitles Up"},
        {PlayerAction::SubPosDown, "subtitles.pos_down", "Alt+Down", "Move Subtitles Down"},
        {PlayerAction::SubPosReset, "subtitles.pos_reset", "Alt+Home", "Reset Subtitle Position"},
        {PlayerAction::SubSpacingHInc, "subtitles.spacing_h_inc", "Alt+Num+6", "Increase Subtitle Horizontal Spacing"},
        {PlayerAction::SubSpacingHDec, "subtitles.spacing_h_dec", "Alt+Num+4", "Decrease Subtitle Horizontal Spacing"},
        {PlayerAction::SubSpacingVInc, "subtitles.spacing_v_inc", "Alt+Num+8", "Increase Subtitle Vertical Offset"},
        {PlayerAction::SubSpacingVDec, "subtitles.spacing_v_dec", "Alt+Num+2", "Decrease Subtitle Vertical Offset"},
        {PlayerAction::SubFontSizeUp, "subtitles.size_up", "Alt+PgUp", "Increase Subtitle Size"},
        {PlayerAction::SubFontSizeDown, "subtitles.size_down", "Alt+PgDown", "Decrease Subtitle Size"},
        {PlayerAction::SubBoldToggle, "subtitles.bold_toggle", "Alt+B", "Toggle Subtitle Bold"},
        {PlayerAction::CycleAspectRatio, "video.cycle_ar", "Ctrl+F6", "Cycle Aspect Ratio"},
        {PlayerAction::CycleDeinterlacing, "video.cycle_deint", "Ctrl+I", "Cycle Deinterlacing"},
        {PlayerAction::Cycle3DMode, "video.cycle_3d", "J", "Cycle 3D Stereoscopic Mode"},
        {PlayerAction::CycleExtendCrop, "video.cycle_extend_crop", "Ctrl+Q", "Cycle Extend / Crop Preset"},
        {PlayerAction::ToggleSubBottomMargin, "subtitles.bottom_margin", "Ctrl+Alt+B", "Toggle Subtitle Bottom Margin"},
        {PlayerAction::VideoStretchHorizInc, "video.stretch_h_inc", "Ctrl+Num+6", "Stretch Video Horizontally"},
        {PlayerAction::VideoStretchHorizDec, "video.stretch_h_dec", "Ctrl+Num+4", "Compress Video Horizontally"},
        {PlayerAction::VideoStretchVertInc, "video.stretch_v_inc", "Ctrl+Num+8", "Stretch Video Vertically"},
        {PlayerAction::VideoStretchVertDec, "video.stretch_v_dec", "Ctrl+Num+2", "Compress Video Vertically"},
        {PlayerAction::CycleShader, "video.cycle_shader", "S", "Cycle Pixel Shader"},
        {PlayerAction::CaptureSourceFrame, "video.capture_source", "Ctrl+E", "Save Source Frame"},
        {PlayerAction::CaptureScreenFrame, "video.capture_screen", "Ctrl+Alt+E", "Save Screen Frame"},
        {PlayerAction::CopySourceFrame, "video.copy_source", "Ctrl+C", "Copy Source Frame"},
        {PlayerAction::CopyScreenFrame, "video.copy_screen", "Ctrl+Alt+C", "Copy Screen Frame"},
        {PlayerAction::ToggleSequentialCapture, "video.seq_capture", "Ctrl+G", "Toggle Sequential Capture"},
        {PlayerAction::ToggleRecording, "video.record", "Ctrl+A", "Toggle Stream Recording"},
        {PlayerAction::LoopSetA, "playback.loop_a", "[", "A-B Repeat: Set A"},
        {PlayerAction::LoopSetB, "playback.loop_b", "]", "A-B Repeat: Set B"},
        {PlayerAction::LoopClearA, "playback.loop_clear_a", "Shift+[", "A-B Repeat: Clear A"},
        {PlayerAction::LoopClearB, "playback.loop_clear_b", "Shift+]", "A-B Repeat: Clear B"},
        {PlayerAction::LoopToggle, "playback.loop_toggle", "\\", "A-B Repeat: Toggle"},
        {PlayerAction::LoopShiftABack01s, "playback.loop_a_back", "Ctrl+[", "Move Point A (-0.1s)"},
        {PlayerAction::LoopShiftAFwd01s, "playback.loop_a_fwd", "Alt+[", "Move Point A (+0.1s)"},
        {PlayerAction::LoopShiftBBack01s, "playback.loop_b_back", "Ctrl+]", "Move Point B (-0.1s)"},
        {PlayerAction::LoopShiftBFwd01s, "playback.loop_b_fwd", "Alt+]", "Move Point B (+0.1s)"},
        {PlayerAction::RepeatMarkedSection, "playback.repeat_marked_section", "Alt+\\", "Repeat Current Marked Section"},
        {PlayerAction::ClosePlayback, "playback.close", "F4", "Close Playback"},
        {PlayerAction::ReopenLast, "media.reopen_last", "Ctrl+Y", "Reopen Current / Last Item"},
        {PlayerAction::ZoomIn, "video.zoom_in", "+", "Zoom In"},
        {PlayerAction::ZoomOut, "video.zoom_out", "-", "Zoom Out"},
        {PlayerAction::ZoomReset, "video.zoom_reset", "Ctrl+0", "Reset Zoom & Pan"},
        {PlayerAction::VideoPanUp, "video.pan_up", "Num+8", "Pan Video Up"},
        {PlayerAction::VideoPanDown, "video.pan_down", "Num+2", "Pan Video Down"},
        {PlayerAction::VideoPanLeft, "video.pan_left", "Num+4", "Pan Video Left"},
        {PlayerAction::VideoPanRight, "video.pan_right", "Num+6", "Pan Video Right"},
        {PlayerAction::VideoPanReset, "video.pan_reset", "Num+5", "Reset Video Pan"},
        {PlayerAction::VideoColorReset, "video.color_reset", "Q", "Reset Video Colors"},
        {PlayerAction::VideoBrightnessDown, "video.brightness_down", "W", "Brightness -5"},
        {PlayerAction::VideoBrightnessUp, "video.brightness_up", "E", "Brightness +5"},
        {PlayerAction::VideoContrastDown, "video.contrast_down", "R", "Contrast -5"},
        {PlayerAction::VideoContrastUp, "video.contrast_up", "T", "Contrast +5"},
        {PlayerAction::VideoSaturationDown, "video.saturation_down", "Y", "Saturation -5"},
        {PlayerAction::VideoSaturationUp, "video.saturation_up", "U", "Saturation +5"},
        {PlayerAction::VideoHueDown, "video.hue_down", "I", "Hue -5"},
        {PlayerAction::VideoHueUp, "video.hue_up", "O", "Hue +5"},
        {PlayerAction::FlipHorizontal, "video.flip_h", "Ctrl+Z", "Flip Horizontal"},
        {PlayerAction::FlipVertical, "video.flip_v", "Ctrl+P", "Flip Vertical"},
        {PlayerAction::CycleRotation, "video.cycle_rotation", "Alt+K", "Cycle Video Rotation"},
        {PlayerAction::WindowScale05x, "window.scale_05x", "1", "Window Size 0.5x"},
        {PlayerAction::WindowScale10x, "window.scale_10x", "2", "Window Size 1.0x"},
        {PlayerAction::WindowScale15x, "window.scale_15x", "3", "Window Size 1.5x"},
        {PlayerAction::WindowScale20x, "window.scale_20x", "4", "Window Size 2.0x"},
        {PlayerAction::WindowMinSize, "window.min_size", "`", "Window Size: Minimum"},
        {PlayerAction::WindowMaxSize, "window.max_size", "5", "Window Size: Maximum Fit"},
        {PlayerAction::WindowDesktopMax, "window.desktop_max", "6", "Window Size: Maximize to Screen"},
        {PlayerAction::WindowFitAspect, "window.fit_aspect", "8", "Window Size: Fit to Video AR"},
        {PlayerAction::WindowRecallCustomSize, "window.recall_custom_size", "9", "Window Size: Custom (Recall)"},
        {PlayerAction::CustomWindowSize, "window.custom_size", "0", "Custom Window Size..."},
        {PlayerAction::ToggleFullscreen, "window.fullscreen", "Return", "Toggle Fullscreen"},
        {PlayerAction::ToggleFillMode, "window.fill_mode", "Ctrl+Return", "Toggle Stretch / Fill"},
        {PlayerAction::ToggleAlwaysOnTop, "window.always_on_top", "Ctrl+T", "Always on Top"},
        {PlayerAction::ToggleDesktopMode, "window.desktop_mode", "Shift+Return", "Desktop Wallpaper Mode"},
        {PlayerAction::CompactAudioMode, "window.compact_audio", "Alt+M", "Toggle Compact Audio Mode"},
        {PlayerAction::TogglePlaylist, "window.playlist", "F8", "Toggle Playlist"},
        {PlayerAction::ToggleControlBox, "window.control_box", "F7", "Toggle Control Box"},
        {PlayerAction::OpenPreferences, "window.preferences", "F5", "Preferences..."},
        {PlayerAction::OpenMediaInfo, "window.media_info", "Ctrl+F1", "Media / System Info..."},
        {PlayerAction::ShowPlaybackInfoOsd, "window.playback_osd", "Tab", "Show Playback OSD"},
        {PlayerAction::ManageFilters, "video.manage_filters", "Ctrl+F", "Manage Active Filters..."},
        {PlayerAction::CreateThumbnailSheet, "video.thumbnail_sheet", "Alt+N", "Create Thumbnail Image..."},
        {PlayerAction::PlaybackFinishedSettings, "playback.finish_action", "Ctrl+Alt+A", "When Playback Finished / Timer..."},
        {PlayerAction::ToggleSkipIntroOutro, "playback.toggle_skip", "Shift+'", "Toggle Skip Intro/Outro"},
        {PlayerAction::SkipSetup, "playback.skip_setup", "'", "Skip Intro/Outro Settings..."},
        {PlayerAction::RecordAudioOnly, "audio.record_audio_only", "Shift+G", "Record Audio Stream..."},
        {PlayerAction::ConfigureSeqCapture, "video.configure_seq_capture", "", "Sequential Frame Capture Settings..."},
        {PlayerAction::PasteClipboard, "media.paste_clipboard", "Ctrl+V", "Open URL/File from Clipboard"},
        {PlayerAction::CycleSecondarySubtitle, "subtitles.cycle_secondary", "Alt+Shift+L", "Cycle Secondary Subtitle"},
        {PlayerAction::ShowShortInfoOsd, "window.short_info_osd", "Shift+Tab", "Show Short Playback Info OSD"},
        {PlayerAction::WindowCenter, "window.center", "Ctrl+Alt+Num+5", "Center Window on Screen"},
        {PlayerAction::WindowSizeGrow, "window.size_grow", "Ctrl+Alt++", "Increase Window Size (+10%)"},
        {PlayerAction::WindowSizeShrink, "window.size_shrink", "Ctrl+Alt+-", "Decrease Window Size (-10%)"},
        {PlayerAction::AudioFxCrystal, "audio.fx_crystal", "Shift+C", "Audio Effect: Crystal"},
        {PlayerAction::AudioFxDenoise, "audio.fx_denoise", "Shift+D", "Audio Effect: Noise Reduction"},
        {PlayerAction::AudioFxEcho, "audio.fx_echo", "Shift+R", "Audio Effect: Echo / Reverb"},
        {PlayerAction::AudioFxVoiceRemoval, "audio.fx_voice_removal", "Shift+V", "Audio Effect: Voice Removal"},
        {PlayerAction::AudioFxVoiceEmphasis, "audio.fx_voice_emphasis", "Shift+A", "Audio Effect: Voice Emphasis"},
        {PlayerAction::AudioFxSwapStereo, "audio.fx_swap_stereo", "Shift+T", "Audio Effect: Swap Stereo"},
        {PlayerAction::CycleAudioChannelMode, "audio.cycle_channel", "Alt+Shift+C", "Cycle Audio Channel Mode"},
        {PlayerAction::PreAmpUp, "audio.preamp_up", "Shift+Up", "PreAmp Gain +1 dB"},
        {PlayerAction::PreAmpDown, "audio.preamp_down", "Shift+Down", "PreAmp Gain -1 dB"},
        {PlayerAction::VideoFxSharpen, "video.fx_sharpen", "Ctrl+R", "Video Effect: Sharpen"},
        {PlayerAction::VideoFxSoften, "video.fx_soften", "Ctrl+B", "Video Effect: Soften"},
        {PlayerAction::VideoFxDeblock, "video.fx_deblock", "Ctrl+Shift+D", "Video Effect: Deblock"},
        {PlayerAction::VideoFxDenoise, "video.fx_denoise", "Ctrl+N", "Video Effect: 3D Denoise"},
        {PlayerAction::VideoFxGradualDenoise, "video.fx_gradual_denoise", "", "Video Effect: Gradual Denoise"},
        {PlayerAction::VideoFxDeband, "video.fx_deband", "", "Video Effect: Deband"},
        {PlayerAction::VideoFxMotionBlur, "video.fx_motion_blur", "", "Video Effect: Motion Blur"},
        {PlayerAction::VideoFxLevels, "video.fx_levels", "Ctrl+L", "Video Effect: Auto Levels"},
        {PlayerAction::ChapterPrevious, "playback.chapter_prev", "Ctrl+PgUp", "Previous Chapter"},
        {PlayerAction::ChapterNext, "playback.chapter_next", "Ctrl+PgDown", "Next Chapter"},
        {PlayerAction::JumpMiddlePoint, "playback.jump_middle", "Ctrl+Backspace", "Jump to Middle (50%)"},
        {PlayerAction::Jump30sBeforeEnd, "playback.jump_30s_end", "Shift+Backspace", "Jump to 30s Before End"},
        {PlayerAction::SubJumpPrevCue, "subtitles.jump_prev", "Home", "Jump to Previous Subtitle"},
        {PlayerAction::SubJumpNextCue, "subtitles.jump_next", "End", "Jump to Next Subtitle"},
        {PlayerAction::SubJumpCurrentCue, "subtitles.jump_current", "Ctrl+Home", "Jump to Current Subtitle"},
        {PlayerAction::SubPosLeft, "subtitles.pos_left", "Alt+Left", "Align Subtitle Left"},
        {PlayerAction::SubPosCenter, "subtitles.pos_center", "", "Align Subtitle Center"},
        {PlayerAction::SubPosRight, "subtitles.pos_right", "Alt+Right", "Align Subtitle Right"},
        {PlayerAction::BossKey, "window.boss_key", "", "Boss Key (Hide & Mute)"},
        {PlayerAction::AddToFavorites, "playlist.add_favorite", "Alt+Ins", "Add Current Item to Favorites"},
        {PlayerAction::AddFolderToFavorites, "playlist.add_folder_favorite", "Ctrl+Ins", "Add Current Folder to Favorites"},
        {PlayerAction::ManageFavorites, "playlist.manage_favorites", "", "Edit Favorites..."},
        {PlayerAction::ShaderPreResizeStack, "video.shader_pre_stack", "Shift+P", "Pre-Resize Shaders..."},
        {PlayerAction::ShaderPostResizeStack, "video.shader_post_stack", "Ctrl+Alt+P", "Post-Resize Shaders..."},
        {PlayerAction::ExtendCropSettings, "video.extend_crop_settings", "Ctrl+Shift+Q", "Extend / Crop Pixel Margins..."},
        {PlayerAction::ToggleVr360, "video.vr360_toggle", "", "360° VR Projection Mode"},
        {PlayerAction::AudioStretchToggle, "audio.stretch_toggle", "Shift+K", "Audio Pitch-Preserved Time Stretching"},
        {PlayerAction::VideoZoomInNumpad, "video.zoom_in_numpad", "Num+9", "Zoom In (Numpad 9)"},
        {PlayerAction::VideoZoomOutNumpad, "video.zoom_out_numpad", "Num+1", "Zoom Out (Numpad 1)"},
        {PlayerAction::WindowMaximizeToggle, "window.maximize_toggle", "7", "Maximize / Restore Window"},
        {PlayerAction::FullscreenKeepRatio, "window.fullscreen_keep_ratio", "Alt+Return", "Fullscreen (Keep Aspect Ratio)"},
        {PlayerAction::FullscreenStretch, "window.fullscreen_stretch", "Ctrl+Alt+Return", "Fullscreen (Stretch to Screen)"},
        {PlayerAction::FullscreenNextMonitor, "window.fullscreen_next_monitor", "Ctrl+Shift+Return", "Fullscreen (Next Monitor)"},
        {PlayerAction::WindowSnapTopLeft, "window.snap_tl", "Ctrl+Alt+Num+7", "Snap Window Top-Left"},
        {PlayerAction::WindowSnapTop, "window.snap_t", "Ctrl+Alt+Num+8", "Snap Window Top Edge"},
        {PlayerAction::WindowSnapTopRight, "window.snap_tr", "Ctrl+Alt+Num+9", "Snap Window Top-Right"},
        {PlayerAction::WindowSnapLeft, "window.snap_l", "Ctrl+Alt+Num+4", "Snap Window Left Edge"},
        {PlayerAction::WindowSnapRight, "window.snap_r", "Ctrl+Alt+Num+6", "Snap Window Right Edge"},
        {PlayerAction::WindowSnapBottomLeft, "window.snap_bl", "Ctrl+Alt+Num+1", "Snap Window Bottom-Left"},
        {PlayerAction::WindowSnapBottom, "window.snap_b", "Ctrl+Alt+Num+2", "Snap Window Bottom Edge"},
        {PlayerAction::WindowSnapBottomRight, "window.snap_br", "Ctrl+Alt+Num+3", "Snap Window Bottom-Right"},
        {PlayerAction::DeleteCurrentMedia, "media.delete_current", "Ctrl+Shift+Del", "Delete Current Media File"},
        {PlayerAction::CopyCurrentSubtitle, "subtitles.copy_current", "Ctrl+Shift+C", "Copy Current Subtitle"},
        {PlayerAction::SubtitleSave, "subtitles.save", "Alt+S", "Save Subtitle"},
        {PlayerAction::SubtitleSaveAs, "subtitles.save_as", "Ctrl+Alt+S", "Save Subtitle As..."},
        {PlayerAction::SubtitleSaveAsVideoName, "subtitles.save_as_video_name", "Ctrl+Shift+S", "Save Subtitle As Video Name"},
        {PlayerAction::SubtitleConvertFps, "subtitles.convert_fps", "", "Convert Subtitle FPS..."},
        {PlayerAction::CopyMediaPath, "media.copy_path", "", "Copy Current Media Path"},
        {PlayerAction::CopyMediaName, "media.copy_name", "", "Copy Current Media Name"},
        {PlayerAction::CopyMediaPathAndName, "media.copy_path_name", "", "Copy Current Media Path & Name"},
        {PlayerAction::AddToPlaybackQueue, "playlist.queue_add", "Alt+Q", "Add Current to Playback Queue"},
        {PlayerAction::ClearPlaybackQueue, "playlist.queue_clear", "Ctrl+Alt+Q", "Clear Playback Queue"},
        {PlayerAction::ShowAbout, "application.about", "F1", "About JonakiPlayer..."},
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

std::vector<std::pair<std::string, std::vector<std::string>>> ActionManager::findHotkeyConflicts() const {
    std::unordered_map<std::string, std::vector<std::string>> byKey;
    for (const auto& a : m_actions) {
        std::string hk = effectiveHotkey(a.identifier);
        if (hk.empty()) continue;
        std::string norm = hk;
        std::transform(norm.begin(), norm.end(), norm.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        byKey[norm].push_back(a.identifier);
    }
    std::vector<std::pair<std::string, std::vector<std::string>>> conflicts;
    for (auto& kv : byKey) {
        if (kv.second.size() > 1) {
            conflicts.emplace_back(kv.first, std::move(kv.second));
        }
    }
    return conflicts;
}

bool ActionManager::matchAction(const QKeyEvent* event, PlayerAction& outAction, bool customOnly) const {
    if (!event) return false;
    int key = event->key();
    if (key == Qt::Key_unknown || key == Qt::Key_Control || key == Qt::Key_Shift ||
        key == Qt::Key_Alt || key == Qt::Key_Meta) {
        return false;
    }
    // Map Enter (numpad) symmetrically to Return, and Backtab symmetrically to Tab
    if (key == Qt::Key_Enter) key = Qt::Key_Return;
    if (key == Qt::Key_Backtab) key = Qt::Key_Tab;

    const Qt::KeyboardModifiers mods = event->modifiers() &
        (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    const bool isKeypad = (event->modifiers() & Qt::KeypadModifier) != 0;

    QKeySequence pressed(key | static_cast<int>(mods));
    QKeySequence pressedNoShift(key | static_cast<int>(mods & ~Qt::ShiftModifier));

    auto isShiftedSymbol = [](int k) {
        return k == Qt::Key_Plus || k == Qt::Key_Less || k == Qt::Key_Greater ||
               k == Qt::Key_Question || k == Qt::Key_BraceLeft || k == Qt::Key_BraceRight ||
               k == Qt::Key_Underscore;
    };

    const bool effectiveCustomOnly = customOnly || SettingsManager::instance().getBool("Keyboard", "DisableDefaultHotkeys", false);
    for (const auto& a : m_actions) {
        auto it = m_customHotkeys.find(a.identifier);
        if (effectiveCustomOnly && it == m_customHotkeys.end()) continue;
        const std::string& seqStr = (it != m_customHotkeys.end()) ? it->second : a.defaultHotkey;
        if (seqStr.empty()) continue;

        const size_t numPos = seqStr.find("Num+");
        const bool expectsKeypad = (numPos != std::string::npos);
        if (expectsKeypad != isKeypad) continue;

        std::string stripped = seqStr;
        if (expectsKeypad) {
            stripped.erase(numPos, 4);
        }
        QString cleanSeq = QString::fromStdString(stripped);
        QKeySequence target = QKeySequence::fromString(cleanSeq, QKeySequence::PortableText);
        if (target.isEmpty()) continue;

        if (target == pressed) {
            outAction = a.action;
            return true;
        }
        // Handle US shifted symbols where Qt delivers ShiftModifier alongside the shifted keysym (e.g. '+' or '<')
        if ((mods & Qt::ShiftModifier) && isShiftedSymbol(key) && target == pressedNoShift) {
            outAction = a.action;
            return true;
        }
        // Map unshifted Comma/Period to '<' / '>' defaults for PotPlayer compatibility
        if (!isKeypad && mods == Qt::NoModifier &&
            ((key == Qt::Key_Comma && seqStr == "<") || (key == Qt::Key_Period && seqStr == ">"))) {
            outAction = a.action;
            return true;
        }
        // Map Shift+Comma / Shift+Period / Shift+Slash / Shift+QuoteDbl to Shift+< / Shift+> / Shift+? / Shift+'
        if (!isKeypad && (mods & Qt::ShiftModifier) &&
            ((key == Qt::Key_Comma && seqStr == "Shift+<") ||
             (key == Qt::Key_Period && seqStr == "Shift+>") ||
             (key == Qt::Key_Slash && seqStr == "Shift+?") ||
             (key == Qt::Key_QuoteDbl && seqStr == "Shift+'"))) {
            outAction = a.action;
            return true;
        }
    }
    return false;
}

} // namespace Jonaki
