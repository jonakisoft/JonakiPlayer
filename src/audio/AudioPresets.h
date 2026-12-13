#pragma once

#include <array>
#include <string>
#include <vector>

namespace Jonaki {

struct EqPreset {
    const char* name;
    std::array<double, 10> bands; // 31Hz..16kHz in dB [-12, +12]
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

} // namespace Jonaki
