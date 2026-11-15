#pragma once

#include "SkinThemeModel.h"
#include <QPainter>
#include <QImage>
#include <QRect>
#include <QSize>

namespace Jonaki {

/**
 * @brief High-fidelity, clean-room 1-patch, 3-patch, and 9-patch sprite renderer.
 *
 * Implements seam-free border preservation, proportional margin clamping for small destinations,
 * alpha transparency preservation, and stretch vs tile center blitting.
 */
class NinePatchRenderer {
public:
    NinePatchRenderer() = default;

    /**
     * @brief Renders a generic SpriteSlice (automatically dispatching SingleSlice, 3-patch, or 9-patch).
     */
    static void renderSlice(QPainter* painter,
                            const QImage& atlas,
                            const SpriteSlice& slice,
                            const QRect& dstRect,
                            bool smooth = true);

    /**
     * @brief Direct 1:1 or stretched single-slice blit.
     */
    static void renderSingleSlice(QPainter* painter,
                                  const QImage& atlas,
                                  const QRect& srcRect,
                                  const QRect& dstRect,
                                  bool smooth = true);

    /**
     * @brief Horizontal 3-patch rendering (fixed left and right margins, stretched/tiled center).
     */
    static void renderThreePatchHorizontal(QPainter* painter,
                                           const QImage& atlas,
                                           const QRect& srcRect,
                                           const Margins& margins,
                                           const QRect& dstRect,
                                           bool tileCenter = false,
                                           bool smooth = true);

    /**
     * @brief Vertical 3-patch rendering (fixed top and bottom margins, stretched/tiled center).
     */
    static void renderThreePatchVertical(QPainter* painter,
                                         const QImage& atlas,
                                         const QRect& srcRect,
                                         const Margins& margins,
                                         const QRect& dstRect,
                                         bool tileCenter = false,
                                         bool smooth = true);

    /**
     * @brief Full 9-patch rendering (4 fixed corners, 4 border rails, 1 central fill).
     */
    static void renderNinePatch(QPainter* painter,
                                const QImage& atlas,
                                const QRect& srcRect,
                                const Margins& margins,
                                const QRect& dstRect,
                                bool tileCenter = false,
                                bool smooth = true);

    /**
     * @brief Offscreen helper rendering a SpriteSlice to a standalone QImage for testing or caching.
     */
    static QImage renderToImage(const QImage& atlas,
                                const SpriteSlice& slice,
                                const QSize& targetSize,
                                bool smooth = true);
};

} // namespace Jonaki
