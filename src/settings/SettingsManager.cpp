#include "SettingsManager.h"
#include "../core/Logger.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <vector>

namespace Jonaki {

SettingsManager& SettingsManager::instance() {
    static SettingsManager s_instance;
    return s_instance;
}

SettingsManager::SettingsManager() {
    resetToDefaults();
}

std::string SettingsManager::makeKey(const std::string& section, const std::string& key) {
    return section + "/" + key;
}

void SettingsManager::resetToDefaults() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_settings.clear();

    // Default PotPlayer-like values
    m_settings[makeKey("General", "SnapToEdge")] = true;
    m_settings[makeKey("General", "ShowTooltips")] = true;
    m_settings[makeKey("General", "StoreIniFile")] = true;
    m_settings[makeKey("General", "PauseOnFocusLost")] = false;
    m_settings[makeKey("General", "PauseOnMinimize")] = true;
    m_settings[makeKey("General", "AutoRotate")] = true;
    m_settings[makeKey("General", "MultipleInstances")] = false;
    m_settings[makeKey("General", "TrayBehavior")] = 0;
    m_settings[makeKey("General", "Theme")] = std::string("default_dark");

    m_settings[makeKey("Window", "Width")] = 960;
    m_settings[makeKey("Window", "Height")] = 540;
    m_settings[makeKey("Window", "CustomWidth")] = 960;
    m_settings[makeKey("Window", "CustomHeight")] = 540;
    m_settings[makeKey("Window", "LastWindowState")] = 0;
    m_settings[makeKey("Window", "OnTop")] = 0; // 0=Never, 1=Always, 2=While Playing
    m_settings[makeKey("Window", "Opacity")] = 100;

    m_settings[makeKey("Startup", "WindowSize")] = std::string("723x399 (PotPlayer Baseline)");
    m_settings[makeKey("Startup", "RestorePosition")] = true;
    m_settings[makeKey("Startup", "RestoreWindowState")] = false;
    m_settings[makeKey("Startup", "PlayLastPlayed")] = false;
    m_settings[makeKey("Startup", "DefaultVolume")] = 100;

    m_settings[makeKey("OSD", "ShowFilename")] = true;
    m_settings[makeKey("OSD", "ShowPlaybackTime")] = true;
    m_settings[makeKey("OSD", "ShowCodecInfo")] = false;
    m_settings[makeKey("OSD", "DurationMs")] = 1500;
    m_settings[makeKey("OSD", "HideDelayMs")] = 2500;
    m_settings[makeKey("OSD", "FontName")] = std::string("Segoe UI");
    m_settings[makeKey("OSD", "FontSize")] = 20;

    m_settings[makeKey("Logo", "Type")] = std::string("Jonaki Default");
    m_settings[makeKey("Logo", "ShowOnLoad")] = true;
    m_settings[makeKey("Logo", "RandomOnLoad")] = false;
    m_settings[makeKey("Logo", "CustomImagePath")] = std::string("");
    m_settings[makeKey("Logo", "CustomBgColor")] = std::string("");

    m_settings[makeKey("Mouse", "LeftSingleClick")] = std::string("Play/Pause");
    m_settings[makeKey("Mouse", "LeftDoubleClick")] = std::string("Fullscreen");
    m_settings[makeKey("Mouse", "MiddleClick")] = std::string("Fullscreen");
    m_settings[makeKey("Mouse", "WheelAction")] = std::string("Volume");
    m_settings[makeKey("Mouse", "PreventOutsideDrag")] = false;

    m_settings[makeKey("Keyboard", "GlobalMediaKeys")] = true;
    m_settings[makeKey("Keyboard", "DisableDefaultHotkeys")] = false;

    m_settings[makeKey("Playlist", "AutoHide")] = false;
    m_settings[makeKey("Playback", "RestoreLastPlaylist")] = true;

    m_settings[makeKey("Playback", "Volume")] = 100;
    m_settings[makeKey("Playback", "Mute")] = false;
    m_settings[makeKey("Playback", "Speed")] = 1.0;
    m_settings[makeKey("Playback", "SpeedStep")] = 0.1;
    m_settings[makeKey("Playback", "AutoResume")] = true;
    m_settings[makeKey("Playback", "RememberVideoPositions")] = true;
    m_settings[makeKey("Playback", "RememberAudioPositions")] = true;
    m_settings[makeKey("Playback", "KeepAudioSync")] = false;
    m_settings[makeKey("Playback", "KeepSubSync")] = false;
    m_settings[makeKey("Playback", "RecursiveFolderAdd")] = true;
    m_settings[makeKey("Playback", "AutoAddSimilarFiles")] = true;
    m_settings[makeKey("Playback", "FileOpenAddMode")] = 1; // 0=SelectedOnly, 1=SimilarFiles, 2=AllMediaFiles
    m_settings[makeKey("Playback", "PreventScreenSaver")] = true;
    m_settings[makeKey("Playback", "JumpKeyframe")] = true;
    m_settings[makeKey("Playback", "ShortJumpSec")] = 5;
    m_settings[makeKey("Playback", "MediumJumpSec")] = 30;
    m_settings[makeKey("Playback", "LongJumpSec")] = 60;
    m_settings[makeKey("Playback", "MinResumeThresholdSec")] = 10;
    m_settings[makeKey("Playback", "HideCursorDuringPlayback")] = true;
    m_settings[makeKey("Playback", "RepeatMode")] = 0; // 0=None, 1=Repeat One, 2=Repeat All, 3=Shuffle
    m_settings[makeKey("Playback", "FinishAction")] = 0;

    m_settings[makeKey("Seekbar", "ShowChapters")] = true;
    m_settings[makeKey("Seekbar", "ShowBookmarks")] = true;
    m_settings[makeKey("Seekbar", "ShowTimeTooltip")] = true;

    m_settings[makeKey("Video", "AspectRatio")] = std::string("Default");
    m_settings[makeKey("Video", "DeinterlaceMode")] = std::string("off");
    m_settings[makeKey("Video", "DeinterlaceMethod")] = std::string("Auto (Default)");
    m_settings[makeKey("Video", "HwDec")] = std::string("auto-safe");
    m_settings[makeKey("Video", "ColorRange")] = std::string("Auto");
    m_settings[makeKey("Video", "OutputColorSpace")] = std::string("Auto");
    m_settings[makeKey("Video", "Scaler")] = std::string("Auto (Spline36)");
    m_settings[makeKey("Video", "Brightness")] = 0;
    m_settings[makeKey("Video", "Contrast")] = 0;
    m_settings[makeKey("Video", "Saturation")] = 66;
    m_settings[makeKey("Video", "Hue")] = 0;
    m_settings[makeKey("Video", "ResizeMethod")] = std::string("Original");
    m_settings[makeKey("Video", "ExtendCropPreset")] = std::string("Off");
    m_settings[makeKey("Video", "CropTop")] = 0;
    m_settings[makeKey("Video", "CropBottom")] = 0;
    m_settings[makeKey("Video", "CropLeft")] = 0;
    m_settings[makeKey("Video", "CropRight")] = 0;
    m_settings[makeKey("Video", "CropExtendMode")] = false;
    m_settings[makeKey("Video", "CorrectAspectOnCapture")] = true;
    m_settings[makeKey("Video", "ToneMapping")] = std::string("auto");
    m_settings[makeKey("Video", "TargetPeak")] = 0;
    m_settings[makeKey("Video", "IccProfileAuto")] = false;
    m_settings[makeKey("Video", "Swap3DLeftRight")] = false;
    m_settings[makeKey("Video", "AutoDetect3D")] = true;
    m_settings[makeKey("Video", "AutoRotateMode")] = 0; // 0=Container/0-90 AR, 1=0/90 by AR, 2=180/270 by AR
    m_settings[makeKey("Video", "PreResizeShaders")] = std::string("");
    m_settings[makeKey("Video", "PostResizeShaders")] = std::string("");

    m_settings[makeKey("Audio", "Normalization")] = false;
    m_settings[makeKey("Audio", "NormMethod")] = std::string("dynaudnorm");
    m_settings[makeKey("Audio", "NormTargetPeak")] = 0.95;
    m_settings[makeKey("Audio", "NormMaxGain")] = 10;
    m_settings[makeKey("Audio", "EqualizerEnabled")] = false;
    m_settings[makeKey("Audio", "EqualizerBands")] = std::string("0;0;0;0;0;0;0;0;0;0");
    m_settings[makeKey("Audio", "AudioDelay")] = 0.0;
    m_settings[makeKey("Audio", "Balance")] = 0.0;
    m_settings[makeKey("Audio", "OutputDevice")] = std::string("auto");
    m_settings[makeKey("Audio", "SpeakerChannels")] = std::string("Stereo (2.0 channels)");
    m_settings[makeKey("Audio", "ExpandStereo")] = false;
    m_settings[makeKey("Audio", "PassThrough")] = false;
    m_settings[makeKey("Audio", "PitchCorrection")] = true;

    m_settings[makeKey("Subtitles", "ShowSubtitles")] = true;
    m_settings[makeKey("Subtitles", "FontSize")] = 24;
    m_settings[makeKey("Subtitles", "FontName")] = std::string("sans-serif");
    m_settings[makeKey("Subtitles", "FontColor")] = std::string("#FFFFFFFF");
    m_settings[makeKey("Subtitles", "BorderSize")] = 2;
    m_settings[makeKey("Subtitles", "Bold")] = false;
    m_settings[makeKey("Subtitles", "Italic")] = false;
    m_settings[makeKey("Subtitles", "OpaqueBox")] = false;
    m_settings[makeKey("Subtitles", "ShadowOffset")] = 1;
    m_settings[makeKey("Subtitles", "RenderInMargins")] = true;
    m_settings[makeKey("Subtitles", "VerticalMargin")] = 90;
    m_settings[makeKey("Subtitles", "Spacing")] = 0;
    m_settings[makeKey("Subtitles", "Alignment")] = std::string("center");
    m_settings[makeKey("Subtitles", "MarginOnlyWhenSubExists")] = false;
    m_settings[makeKey("Subtitles", "FadeEffect")] = false;
    m_settings[makeKey("Subtitles", "SecondaryPos")] = 5;
    m_settings[makeKey("Subtitles", "DelayStep")] = 0.5;
    m_settings[makeKey("Subtitles", "LanguagePriority")] = std::string("eng, ben");
    m_settings[makeKey("Subtitles", "AutoLoadSameName")] = true;
    m_settings[makeKey("Subtitles", "SearchSubfolders")] = true;
    m_settings[makeKey("Subtitles", "Codepage")] = std::string("auto");
    m_settings[makeKey("Subtitles", "AssOverride")] = std::string("no");

    m_settings[makeKey("Filter", "Demuxer")] = std::string("Auto (Built-in libmpv / FFmpeg)");
    m_settings[makeKey("Filter", "NetworkCacheKb")] = 8192;
#if defined(_WIN32)
    m_settings[makeKey("Filter", "VideoDecoderPriority")] = std::string("Hardware DXVA/D3D11 First (Auto Fallback)");
#else
    m_settings[makeKey("Filter", "VideoDecoderPriority")] = std::string("Hardware VA-API/NVDEC First (Auto Fallback)");
#endif
    m_settings[makeKey("Filter", "MultiThreadDecoding")] = true;
    m_settings[makeKey("Filter", "AudioDecoderEngine")] = std::string("Built-in FFmpeg (Auto)");

    m_settings[makeKey("Network", "StoreEnteredUrlsOnly")] = true;

    m_settings[makeKey("Capture", "Format")] = std::string("png");
    m_settings[makeKey("Capture", "Quality")] = 92;
    m_settings[makeKey("Capture", "FilenameTemplate")] = std::string("%title%_%date%_%time%");
    m_settings[makeKey("Capture", "StoreInMediaFolder")] = false;
    m_settings[makeKey("Capture", "IncludeSubtitles")] = false;
    m_settings[makeKey("Skin", "TouchMode")] = false;
}

static std::filesystem::path utf8Path(const std::string& p) {
    return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(p.data()), p.size()));
}

bool SettingsManager::loadFromFile(const std::string& filePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::ifstream file(utf8Path(filePath));
    if (!file.is_open()) {
        Logger::warning("Could not open settings file for reading: " + filePath);
        return false;
    }

    std::string currentSection = "General";
    std::string line;

    while (std::getline(file, line)) {
        // Strip carriage return and leading/trailing whitespace
        line.erase(std::remove(line.begin(), line.end(), '\r'), line.end());
        size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] == ';' || line[first] == '#') {
            continue;
        }

        size_t last = line.find_last_not_of(" \t");
        std::string trimmed = line.substr(first, (last - first + 1));

        if (trimmed.front() == '[' && trimmed.back() == ']') {
            currentSection = trimmed.substr(1, trimmed.size() - 2);
            continue;
        }

        size_t eqPos = trimmed.find('=');
        if (eqPos != std::string::npos) {
            std::string key = trimmed.substr(0, eqPos);
            std::string val = trimmed.substr(eqPos + 1);

            // Trim key & val
            key.erase(key.find_last_not_of(" \t") + 1);
            if (!val.empty()) {
                val.erase(0, val.find_first_not_of(" \t"));
                val.erase(val.find_last_not_of(" \t") + 1);
            }

            // Preserve existing typed schema (e.g. int 0/1/2, string Hotkeys "0"/"1") before guessing types
            const std::string fullKey = makeKey(currentSection, key);
            auto existingIt = m_settings.find(fullKey);
            if (currentSection == "Hotkeys") {
                m_settings[fullKey] = val;
                continue;
            }
            if (existingIt != m_settings.end()) {
                if (std::holds_alternative<std::string>(existingIt->second)) {
                    m_settings[fullKey] = val;
                    continue;
                } else if (std::holds_alternative<bool>(existingIt->second)) {
                    m_settings[fullKey] = (val == "true" || val == "True" || val == "TRUE" || val == "1" || val == "yes");
                    continue;
                } else if (std::holds_alternative<int>(existingIt->second)) {
                    try {
                        size_t idx = 0;
                        int intVal = std::stoi(val, &idx);
                        if (idx == val.size()) {
                            m_settings[fullKey] = intVal;
                            continue;
                        }
                    } catch (...) {}
                    if (val == "true" || val == "True" || val == "TRUE") {
                        m_settings[fullKey] = 1;
                        continue;
                    }
                    if (val == "false" || val == "False" || val == "FALSE") {
                        m_settings[fullKey] = 0;
                        continue;
                    }
                } else if (std::holds_alternative<double>(existingIt->second)) {
                    try {
                        size_t idx = 0;
                        double dblVal = std::stod(val, &idx);
                        if (idx == val.size()) {
                            m_settings[fullKey] = dblVal;
                            continue;
                        }
                    } catch (...) {}
                }
            }

            // Guess type for previously unknown keys (bool, int, double, string)
            if (val == "true" || val == "True" || val == "TRUE") {
                m_settings[fullKey] = true;
            } else if (val == "false" || val == "False" || val == "FALSE") {
                m_settings[fullKey] = false;
            } else {
                try {
                    size_t idx = 0;
                    int intVal = std::stoi(val, &idx);
                    if (idx == val.size()) {
                        m_settings[fullKey] = intVal;
                        continue;
                    }
                    double dblVal = std::stod(val, &idx);
                    if (idx == val.size()) {
                        m_settings[fullKey] = dblVal;
                        continue;
                    }
                } catch (...) {}

                m_settings[fullKey] = val;
            }
        }
    }

    Logger::info("Settings successfully loaded from: " + filePath);
    return true;
}

bool SettingsManager::saveToFile(const std::string& filePath) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::ofstream file(utf8Path(filePath));
    if (!file.is_open()) {
        Logger::error("Could not open settings file for writing: " + filePath);
        return false;
    }

    // Group by section
    std::unordered_map<std::string, std::vector<std::pair<std::string, SettingValue>>> grouped;
    for (const auto& [compKey, val] : m_settings) {
        size_t slash = compKey.find('/');
        if (slash != std::string::npos) {
            std::string sec = compKey.substr(0, slash);
            std::string k = compKey.substr(slash + 1);
            grouped[sec].emplace_back(k, val);
        }
    }

    for (const auto& [section, kvList] : grouped) {
        file << "[" << section << "]\n";
        for (const auto& [k, val] : kvList) {
            file << k << "=";
            std::visit([&file](auto&& arg) {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (std::is_same_v<T, bool>) {
                    file << (arg ? "1" : "0");
                } else {
                    file << arg;
                }
            }, val);
            file << "\n";
        }
        file << "\n";
    }

    Logger::info("Settings successfully saved to: " + filePath);
    return true;
}

void SettingsManager::setValue(const std::string& section, const std::string& key, SettingValue value) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_settings[makeKey(section, key)] = std::move(value);
}

SettingValue SettingsManager::getValue(const std::string& section, const std::string& key, const SettingValue& defaultValue) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_settings.find(makeKey(section, key));
    if (it != m_settings.end()) {
        return it->second;
    }
    return defaultValue;
}

bool SettingsManager::getBool(const std::string& section, const std::string& key, bool defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val);
    if (std::holds_alternative<int>(val)) return std::get<int>(val) != 0;
    return defaultValue;
}

int SettingsManager::getInt(const std::string& section, const std::string& key, int defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<int>(val)) return std::get<int>(val);
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val) ? 1 : 0;
    if (std::holds_alternative<double>(val)) return static_cast<int>(std::get<double>(val));
    return defaultValue;
}

double SettingsManager::getDouble(const std::string& section, const std::string& key, double defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<double>(val)) return std::get<double>(val);
    if (std::holds_alternative<int>(val)) return static_cast<double>(std::get<int>(val));
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val) ? 1.0 : 0.0;
    return defaultValue;
}

std::string SettingsManager::getString(const std::string& section, const std::string& key, const std::string& defaultValue) const {
    auto val = getValue(section, key, defaultValue);
    if (std::holds_alternative<std::string>(val)) return std::get<std::string>(val);
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val) ? "1" : "0";
    if (std::holds_alternative<int>(val)) return std::to_string(std::get<int>(val));
    if (std::holds_alternative<double>(val)) {
        std::ostringstream oss;
        oss.imbue(std::locale::classic());
        oss << std::get<double>(val);
        return oss.str();
    }
    return defaultValue;
}

void SettingsManager::setBool(const std::string& section, const std::string& key, bool val) {
    setValue(section, key, val);
}

void SettingsManager::setInt(const std::string& section, const std::string& key, int val) {
    setValue(section, key, val);
}

void SettingsManager::setDouble(const std::string& section, const std::string& key, double val) {
    setValue(section, key, val);
}

void SettingsManager::setString(const std::string& section, const std::string& key, const std::string& val) {
    setValue(section, key, val);
}

std::unordered_map<std::string, SettingValue> SettingsManager::snapshotAll() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_settings;
}

} // namespace Jonaki
