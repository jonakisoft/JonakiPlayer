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
    if (ctrl->type == ControlType::Button || ctrl->stateFrames.hasState(state) || ctrl->stateFrames.hasState(InteractionState::Normal)) {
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
    QColor bg = (m_themeModel && m_themeModel->palette.windowBackground.isValid())
                    ? m_themeModel->palette.windowBackground
                    : QColor(24, 24, 24);
    preview.fill(bg);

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

    // 1. Draw TitleBar zone
    QColor titleBg = m_themeModel->palette.titleBarBackground.isValid()
                         ? m_themeModel->palette.titleBarBackground
                         : QColor(36, 36, 38);
    QLinearGradient titleGrad(0, 0, 0, topHeight);
    titleGrad.setColorAt(0.0, titleBg);
    titleGrad.setColorAt(1.0, titleBg.darker(115));
    painter.fillRect(0, 0, width, topHeight, titleGrad);

    // Border line below titlebar
    QColor borderCol = m_themeModel->palette.borderColor.isValid()
                           ? m_themeModel->palette.borderColor
                           : QColor(56, 56, 60);
    painter.setPen(borderCol);
    painter.drawLine(0, topHeight - 1, width, topHeight - 1);

    // Title text
    QColor titleTextCol = m_themeModel->palette.titleBarText.isValid()
                              ? m_themeModel->palette.titleBarText
                              : QColor(210, 210, 215);
    painter.setPen(titleTextCol);
    QFont titleFont("Tahoma", 9, QFont::Bold);
    painter.setFont(titleFont);
    painter.drawText(QRect(12, 0, width - 100, topHeight), Qt::AlignVCenter | Qt::AlignLeft,
                     QString::fromStdString(m_themeModel->name.empty() ? "JonakiPlayer" : m_themeModel->name));

    // 2. Draw Video Viewport background
    int videoY = topHeight;
    int videoH = height - topHeight - bottomHeight;
    painter.fillRect(0, videoY, width, videoH, bg.darker(130));

    // Draw center play overlay if configured
    if (m_themeModel->overlayAnimation.playSprite.isValid()) {
        const auto& playSlice = m_themeModel->overlayAnimation.playSprite;
        const QImage* atlas = m_themeModel->getAtlas(playSlice.assetId);
        if (atlas && !atlas->isNull()) {
            int cx = (width - 64) / 2;
            int cy = videoY + (videoH - 64) / 2;
            NinePatchRenderer::renderSlice(&painter, *atlas, playSlice, QRect(cx, cy, 64, 64));
        }
    }

    // 3. Draw Bottom Control Bar zone
    int bottomY = height - bottomHeight;
    QColor bottomBg = m_themeModel->palette.bottomBarBackground.isValid()
                          ? m_themeModel->palette.bottomBarBackground
                          : QColor(24, 24, 26);
    painter.fillRect(0, bottomY, width, bottomHeight, bottomBg);
    painter.setPen(borderCol);
    painter.drawLine(0, bottomY, width, bottomY);

    // Seek row (22px)
    QColor seekRowBg = bottomBg.lighter(115);
    painter.fillRect(0, bottomY, width, 22, seekRowBg);
    painter.setPen(borderCol);
    painter.drawLine(0, bottomY + 22, width, bottomY + 22);

    // Seek groove & progress
    int grooveY = bottomY + 9;
    int grooveW = width - 24;
    QColor seekTrack = m_themeModel->palette.seekbarTrack.isValid()
                           ? m_themeModel->palette.seekbarTrack
                           : QColor(45, 45, 48);
    QColor seekProg = m_themeModel->palette.seekbarProgress.isValid()
                          ? m_themeModel->palette.seekbarProgress
                          : m_themeModel->palette.accentColor;
    painter.setPen(Qt::NoPen);
    painter.setBrush(seekTrack);
    painter.drawRoundedRect(12, grooveY, grooveW, 4, 2, 2);

    int progW = static_cast<int>(grooveW * 0.42);
    painter.setBrush(seekProg);
    painter.drawRoundedRect(12, grooveY, progW, 4, 2, 2);

    // Seek handle
    QColor handleCol = m_themeModel->palette.seekbarHandle.isValid()
                           ? m_themeModel->palette.seekbarHandle
                           : QColor(210, 210, 215);
    painter.setBrush(handleCol);
    painter.setPen(borderCol);
    painter.drawRoundedRect(12 + progW - 4, grooveY - 3, 8, 10, 2, 2);

    // 4. Render control buttons from theme model
    int btnRowY = bottomY + 24;
    std::vector<std::string> buttonKeys = {"btn_play", "btn_stop", "btn_prev", "btn_next", "btn_open"};
    int curX = 12;
    for (const auto& key : buttonKeys) {
        const auto* ctrl = m_themeModel->findControl(key);
        if (ctrl && ctrl->stateFrames.hasState(InteractionState::Normal)) {
            SpriteSlice slice = ctrl->stateFrames.getSlice(InteractionState::Normal);
            const QImage* atlas = m_themeModel->getAtlas(slice.assetId);
            if (atlas && !atlas->isNull()) {
                int bw = ctrl->width > 0 ? ctrl->width : 41;
                int bh = ctrl->height > 0 ? ctrl->height : 36;
                NinePatchRenderer::renderSlice(&painter, *atlas, slice, QRect(curX, btnRowY, bw, bh));
                curX += bw + 4;
            }
        }
    }

    // Time text
    QColor primaryTextCol = m_themeModel->palette.primaryText.isValid()
                                ? m_themeModel->palette.primaryText
                                : QColor(220, 220, 220);
    painter.setPen(primaryTextCol);
    QFont timeFont("Tahoma", 8);
    painter.setFont(timeFont);
    painter.drawText(QRect(curX + 8, btnRowY, 120, 36), Qt::AlignVCenter | Qt::AlignLeft, "00:01:23 / 00:04:15");

    // Right side playlist toggle button
    const auto* btnPl = m_themeModel->findControl("btn_playlist");
    if (btnPl && btnPl->stateFrames.hasState(InteractionState::Normal)) {
        SpriteSlice slice = btnPl->stateFrames.getSlice(InteractionState::Normal);
        const QImage* atlas = m_themeModel->getAtlas(slice.assetId);
        if (atlas && !atlas->isNull()) {
            int bw = btnPl->width > 0 ? btnPl->width : 26;
            int bh = btnPl->height > 0 ? btnPl->height : 26;
            NinePatchRenderer::renderSlice(&painter, *atlas, slice, QRect(width - bw - 12, btnRowY + 5, bw, bh));
        }
    }

    // Top window buttons (min, max, close)
    std::vector<std::string> winBtnKeys = {"btn_min", "btn_max", "btn_close"};
    int winBtnX = width - (int)winBtnKeys.size() * 18 - 8;
    for (const auto& key : winBtnKeys) {
        const auto* ctrl = m_themeModel->findControl(key);
        if (ctrl && ctrl->stateFrames.hasState(InteractionState::Normal)) {
            SpriteSlice slice = ctrl->stateFrames.getSlice(InteractionState::Normal);
            const QImage* atlas = m_themeModel->getAtlas(slice.assetId);
            if (atlas && !atlas->isNull()) {
                int bw = ctrl->width > 0 ? ctrl->width : 16;
                int bh = ctrl->height > 0 ? ctrl->height : 16;
                NinePatchRenderer::renderSlice(&painter, *atlas, slice, QRect(winBtnX, (topHeight - bh) / 2, bw, bh));
                winBtnX += bw + 2;
            }
        }
    }

    // Window border
    painter.setPen(borderCol);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(0, 0, width - 1, height - 1);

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
