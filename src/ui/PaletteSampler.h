#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QString>
#include <cstdint>
#include <unordered_map>

namespace Jonaki {

/**
 * @brief Interaction states for palette sampling.
 */
enum class PaletteInteractionState {
    Normal,
    Hover,
    Pressed,
    Disabled
};

/**
 * @brief Dynamic Bitmap Palette Sampler.
 *
 * Reconstructs PotPlayer ColorX / ColorY palette lookups from the active skin atlas (Main.png).
 * Eliminates hardcoded CSS colors, caches coordinate lookups, validates image bounds,
 * and handles missing/transparent pixels with deterministic fallbacks.
 */
class PaletteSampler {
public:
    PaletteSampler() = default;
    explicit PaletteSampler(const QImage& atlas);

    bool loadAtlas(const QString& atlasPath);
    void setAtlas(const QImage& atlas);
    bool hasAtlas() const { return !m_atlas.isNull(); }
    QSize atlasSize() const { return m_atlas.size(); }

    /**
     * @brief Samples an RGB color from atlas at (x, y).
     * Validates coordinates against atlas dimensions.
     * Caches repeated lookups.
     * Returns fallback if out of bounds or atlas is missing.
     */
    QColor sampleColor(int x, int y, const QColor& fallback = QColor(Qt::white)) const;

    /**
     * @brief Samples state-specific color variant (Normal, Hover, Pressed, Disabled).
     */
    QColor sampleStateColor(PaletteInteractionState state,
                            int normalX, int normalY,
                            int overX = -1, int overY = -1,
                            int pushX = -1, int pushY = -1,
                            int dimX = -1, int dimY = -1,
                            const QColor& defaultFallback = QColor(Qt::white)) const;

    void clearCache();
    size_t cacheSize() const { return m_cache.size(); }

private:
    QImage m_atlas;
    mutable std::unordered_map<uint64_t, QColor> m_cache;
};

} // namespace Jonaki
