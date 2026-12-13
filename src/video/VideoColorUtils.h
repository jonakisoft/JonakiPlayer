#pragma once

#include <algorithm>
#include <cmath>

namespace Jonaki {

/**
 * @brief Converts between PotPlayer's 0..100 saturation scale (baseline 66 = neutral 0)
 *        and mpv's -100..100 saturation scale (baseline 0 = neutral).
 */
inline int rawSaturationToEngine(int raw0to100) {
    int clamped = std::clamp(raw0to100, 0, 100);
    if (clamped <= 66) {
        return static_cast<int>(std::lround((clamped - 66) * 100.0 / 66.0));
    }
    return static_cast<int>(std::lround((clamped - 66) * 100.0 / 34.0));
}

inline int engineSaturationToRaw(int engineMinus100To100) {
    int clamped = std::clamp(engineMinus100To100, -100, 100);
    if (clamped <= 0) {
        return std::clamp(static_cast<int>(std::lround(66.0 + clamped * 66.0 / 100.0)), 0, 100);
    }
    return std::clamp(static_cast<int>(std::lround(66.0 + clamped * 34.0 / 100.0)), 0, 100);
}

} // namespace Jonaki
