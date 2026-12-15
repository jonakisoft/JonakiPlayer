#pragma once

#include <array>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>
#include "../settings/SettingsManager.h"

namespace Jonaki {

struct EqPreset {
    const char* name;
    std::array<double, 10> bands; // 31Hz..16kHz in dB [-12, +12]
};

struct EqPresetEntry {
    std::string name;
    std::array<double, 10> bands{};
    bool isCustom = false;
};

inline const std::vector<EqPreset>& getBuiltinEqPresets() {
    static const std::vector<EqPreset> kPresets = {
        {"Flat (Default)", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        {"Bass Boost",     {6, 5, 4, 2, 0, 0, 0, 0, 0, 0}},
        {"Vocal / Treble", {-2, -1, 0, 2, 4, 4, 3, 2, 1, 0}},
        {"Rock",           {5, 3, -1, -2, -1, 2, 4, 6, 7, 7}},
        {"Pop",            {-1, 1, 3, 4, 3, 0, -1, 1, 3, 4}},
        {"Classical",      {5, 4, 3, 2, -2, -2, 0, 2, 3, 4}},
        {"Jazz",           {3, 2, 0, 2, -1, -1, 0, 1, 3, 4}},
    };
    return kPresets;
}

inline std::vector<EqPresetEntry> loadCustomEqPresets() {
    std::vector<EqPresetEntry> out;
    std::string raw = SettingsManager::instance().getString("Audio", "CustomEqPresets", "");
    if (raw.empty()) return out;

    std::stringstream ss(raw);
    std::string entryStr;
    while (std::getline(ss, entryStr, '|')) {
        size_t colon = entryStr.find(':');
        if (colon == std::string::npos || colon == 0) continue;
        EqPresetEntry entry;
        entry.name = entryStr.substr(0, colon);
        entry.isCustom = true;
        std::stringstream bs(entryStr.substr(colon + 1));
        std::string tok;
        int i = 0;
        while (std::getline(bs, tok, ';') && i < 10) {
            try {
                entry.bands[i] = std::stod(tok);
            } catch (...) {
                entry.bands[i] = 0.0;
            }
            ++i;
        }
        out.push_back(std::move(entry));
    }
    return out;
}

inline void saveCustomEqPreset(const std::string& rawName, const std::array<double, 10>& bands) {
    std::string cleanName;
    for (char c : rawName) {
        if (c != '|' && c != ':' && c != ';') cleanName.push_back(c);
    }
    if (cleanName.empty()) return;

    auto custom = loadCustomEqPresets();
    bool updated = false;
    for (auto& e : custom) {
        if (e.name == cleanName) {
            e.bands = bands;
            updated = true;
            break;
        }
    }
    if (!updated) {
        EqPresetEntry e;
        e.name = cleanName;
        e.bands = bands;
        e.isCustom = true;
        custom.push_back(std::move(e));
    }

    std::ostringstream oss;
    for (size_t i = 0; i < custom.size(); ++i) {
        if (i > 0) oss << "|";
        oss << custom[i].name << ":";
        for (int b = 0; b < 10; ++b) {
            if (b > 0) oss << ";";
            oss << static_cast<int>(std::lround(custom[i].bands[b]));
        }
    }
    SettingsManager::instance().setString("Audio", "CustomEqPresets", oss.str());
}

inline bool deleteCustomEqPreset(const std::string& name) {
    auto custom = loadCustomEqPresets();
    size_t before = custom.size();
    custom.erase(
        std::remove_if(custom.begin(), custom.end(),
                       [&name](const EqPresetEntry& e) { return e.name == name; }),
        custom.end());
    if (custom.size() == before) return false;

    std::ostringstream oss;
    for (size_t i = 0; i < custom.size(); ++i) {
        if (i > 0) oss << "|";
        oss << custom[i].name << ":";
        for (int b = 0; b < 10; ++b) {
            if (b > 0) oss << ";";
            oss << static_cast<int>(std::lround(custom[i].bands[b]));
        }
    }
    SettingsManager::instance().setString("Audio", "CustomEqPresets", oss.str());
    return true;
}

inline std::vector<EqPresetEntry> getAllEqPresets() {
    std::vector<EqPresetEntry> all;
    for (const auto& b : getBuiltinEqPresets()) {
        all.push_back({b.name, b.bands, false});
    }
    for (auto& c : loadCustomEqPresets()) {
        all.push_back(std::move(c));
    }
    return all;
}

} // namespace Jonaki
