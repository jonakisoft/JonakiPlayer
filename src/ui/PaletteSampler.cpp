#include "PaletteSampler.h"
#include "../core/Logger.h"

#include <QFileInfo>

namespace Jonaki {

PaletteSampler::PaletteSampler(const QImage& atlas)
    : m_atlas(atlas) {
}

bool PaletteSampler::loadAtlas(const QString& atlasPath) {
    clearCache();
    if (!QFileInfo::exists(atlasPath)) {
        Logger::warning("PaletteSampler: Atlas file not found: " + atlasPath.toStdString());
        m_atlas = QImage();
        return false;
    }

    if (!m_atlas.load(atlasPath)) {
        Logger::error("PaletteSampler: Failed to load image atlas: " + atlasPath.toStdString());
        m_atlas = QImage();
        return false;
    }

    return true;
}

void PaletteSampler::setAtlas(const QImage& atlas) {
    clearCache();
    m_atlas = atlas;
}

void PaletteSampler::clearCache() {
    m_cache.clear();
}

QColor PaletteSampler::sampleColor(int x, int y, const QColor& fallback) const {
    if (m_atlas.isNull() || x < 0 || y < 0 || x >= m_atlas.width() || y >= m_atlas.height()) {
        return fallback;
    }

    uint64_t key = (static_cast<uint64_t>(x) << 32) | static_cast<uint32_t>(y);
    auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        return it->second;
    }

    QRgb pixel = m_atlas.pixel(x, y);
    int r = qRed(pixel);
    int g = qGreen(pixel);
    int b = qBlue(pixel);
    int a = qAlpha(pixel);

    // If completely transparent black (uninitialized pixel area), return fallback
    if (a == 0 && r == 0 && g == 0 && b == 0) {
        m_cache[key] = fallback;
        return fallback;
    }

    // In PotPlayer palettes, sampled colors are opaque text/swatch RGB colors
    QColor sampled = QColor::fromRgb(r, g, b, 255);
    m_cache[key] = sampled;
    return sampled;
}

QColor PaletteSampler::sampleStateColor(PaletteInteractionState state,
                                       int normalX, int normalY,
                                       int overX, int overY,
                                       int pushX, int pushY,
                                       int dimX, int dimY,
                                       const QColor& defaultFallback) const {
    QColor normalColor = sampleColor(normalX, normalY, defaultFallback);

    switch (state) {
        case PaletteInteractionState::Normal:
            return normalColor;

        case PaletteInteractionState::Hover:
            if (overX >= 0 && overY >= 0) {
                return sampleColor(overX, overY, normalColor);
            }
            return normalColor.lighter(115);

        case PaletteInteractionState::Pressed:
            if (pushX >= 0 && pushY >= 0) {
                return sampleColor(pushX, pushY, normalColor);
            }
            return normalColor.darker(115);

        case PaletteInteractionState::Disabled:
            if (dimX >= 0 && dimY >= 0) {
                return sampleColor(dimX, dimY, normalColor);
            }
            return QColor(normalColor.red(), normalColor.green(), normalColor.blue(), 128);
    }

    return normalColor;
}

} // namespace Jonaki
