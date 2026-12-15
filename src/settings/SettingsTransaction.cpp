#include "SettingsTransaction.h"
#include "../core/Logger.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>

namespace Jonaki {

std::string SettingsTransaction::makeKey(const std::string& section, const std::string& key) {
    return section + "/" + key;
}

SettingsTransaction::SettingsTransaction(SettingsManager& manager)
    : m_manager(manager) {
}

SettingValue SettingsTransaction::getValue(const std::string& section, const std::string& key, const SettingValue& defaultValue) const {
    std::string fullKey = makeKey(section, key);
    auto it = m_staged.find(fullKey);
    if (it != m_staged.end()) {
        return it->second;
    }
    return m_manager.getValue(section, key, defaultValue);
}

bool SettingsTransaction::getBool(const std::string& section, const std::string& key, bool defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<bool>(val)) {
        return std::get<bool>(val);
    } else if (std::holds_alternative<int>(val)) {
        return std::get<int>(val) != 0;
    } else if (std::holds_alternative<std::string>(val)) {
        std::string s = std::get<std::string>(val);
        return (s == "1" || s == "true" || s == "TRUE" || s == "yes");
    }
    return defaultValue;
}

int SettingsTransaction::getInt(const std::string& section, const std::string& key, int defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<int>(val)) {
        return std::get<int>(val);
    } else if (std::holds_alternative<double>(val)) {
        return static_cast<int>(std::get<double>(val));
    } else if (std::holds_alternative<bool>(val)) {
        return std::get<bool>(val) ? 1 : 0;
    } else if (std::holds_alternative<std::string>(val)) {
        try {
            return std::stoi(std::get<std::string>(val));
        } catch (...) {
            return defaultValue;
        }
    }
    return defaultValue;
}

double SettingsTransaction::getDouble(const std::string& section, const std::string& key, double defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<double>(val)) {
        return std::get<double>(val);
    } else if (std::holds_alternative<int>(val)) {
        return static_cast<double>(std::get<int>(val));
    } else if (std::holds_alternative<std::string>(val)) {
        try {
            return std::stod(std::get<std::string>(val));
        } catch (...) {
            return defaultValue;
        }
    }
    return defaultValue;
}

std::string SettingsTransaction::getString(const std::string& section, const std::string& key, const std::string& defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<std::string>(val)) {
        return std::get<std::string>(val);
    } else if (std::holds_alternative<bool>(val)) {
        return std::get<bool>(val) ? "1" : "0";
    } else if (std::holds_alternative<int>(val)) {
        return std::to_string(std::get<int>(val));
    } else if (std::holds_alternative<double>(val)) {
        std::ostringstream oss;
        oss.imbue(std::locale::classic());
        oss << std::get<double>(val);
        return oss.str();
    }
    return defaultValue;
}

void SettingsTransaction::setValue(const std::string& section, const std::string& key, SettingValue val) {
    std::string fullKey = makeKey(section, key);
    auto current = m_manager.getValue(section, key, val);
    const bool matchesMissingDefault = false;
    m_staged[fullKey] = val;
    (void)matchesMissingDefault;
    auto snap = m_manager.snapshotAll();
    const bool existsInManager = (snap.find(fullKey) != snap.end());
    if (!existsInManager || val != current) {
        m_dirtyKeys.insert(fullKey);
    } else {
        m_dirtyKeys.erase(fullKey);
    }
}

void SettingsTransaction::setBool(const std::string& section, const std::string& key, bool val) {
    setValue(section, key, val);
}

void SettingsTransaction::setInt(const std::string& section, const std::string& key, int val) {
    setValue(section, key, val);
}

void SettingsTransaction::setDouble(const std::string& section, const std::string& key, double val) {
    setValue(section, key, val);
}

void SettingsTransaction::setString(const std::string& section, const std::string& key, const std::string& val) {
    setValue(section, key, val);
}

bool SettingsTransaction::isDirty() const {
    return !m_dirtyKeys.empty();
}

bool SettingsTransaction::isKeyDirty(const std::string& section, const std::string& key) const {
    return m_dirtyKeys.find(makeKey(section, key)) != m_dirtyKeys.end();
}

size_t SettingsTransaction::dirtyCount() const {
    return m_dirtyKeys.size();
}

void SettingsTransaction::commit() {
    for (const auto& keyStr : m_dirtyKeys) {
        auto it = m_staged.find(keyStr);
        if (it != m_staged.end()) {
            size_t slashPos = keyStr.find('/');
            if (slashPos != std::string::npos) {
                std::string section = keyStr.substr(0, slashPos);
                std::string key = keyStr.substr(slashPos + 1);
                m_manager.setValue(section, key, it->second);
            }
        }
    }
    m_dirtyKeys.clear();
}

void SettingsTransaction::discard() {
    m_staged.clear();
    m_dirtyKeys.clear();
}

void SettingsTransaction::resetToDefaults() {
    // Populate staged with standard defaults
    setValue("General", "SnapToEdge", true);
    setValue("General", "ShowTooltips", true);
    setValue("General", "StoreIniFile", true);
    setValue("General", "PauseOnFocusLost", false);
    setValue("General", "PauseOnMinimize", true);
    setValue("General", "AutoRotate", true);
    setValue("General", "MultipleInstances", false);
    setValue("General", "TrayBehavior", 0);
    setValue("General", "Theme", std::string("default_dark"));

    setValue("Startup", "WindowSize", std::string("723x399 (PotPlayer Baseline)"));
    setValue("Startup", "RestorePosition", true);
    setValue("Startup", "DefaultVolume", 100);

    setValue("OSD", "ShowFilename", true);
    setValue("OSD", "ShowPlaybackTime", true);
    setValue("OSD", "ShowCodecInfo", false);
    setValue("OSD", "DurationMs", 1500);
    setValue("OSD", "HideDelayMs", 2500);
    setValue("OSD", "FontName", std::string("Segoe UI"));
    setValue("OSD", "FontSize", 20);

    setValue("Logo", "Type", std::string("Jonaki Default"));
    setValue("Logo", "ShowOnLoad", true);
    setValue("Logo", "RandomOnLoad", false);
    setValue("Logo", "CustomImagePath", std::string(""));
    setValue("Logo", "CustomBgColor", std::string(""));

    setValue("Mouse", "LeftSingleClick", std::string("Play/Pause"));
    setValue("Mouse", "LeftDoubleClick", std::string("Fullscreen"));
    setValue("Mouse", "MiddleClick", std::string("Fullscreen"));
    setValue("Mouse", "WheelAction", std::string("Volume"));
    setValue("Mouse", "PreventOutsideDrag", false);

    setValue("Keyboard", "GlobalMediaKeys", true);

    setValue("Playlist", "AutoHide", false);
    setValue("Playback", "RestoreLastPlaylist", true);

    setValue("Playback", "Volume", 100);
    setValue("Playback", "Mute", false);
    setValue("Playback", "Speed", 1.0);
    setValue("Playback", "SpeedStep", 0.1);
    setValue("Playback", "AutoResume", true);
    setValue("Playback", "RepeatMode", 0);
    setValue("Playback", "FinishAction", 0);
    setValue("Playback", "RememberVideoPositions", true);
    setValue("Playback", "RememberAudioPositions", true);
    setValue("Playback", "KeepAudioSync", false);
    setValue("Playback", "KeepSubSync", false);
    setValue("Playback", "RecursiveFolderAdd", true);
    setValue("Playback", "PreventScreenSaver", true);
    setValue("Playback", "AutoAddSimilarFiles", true);
    setValue("Playback", "HideCursorDuringPlayback", true);
    setValue("Playback", "JumpKeyframe", true);
    setValue("Playback", "ShortJumpSec", 5);
    setValue("Playback", "MediumJumpSec", 30);
    setValue("Playback", "LongJumpSec", 60);
    setValue("Playback", "MinResumeThresholdSec", 10);

    setValue("Seekbar", "ShowChapters", true);
    setValue("Seekbar", "ShowBookmarks", true);
    setValue("Seekbar", "ShowTimeTooltip", true);

    setValue("Video", "AspectRatio", std::string("Default"));
    setValue("Video", "Deinterlace", false);
    setValue("Video", "DeinterlaceMode", std::string("off"));
    setValue("Video", "DeinterlaceMethod", std::string("Auto (Default)"));
    setValue("Video", "HwDec", std::string("auto-safe"));
    setValue("Video", "ColorRange", std::string("Auto"));
    setValue("Video", "OutputColorSpace", std::string("Auto"));
    setValue("Video", "Scaler", std::string("Auto (Spline36)"));
    setValue("Video", "Brightness", 0);
    setValue("Video", "Contrast", 0);
    setValue("Video", "Saturation", 66);
    setValue("Video", "Hue", 0);
    setValue("Video", "ResizeMethod", std::string("Original"));
    setValue("Video", "ExtendCropPreset", std::string("Off"));
    setValue("Video", "CropTop", 0);
    setValue("Video", "CropBottom", 0);
    setValue("Video", "CropLeft", 0);
    setValue("Video", "CropRight", 0);
    setValue("Video", "CropExtendMode", false);
    setValue("Video", "CorrectAspectOnCapture", true);
    setValue("Video", "ToneMapping", std::string("auto"));
    setValue("Video", "TargetPeak", 0);
    setValue("Video", "IccProfileAuto", false);
    setValue("Video", "PreResizeShaders", std::string(""));
    setValue("Video", "PostResizeShaders", std::string(""));

    setValue("Audio", "Normalization", false);
    setValue("Audio", "NormMethod", std::string("dynaudnorm"));
    setValue("Audio", "NormTargetPeak", 0.95);
    setValue("Audio", "NormMaxGain", 10);
    setValue("Audio", "EqualizerEnabled", false);
    setValue("Audio", "EqualizerBands", std::string("0;0;0;0;0;0;0;0;0;0"));
    setValue("Audio", "AudioDelay", 0.0);
    setValue("Audio", "OutputDevice", std::string("auto"));
    setValue("Audio", "SpeakerChannels", std::string("Stereo (2.0 channels)"));
    setValue("Audio", "ExpandStereo", false);
    setValue("Audio", "PassThrough", false);
    setValue("Audio", "PitchCorrection", true);

    setValue("Subtitles", "ShowSubtitles", true);
    setValue("Subtitles", "FontSize", 24);
    setValue("Subtitles", "FontName", std::string("sans-serif"));
    setValue("Subtitles", "FontColor", std::string("#FFFFFFFF"));
    setValue("Subtitles", "BorderSize", 2);
    setValue("Subtitles", "Bold", false);
    setValue("Subtitles", "Italic", false);
    setValue("Subtitles", "OpaqueBox", false);
    setValue("Subtitles", "ShadowOffset", 1);
    setValue("Subtitles", "RenderInMargins", true);
    setValue("Subtitles", "LanguagePriority", std::string("eng, ben"));
    setValue("Subtitles", "AutoLoadSameName", true);
    setValue("Subtitles", "SearchSubfolders", true);
    setValue("Subtitles", "DelayStep", 0.5);
    setValue("Subtitles", "VerticalMargin", 90);
    setValue("Subtitles", "SecondaryPos", 5);
    setValue("Subtitles", "Codepage", std::string("auto"));
    setValue("Subtitles", "AssOverride", std::string("no"));

    setValue("Network", "StoreEnteredUrlsOnly", true);

    setValue("Filter", "Demuxer", std::string("Auto (Built-in libmpv / FFmpeg)"));
    setValue("Filter", "NetworkCacheKb", 8192);
#if defined(_WIN32)
    setValue("Filter", "VideoDecoderPriority", std::string("Hardware DXVA/D3D11 First (Auto Fallback)"));
#else
    setValue("Filter", "VideoDecoderPriority", std::string("Hardware VA-API/NVDEC First (Auto Fallback)"));
#endif
    setValue("Filter", "MultiThreadDecoding", true);
    setValue("Filter", "AudioDecoderEngine", std::string("Built-in FFmpeg (Auto)"));

    setValue("Capture", "Format", std::string("png"));
    setValue("Capture", "Quality", 92);
    setValue("Capture", "FilenameTemplate", std::string("%title%_%date%_%time%"));
    setValue("Skin", "TouchMode", false);
}

bool SettingsTransaction::exportToFile(const std::string& filePath) const {
    const std::filesystem::path u8p(std::u8string_view(reinterpret_cast<const char8_t*>(filePath.data()), filePath.size()));
    std::ofstream file(u8p);
    if (!file.is_open()) {
        Logger::error("Failed to open file for settings export: " + filePath);
        return false;
    }

    auto merged = m_manager.snapshotAll();
    for (const auto& [k, v] : m_staged) {
        merged[k] = v;
    }

    std::map<std::string, std::map<std::string, SettingValue>> sections;
    for (const auto& [keyStr, val] : merged) {
        size_t slash = keyStr.find('/');
        if (slash == std::string::npos) continue;
        std::string sec = keyStr.substr(0, slash);
        std::string key = keyStr.substr(slash + 1);
        sections[sec][key] = val;
    }

    file << "; JonakiPlayer Configuration Export\n";
    file << "; Generated by SettingsTransaction\n\n";

    for (const auto& [sec, keys] : sections) {
        file << "[" << sec << "]\n";
        for (const auto& [key, val] : keys) {
            file << key << "=";
            if (std::holds_alternative<bool>(val)) {
                file << (std::get<bool>(val) ? "1" : "0");
            } else if (std::holds_alternative<int>(val)) {
                file << std::get<int>(val);
            } else if (std::holds_alternative<double>(val)) {
                file << std::get<double>(val);
            } else if (std::holds_alternative<std::string>(val)) {
                file << std::get<std::string>(val);
            }
            file << "\n";
        }
        file << "\n";
    }

    return true;
}

} // namespace Jonaki
