#include "SkinRenderer.h"
#include "../core/Logger.h"

#include <QPainter>
#include <QDir>
#include <QStandardPaths>

namespace Jonaki {

SkinRenderer::SkinRenderer() {
    m_themeModel = std::make_shared<SkinThemeModel>();
}

SkinRenderer& SkinRenderer::instance() {
    static SkinRenderer s_instance;
    return s_instance;
}

bool SkinRenderer::loadSkinFromArchive(const std::string& dsfPath) {
    Logger::info("SkinRenderer: Loading PotPlayer skin archive: " + dsfPath);
    QString tempDest = QDir::tempPath() + "/jonaki_skin_active";
    bool ok = m_compiler.compileFromDsf(QString::fromStdString(dsfPath), tempDest, m_paletteSampler);
    if (!ok) {
        Logger::error("SkinRenderer: Failed compiling skin from archive: " + dsfPath);
        return false;
    }

    m_themeModel = m_compiler.themeModel();
    m_loaded = (m_themeModel != nullptr);
    syncLegacyElements();
    return m_loaded;
}

bool SkinRenderer::loadSkinFromDirectory(const std::string& dirPath) {
    Logger::info("SkinRenderer: Loading skin from directory: " + dirPath);
    bool ok = m_compiler.compileFromDirectory(QString::fromStdString(dirPath), m_paletteSampler);
    if (!ok) {
        Logger::error("SkinRenderer: Failed compiling skin from directory: " + dirPath);
        return false;
    }

    m_themeModel = m_compiler.themeModel();
    m_loaded = (m_themeModel != nullptr);
    syncLegacyElements();
    return m_loaded;
}

void SkinRenderer::setThemeModel(std::shared_ptr<SkinThemeModel> model) {
    m_themeModel = std::move(model);
    m_loaded = (m_themeModel != nullptr);
    syncLegacyElements();
}

QPixmap SkinRenderer::renderControl(const std::string& controlId,
                                    InteractionState state,
                                    const QSize& targetSize) const {
    if (!m_themeModel) return {};

    const auto* ctrl = m_themeModel->findControl(controlId);
    if (!ctrl) return {};

    SpriteSlice slice;
    if (ctrl->type == ControlType::Button) {
        slice = ctrl->stateFrames.getSlice(state);
    } else {
        slice = ctrl->backgroundSlice;
    }

    if (!slice.isValid()) return {};

    const QImage* atlas = m_themeModel->getAtlas(slice.assetId);
    if (!atlas || atlas->isNull()) return {};

    QSize size = targetSize;
    if (!size.isValid() || size.isEmpty()) {
        if (ctrl->width > 0 && ctrl->height > 0) {
            size = QSize(ctrl->width, ctrl->height);
        } else {
            size = slice.sourceRect.size();
        }
    }

    QImage img = NinePatchRenderer::renderToImage(*atlas, slice, size);
    return QPixmap::fromImage(img);
}

QPixmap SkinRenderer::renderControlByCommand(const std::string& cmdId,
                                             InteractionState state,
                                             const QSize& targetSize) const {
    if (!m_themeModel) return {};

    const auto* ctrl = m_themeModel->findControlByCommand(cmdId);
    if (!ctrl) return {};

    return renderControl(ctrl->id, state, targetSize);
}

QPixmap SkinRenderer::renderScrollBarComponent(const std::string& part,
                                              InteractionState state,
                                              const QSize& size) const {
    if (!m_themeModel) return {};

    SpriteSlice slice;
    if (part == "ArrowUp") {
        slice = m_themeModel->scrollBar.arrowUp.getSlice(state);
    } else if (part == "ArrowDown") {
        slice = m_themeModel->scrollBar.arrowDown.getSlice(state);
    } else if (part == "ArrowLeft") {
        slice = m_themeModel->scrollBar.arrowLeft.getSlice(state);
    } else if (part == "ArrowRight") {
        slice = m_themeModel->scrollBar.arrowRight.getSlice(state);
    } else if (part == "ThumbCapStart") {
        slice = m_themeModel->scrollBar.thumbCapStartVertical;
    } else if (part == "ThumbMiddle") {
        slice = m_themeModel->scrollBar.thumbMiddleVertical;
    } else if (part == "ThumbCapEnd") {
        slice = m_themeModel->scrollBar.thumbCapEndVertical;
    } else if (part == "Track") {
        slice = m_themeModel->scrollBar.trackSliceVertical;
    }

    if (!slice.isValid()) return {};

    const QImage* atlas = m_themeModel->getAtlas(slice.assetId);
    if (!atlas || atlas->isNull()) return {};

    QImage img = NinePatchRenderer::renderToImage(*atlas, slice, size);
    return QPixmap::fromImage(img);
}

QImage SkinRenderer::renderSkinPreview(int width, int height) const {
    QImage preview(width, height, QImage::Format_ARGB32_Premultiplied);
    preview.fill(QColor(24, 24, 24));

    if (!m_themeModel) {
        return preview;
    }

    QPainter painter(&preview);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setRenderHint(QPainter::Antialiasing, true);

    int topHeight = m_themeModel->windowChrome.titleBarHeight;
    int bottomHeight = m_themeModel->windowChrome.bottomControlHeight;
    if (topHeight <= 0) topHeight = 31;
    if (bottomHeight <= 0) bottomHeight = 62;

    // Render controls by dock zones
    for (const auto& [id, ctrl] : m_themeModel->controls) {
        if (!ctrl.visibilityRule.evaluate(width, ctrl.x)) {
            continue;
        }

        QRect dstRect;
        if (ctrl.dock == DockAlignment::Top && ctrl.type == ControlType::Container) {
            int h = ctrl.height > 0 ? ctrl.height : topHeight;
            dstRect = QRect(0, 0, width, h);
        } else if (ctrl.dock == DockAlignment::Bottom && ctrl.type == ControlType::Container) {
            int h = ctrl.height > 0 ? ctrl.height : bottomHeight;
            dstRect = QRect(0, height - h, width, h);
        } else if (ctrl.type == ControlType::Button && ctrl.stateFrames.hasState(InteractionState::Normal)) {
            // Place inside relative layout
            int bx = ctrl.x;
            int by = (ctrl.dock == DockAlignment::Bottom) ? (height - bottomHeight + ctrl.y) : ctrl.y;
            int bw = ctrl.width > 0 ? ctrl.width : 41;
            int bh = ctrl.height > 0 ? ctrl.height : 32;
            dstRect = QRect(bx, by, bw, bh);
        }

        if (dstRect.isValid() && !dstRect.isEmpty()) {
            SpriteSlice slice;
            if (ctrl.type == ControlType::Button) {
                slice = ctrl.stateFrames.getSlice(InteractionState::Normal);
            } else {
                slice = ctrl.backgroundSlice;
            }

            if (slice.isValid()) {
                const QImage* atlas = m_themeModel->getAtlas(slice.assetId);
                if (atlas && !atlas->isNull()) {
                    NinePatchRenderer::renderSlice(&painter, *atlas, slice, dstRect);
                }
            }
        }
    }

    painter.end();
    return preview;
}

void SkinRenderer::syncLegacyElements() {
    m_elements.clear();
    if (!m_themeModel) return;

    for (const auto& [id, ctrl] : m_themeModel->controls) {
        if (ctrl.commandId.empty()) continue;

        SkinElement elem;
        elem.id = ctrl.id;
        elem.cmdId = ctrl.commandId;
        elem.tooltip = ctrl.tooltipKey;
        elem.geometry = QRect(ctrl.x, ctrl.y, ctrl.width, ctrl.height);

        SpriteSlice normalSlice = ctrl.stateFrames.getSlice(InteractionState::Normal);
        if (normalSlice.isValid()) {
            elem.spriteRect = normalSlice.sourceRect;
        }

        SpriteSlice checkedSlice = ctrl.stateFrames.getSlice(InteractionState::CheckedNormal);
        if (checkedSlice.isValid()) {
            elem.altSpriteRect = checkedSlice.sourceRect;
        }

        m_elements[ctrl.commandId] = elem;
    }
}

const SkinElement* SkinRenderer::getElement(const std::string& cmdId) const {
    auto it = m_elements.find(cmdId);
    if (it != m_elements.end()) {
        return &it->second;
    }
    return nullptr;
}

QPixmap SkinRenderer::renderElement(const std::string& cmdId, bool hovered, bool pressed) const {
    InteractionState state = InteractionState::Normal;
    if (pressed) {
        state = InteractionState::Pressed;
    } else if (hovered) {
        state = InteractionState::Hover;
    }

    return renderControlByCommand(cmdId, state);
}

} // namespace Jonaki
