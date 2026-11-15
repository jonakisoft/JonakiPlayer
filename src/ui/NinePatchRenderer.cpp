#include "NinePatchRenderer.h"
#include <algorithm>
#include <cmath>

namespace Jonaki {

void NinePatchRenderer::renderSlice(QPainter* painter,
                                    const QImage& atlas,
                                    const SpriteSlice& slice,
                                    const QRect& dstRect,
                                    bool smooth) {
    if (!painter || atlas.isNull() || !slice.isValid() || dstRect.isEmpty()) {
        return;
    }

    switch (slice.patchMode) {
        case PatchMode::SingleSlice:
            renderSingleSlice(painter, atlas, slice.sourceRect, dstRect, smooth);
            break;
        case PatchMode::ThreePatchHorizontal:
            renderThreePatchHorizontal(painter, atlas, slice.sourceRect, slice.sliceMargins, dstRect, slice.tileCenter, smooth);
            break;
        case PatchMode::ThreePatchVertical:
            renderThreePatchVertical(painter, atlas, slice.sourceRect, slice.sliceMargins, dstRect, slice.tileCenter, smooth);
            break;
        case PatchMode::NinePatch:
            renderNinePatch(painter, atlas, slice.sourceRect, slice.sliceMargins, dstRect, slice.tileCenter, smooth);
            break;
    }
}

void NinePatchRenderer::renderSingleSlice(QPainter* painter,
                                          const QImage& atlas,
                                          const QRect& srcRect,
                                          const QRect& dstRect,
                                          bool smooth) {
    if (!painter || atlas.isNull() || srcRect.isEmpty() || dstRect.isEmpty()) {
        return;
    }

    // Clamp source rect to atlas boundaries
    QRect clampedSrc = srcRect.intersected(QRect(0, 0, atlas.width(), atlas.height()));
    if (clampedSrc.isEmpty()) {
        return;
    }

    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform, smooth);
    painter->drawImage(dstRect, atlas, clampedSrc);
    painter->restore();
}

static void drawTiled(QPainter* painter, const QImage& atlas, const QRect& src, const QRect& dst) {
    if (src.isEmpty() || dst.isEmpty()) return;
    QImage tile = atlas.copy(src);
    painter->drawTiledPixmap(dst, QPixmap::fromImage(tile));
}

void NinePatchRenderer::renderThreePatchHorizontal(QPainter* painter,
                                                   const QImage& atlas,
                                                   const QRect& srcRect,
                                                   const Margins& margins,
                                                   const QRect& dstRect,
                                                   bool tileCenter,
                                                   bool smooth) {
    if (!painter || atlas.isNull() || srcRect.isEmpty() || dstRect.isEmpty()) {
        return;
    }

    QRect validSrc = srcRect.intersected(QRect(0, 0, atlas.width(), atlas.height()));
    if (validSrc.isEmpty()) return;

    int sw = validSrc.width();
    int sh = validSrc.height();
    int dw = dstRect.width();
    int dh = dstRect.height();
    int dx = dstRect.x();
    int dy = dstRect.y();

    int ml = std::max(0, margins.left);
    int mr = std::max(0, margins.right);

    // Clamp source margins if they exceed source width
    if (ml + mr > sw) {
        double ratio = static_cast<double>(sw) / (ml + mr);
        ml = static_cast<int>(ml * ratio);
        mr = sw - ml;
    }

    // Calculate destination margin widths (with proportional downscale if destination is too small)
    int dml = ml;
    int dmr = mr;
    int dmc = dw - (dml + dmr);

    if (dmc < 0) {
        double scale = static_cast<double>(dw) / std::max(1, (ml + mr));
        dml = static_cast<int>(ml * scale);
        dmr = dw - dml;
        dmc = 0;
    }

    int smc = sw - (ml + mr);

    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform, smooth);

    // Left Cap
    if (dml > 0 && ml > 0) {
        QRect s(validSrc.x(), validSrc.y(), ml, sh);
        QRect d(dx, dy, dml, dh);
        painter->drawImage(d, atlas, s);
    }

    // Center
    if (dmc > 0 && smc > 0) {
        QRect s(validSrc.x() + ml, validSrc.y(), smc, sh);
        QRect d(dx + dml, dy, dmc, dh);
        if (tileCenter) {
            drawTiled(painter, atlas, s, d);
        } else {
            painter->drawImage(d, atlas, s);
        }
    }

    // Right Cap
    if (dmr > 0 && mr > 0) {
        QRect s(validSrc.x() + sw - mr, validSrc.y(), mr, sh);
        QRect d(dx + dw - dmr, dy, dmr, dh);
        painter->drawImage(d, atlas, s);
    }

    painter->restore();
}

void NinePatchRenderer::renderThreePatchVertical(QPainter* painter,
                                                 const QImage& atlas,
                                                 const QRect& srcRect,
                                                 const Margins& margins,
                                                 const QRect& dstRect,
                                                 bool tileCenter,
                                                 bool smooth) {
    if (!painter || atlas.isNull() || srcRect.isEmpty() || dstRect.isEmpty()) {
        return;
    }

    QRect validSrc = srcRect.intersected(QRect(0, 0, atlas.width(), atlas.height()));
    if (validSrc.isEmpty()) return;

    int sw = validSrc.width();
    int sh = validSrc.height();
    int dw = dstRect.width();
    int dh = dstRect.height();
    int dx = dstRect.x();
    int dy = dstRect.y();

    int mt = std::max(0, margins.top);
    int mb = std::max(0, margins.bottom);

    // Clamp source margins if they exceed source height
    if (mt + mb > sh) {
        double ratio = static_cast<double>(sh) / (mt + mb);
        mt = static_cast<int>(mt * ratio);
        mb = sh - mt;
    }

    // Calculate destination margin heights
    int dmt = mt;
    int dmb = mb;
    int dmc = dh - (dmt + dmb);

    if (dmc < 0) {
        double scale = static_cast<double>(dh) / std::max(1, (mt + mb));
        dmt = static_cast<int>(mt * scale);
        dmb = dh - dmt;
        dmc = 0;
    }

    int smc = sh - (mt + mb);

    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform, smooth);

    // Top Cap
    if (dmt > 0 && mt > 0) {
        QRect s(validSrc.x(), validSrc.y(), sw, mt);
        QRect d(dx, dy, dw, dmt);
        painter->drawImage(d, atlas, s);
    }

    // Center
    if (dmc > 0 && smc > 0) {
        QRect s(validSrc.x(), validSrc.y() + mt, sw, smc);
        QRect d(dx, dy + dmt, dw, dmc);
        if (tileCenter) {
            drawTiled(painter, atlas, s, d);
        } else {
            painter->drawImage(d, atlas, s);
        }
    }

    // Bottom Cap
    if (dmb > 0 && mb > 0) {
        QRect s(validSrc.x(), validSrc.y() + sh - mb, sw, mb);
        QRect d(dx, dy + dh - dmb, dw, dmb);
        painter->drawImage(d, atlas, s);
    }

    painter->restore();
}

void NinePatchRenderer::renderNinePatch(QPainter* painter,
                                        const QImage& atlas,
                                        const QRect& srcRect,
                                        const Margins& margins,
                                        const QRect& dstRect,
                                        bool tileCenter,
                                        bool smooth) {
    if (!painter || atlas.isNull() || srcRect.isEmpty() || dstRect.isEmpty()) {
        return;
    }

    QRect validSrc = srcRect.intersected(QRect(0, 0, atlas.width(), atlas.height()));
    if (validSrc.isEmpty()) return;

    int sw = validSrc.width();
    int sh = validSrc.height();
    int dw = dstRect.width();
    int dh = dstRect.height();
    int dx = dstRect.x();
    int dy = dstRect.y();

    int ml = std::max(0, margins.left);
    int mr = std::max(0, margins.right);
    int mt = std::max(0, margins.top);
    int mb = std::max(0, margins.bottom);

    // Clamp source margins
    if (ml + mr > sw) {
        double ratio = static_cast<double>(sw) / (ml + mr);
        ml = static_cast<int>(ml * ratio);
        mr = sw - ml;
    }
    if (mt + mb > sh) {
        double ratio = static_cast<double>(sh) / (mt + mb);
        mt = static_cast<int>(mt * ratio);
        mb = sh - mt;
    }

    // Destination horizontal
    int dml = ml;
    int dmr = mr;
    int dmc_x = dw - (dml + dmr);
    if (dmc_x < 0) {
        double scale = static_cast<double>(dw) / std::max(1, (ml + mr));
        dml = static_cast<int>(ml * scale);
        dmr = dw - dml;
        dmc_x = 0;
    }

    // Destination vertical
    int dmt = mt;
    int dmb = mb;
    int dmc_y = dh - (dmt + dmb);
    if (dmc_y < 0) {
        double scale = static_cast<double>(dh) / std::max(1, (mt + mb));
        dmt = static_cast<int>(mt * scale);
        dmb = dh - dmt;
        dmc_y = 0;
    }

    int smc_x = sw - (ml + mr);
    int smc_y = sh - (mt + mb);

    int sx = validSrc.x();
    int sy = validSrc.y();

    painter->save();
    painter->setRenderHint(QPainter::SmoothPixmapTransform, smooth);

    // 1. Top-Left Corner
    if (dml > 0 && dmt > 0 && ml > 0 && mt > 0) {
        painter->drawImage(QRect(dx, dy, dml, dmt), atlas, QRect(sx, sy, ml, mt));
    }

    // 2. Top Border
    if (dmc_x > 0 && dmt > 0 && smc_x > 0 && mt > 0) {
        QRect s(sx + ml, sy, smc_x, mt);
        QRect d(dx + dml, dy, dmc_x, dmt);
        if (tileCenter) drawTiled(painter, atlas, s, d);
        else painter->drawImage(d, atlas, s);
    }

    // 3. Top-Right Corner
    if (dmr > 0 && dmt > 0 && mr > 0 && mt > 0) {
        painter->drawImage(QRect(dx + dw - dmr, dy, dmr, dmt), atlas, QRect(sx + sw - mr, sy, mr, mt));
    }

    // 4. Left Border
    if (dml > 0 && dmc_y > 0 && ml > 0 && smc_y > 0) {
        QRect s(sx, sy + mt, ml, smc_y);
        QRect d(dx, dy + dmt, dml, dmc_y);
        if (tileCenter) drawTiled(painter, atlas, s, d);
        else painter->drawImage(d, atlas, s);
    }

    // 5. Center Fill
    if (dmc_x > 0 && dmc_y > 0 && smc_x > 0 && smc_y > 0) {
        QRect s(sx + ml, sy + mt, smc_x, smc_y);
        QRect d(dx + dml, dy + dmt, dmc_x, dmc_y);
        if (tileCenter) drawTiled(painter, atlas, s, d);
        else painter->drawImage(d, atlas, s);
    }

    // 6. Right Border
    if (dmr > 0 && dmc_y > 0 && mr > 0 && smc_y > 0) {
        QRect s(sx + sw - mr, sy + mt, mr, smc_y);
        QRect d(dx + dw - dmr, dy + dmt, dmr, dmc_y);
        if (tileCenter) drawTiled(painter, atlas, s, d);
        else painter->drawImage(d, atlas, s);
    }

    // 7. Bottom-Left Corner
    if (dml > 0 && dmb > 0 && ml > 0 && mb > 0) {
        painter->drawImage(QRect(dx, dy + dh - dmb, dml, dmb), atlas, QRect(sx, sy + sh - mb, ml, mb));
    }

    // 8. Bottom Border
    if (dmc_x > 0 && dmb > 0 && smc_x > 0 && mb > 0) {
        QRect s(sx + ml, sy + sh - mb, smc_x, mb);
        QRect d(dx + dml, dy + dh - dmb, dmc_x, dmb);
        if (tileCenter) drawTiled(painter, atlas, s, d);
        else painter->drawImage(d, atlas, s);
    }

    // 9. Bottom-Right Corner
    if (dmr > 0 && dmb > 0 && mr > 0 && mb > 0) {
        painter->drawImage(QRect(dx + dw - dmr, dy + dh - dmb, dmr, dmb), atlas, QRect(sx + sw - mr, sy + sh - mb, mr, mb));
    }

    painter->restore();
}

QImage NinePatchRenderer::renderToImage(const QImage& atlas,
                                        const SpriteSlice& slice,
                                        const QSize& targetSize,
                                        bool smooth) {
    if (atlas.isNull() || !slice.isValid() || targetSize.isEmpty()) {
        return {};
    }

    QImage result(targetSize, QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);

    QPainter painter(&result);
    renderSlice(&painter, atlas, slice, QRect(QPoint(0, 0), targetSize), smooth);
    painter.end();

    return result;
}

} // namespace Jonaki
