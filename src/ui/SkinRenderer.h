#pragma once

#include "SkinThemeModel.h"
#include "NinePatchRenderer.h"
#include "PotPlayerSkinCompiler.h"

#include <string>
#include <unordered_map>
#include <memory>
#include <QPixmap>
#include <QRect>
#include <QImage>

namespace Jonaki {

struct SkinElement {
    std::string id;
    std::string tooltip;
    std::string cmdId;
    std::string align;
    QRect geometry;
    QRect spriteRect;
    QRect altSpriteRect;
};

/**
 * @brief High-fidelity Qt SkinRenderer consuming the normalized SkinThemeModel.
 *
 * Dispatches 1-patch, 3-patch, and 9-patch rendering via NinePatchRenderer,
 * manages multi-state button and scrollbar sprites, and provides an independent
 * skin-preview test harness without disrupting main player controls.
 */
class SkinRenderer {
public:
    static SkinRenderer& instance();

    bool loadSkinFromArchive(const std::string& dsfPath);
    bool loadSkinFromDirectory(const std::string& dirPath);

    // Theme model management
    void setThemeModel(std::shared_ptr<SkinThemeModel> model);
    std::shared_ptr<SkinThemeModel> themeModel() const { return m_themeModel; }

    // Multi-state control rendering
    QPixmap renderControl(const std::string& controlId,
                          InteractionState state = InteractionState::Normal,
                          const QSize& targetSize = QSize()) const;

    QPixmap renderControlByCommand(const std::string& cmdId,
                                   InteractionState state = InteractionState::Normal,
                                   const QSize& targetSize = QSize()) const;

    // Scrollbar composite component rendering
    QPixmap renderScrollBarComponent(const std::string& part,
                                     InteractionState state = InteractionState::Normal,
                                     const QSize& size = QSize(13, 13)) const;

    // Independent skin preview test harness
    QImage renderSkinPreview(int width = 723, int height = 399) const;

    // Legacy backwards-compatible interface
    const SkinElement* getElement(const std::string& cmdId) const;
    QPixmap renderElement(const std::string& cmdId, bool hovered = false, bool pressed = false) const;

    bool isLoaded() const { return m_loaded; }

private:
    SkinRenderer();

    void syncLegacyElements();

    bool m_loaded{false};
    std::shared_ptr<SkinThemeModel> m_themeModel;
    PaletteSampler m_paletteSampler;
    PotPlayerSkinCompiler m_compiler;

    std::unordered_map<std::string, SkinElement> m_elements;
};

} // namespace Jonaki
