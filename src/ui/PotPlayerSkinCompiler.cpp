#include "PotPlayerSkinCompiler.h"
#include "../core/Logger.h"

#include <QDir>
#include <QFileInfo>

namespace Jonaki {

PotPlayerSkinCompiler::PotPlayerSkinCompiler() {
    m_rootNode = std::make_shared<SkinElementNode>();
    m_rootNode->tag = "SkinRoot";
}

bool PotPlayerSkinCompiler::compileFromDsf(const QString& dsfPath, const QString& destinationDir, PaletteSampler& paletteSampler) {
    m_diagnostics.clear();
    m_hasErrors = false;

    ExtractionResult res = DsfArchiveExtractor::extractArchive(dsfPath, destinationDir);
    if (!res.success) {
        m_hasErrors = true;
        m_diagnostics.append("Archive extraction failed: " + res.errorMessage);
        Logger::error("PotPlayerSkinCompiler: " + res.errorMessage.toStdString());
        return false;
    }

    // Load Main.png into palette sampler
    QString atlasPath = destinationDir + "/Main.png";
    if (QFileInfo::exists(atlasPath)) {
        if (!paletteSampler.loadAtlas(atlasPath)) {
            m_diagnostics.append("Warning: Failed to load Main.png atlas into PaletteSampler");
        }
    } else {
        m_diagnostics.append("Warning: Main.png not found in extracted skin directory");
    }

    return compileFromDirectory(destinationDir, paletteSampler);
}

bool PotPlayerSkinCompiler::compileFromDirectory(const QString& skinDir, PaletteSampler& paletteSampler) {
    m_rootNode = std::make_shared<SkinElementNode>();
    m_rootNode->tag = "SkinRoot";
    m_themeModel = std::make_shared<SkinThemeModel>();
    m_elementsByCmdId.clear();
    m_elementCounter = 0;
    m_hasErrors = false;

    QDir dir(skinDir);
    if (!dir.exists()) {
        m_hasErrors = true;
        m_diagnostics.append(QString("Skin directory does not exist: %1").arg(skinDir));
        return false;
    }

    // Load all image assets in skinDir into themeModel's atlas registry
    QStringList imageFilters = {"*.png", "*.bmp", "*.jpg"};
    for (const auto& imgFile : dir.entryList(imageFilters, QDir::Files)) {
        QImage img(dir.filePath(imgFile));
        if (!img.isNull()) {
            m_themeModel->addAtlas(imgFile.toStdString(), img);
        }
    }

    // If atlas is not yet loaded and Main.png exists in skinDir, load it
    QString atlasPath = dir.filePath("Main.png");
    if (!paletteSampler.hasAtlas() && QFileInfo::exists(atlasPath)) {
        paletteSampler.loadAtlas(atlasPath);
    }

    SkinParser parser;

    // Standard PotPlayer layout files to compile in logical order
    static const QStringList layoutFiles = {
        "Skin.xml",
        "Common.txt",
        "VideoSkin.xml",
        "TopCommon.txt",
        "BottomVideo.txt",
        "Popup.txt",
        "TouchBottom.txt",
        "TouchTop.txt"
    };

    bool parsedAny = false;
    for (const auto& fileName : layoutFiles) {
        QString filePath = dir.filePath(fileName);
        if (QFileInfo::exists(filePath)) {
            std::shared_ptr<SkinElementNode> fileRoot;
            if (parser.parseFile(filePath.toStdString(), fileRoot)) {
                parsedAny = true;
                // Append file root's children to combined root
                for (const auto& child : fileRoot->children) {
                    m_rootNode->children.push_back(child);
                }
            } else {
                m_diagnostics.append(QString("Warning: Failed parsing layout file: %1").arg(fileName));
            }
        }
    }

    // Append parser diagnostics
    for (const auto& diag : parser.diagnostics()) {
        m_diagnostics.append(diag);
    }

    if (!parsedAny) {
        m_hasErrors = true;
        m_diagnostics.append(QString("No valid layout definition files found in: %1").arg(skinDir));
        return false;
    }

    // Resolve palette coordinates across the entire AST
    resolvePaletteRecursive(m_rootNode, paletteSampler);

    // Index all elements by CmdID
    indexElementsRecursive(m_rootNode);

    // Populate the normalized SkinThemeModel
    m_themeModel->rootControlId = "root";
    ControlDefinition rootCtrl;
    rootCtrl.id = "root";
    rootCtrl.type = ControlType::Container;
    rootCtrl.dock = DockAlignment::Client;
    m_themeModel->addControl(rootCtrl);

    for (const auto& child : m_rootNode->children) {
        std::string childId = buildThemeModelRecursive(child, m_themeModel, "root");
        if (!childId.empty()) {
            m_themeModel->controls["root"].childControlIds.push_back(childId);
        }
    }

    setupScrollBarModel(skinDir, m_themeModel);

    return true;
}

void PotPlayerSkinCompiler::resolvePaletteRecursive(const std::shared_ptr<SkinElementNode>& node, const PaletteSampler& sampler) {
    if (!node) return;

    if (node->colorX >= 0 && node->colorY >= 0) {
        node->resolvedNormalColor = sampler.sampleStateColor(PaletteInteractionState::Normal,
                                                             node->colorX, node->colorY);
        node->resolvedHoverColor = sampler.sampleStateColor(PaletteInteractionState::Hover,
                                                            node->colorX, node->colorY,
                                                            node->overColorX, node->overColorY);
        node->resolvedPressedColor = sampler.sampleStateColor(PaletteInteractionState::Pressed,
                                                             node->colorX, node->colorY,
                                                             node->overColorX, node->overColorY,
                                                             node->pushColorX, node->pushColorY);
    }

    for (const auto& child : node->children) {
        resolvePaletteRecursive(child, sampler);
    }
}

void PotPlayerSkinCompiler::indexElementsRecursive(const std::shared_ptr<SkinElementNode>& node) {
    if (!node) return;

    if (!node->cmdId.empty()) {
        m_elementsByCmdId[node->cmdId] = node;
    }
    if (!node->altCmdId.empty() && m_elementsByCmdId.find(node->altCmdId) == m_elementsByCmdId.end()) {
        m_elementsByCmdId[node->altCmdId] = node;
    }

    for (const auto& child : node->children) {
        indexElementsRecursive(child);
    }
}

std::shared_ptr<SkinElementNode> PotPlayerSkinCompiler::findElementByCmdId(const std::string& cmdId) const {
    auto it = m_elementsByCmdId.find(cmdId);
    if (it != m_elementsByCmdId.end()) {
        return it->second;
    }
    return nullptr;
}

std::string PotPlayerSkinCompiler::buildThemeModelRecursive(
    const std::shared_ptr<SkinElementNode>& node,
    const std::shared_ptr<SkinThemeModel>& model,
    const std::string& parentId) {
    Q_UNUSED(parentId);
    if (!node || !model) return "";

    std::string id = node->cmdId;
    if (id.empty()) {
        id = node->tag + "_" + std::to_string(++m_elementCounter);
    } else {
        if (model->findControl(id)) {
            id = id + "_" + std::to_string(++m_elementCounter);
        }
    }

    ControlDefinition ctrl;
    ctrl.id = id;
    ctrl.commandId = node->cmdId;
    ctrl.altCommandId = node->altCmdId;
    ctrl.tooltipKey = node->tooltip;
    ctrl.isCheckable = (node->downFlag == 1);
    ctrl.autoSize = node->autoSize;
    ctrl.isTitleBar = node->isTitleBar;

    switch (node->type) {
        case SkinElementType::Button: ctrl.type = ControlType::Button; break;
        case SkinElementType::Slider: ctrl.type = ControlType::Slider; break;
        case SkinElementType::Label: ctrl.type = ControlType::Label; break;
        case SkinElementType::Image: ctrl.type = ControlType::Image; break;
        case SkinElementType::SubImage: ctrl.type = ControlType::SubImage; break;
        case SkinElementType::PlayPauseWidget: ctrl.type = ControlType::PlayPauseOverlay; break;
        case SkinElementType::Layout: ctrl.type = ControlType::Spacer; break;
        case SkinElementType::Static:
        default: ctrl.type = ControlType::Container; break;
    }

    if (node->align == "Right") ctrl.dock = DockAlignment::Right;
    else if (node->align == "Top") ctrl.dock = DockAlignment::Top;
    else if (node->align == "Bottom") ctrl.dock = DockAlignment::Bottom;
    else if (node->align == "Client") ctrl.dock = DockAlignment::Client;
    else if (node->align == "Center") ctrl.dock = DockAlignment::Center;
    else ctrl.dock = DockAlignment::Left;

    ctrl.width = node->width;
    ctrl.height = node->height;
    ctrl.leftMargin = node->leftMargin;
    ctrl.rightMargin = node->rightMargin;
    ctrl.topMargin = node->topMargin;
    ctrl.bottomMargin = node->bottomMargin;

    Margins margins(node->leftMargin, node->topMargin, node->rightMargin, node->bottomMargin);
    PatchMode patchMode = PatchMode::SingleSlice;
    if (!margins.isZero()) {
        if (margins.top == 0 && margins.bottom == 0) patchMode = PatchMode::ThreePatchHorizontal;
        else if (margins.left == 0 && margins.right == 0) patchMode = PatchMode::ThreePatchVertical;
        else patchMode = PatchMode::NinePatch;
    }

    if (node->imageWidth > 0 && node->imageHeight > 0) {
        ctrl.backgroundSlice = SpriteSlice(node->activeAtlas,
                                           QRect(node->imageLeft, node->imageTop, node->imageWidth, node->imageHeight),
                                           patchMode, margins, node->alphaMode == 1);
    }

    // Multi-state button frames
    if (node->type == SkinElementType::Button && node->imageWidth > 0 && node->imageHeight > 0) {
        int w = node->imageWidth;
        int h = node->imageHeight;
        int x = node->imageLeft;
        int y = node->imageTop;

        ctrl.stateFrames.setState(InteractionState::Normal,
                                  SpriteSlice(node->activeAtlas, QRect(x, y, w, h), PatchMode::SingleSlice));
        ctrl.stateFrames.setState(InteractionState::Hover,
                                  SpriteSlice(node->activeAtlas, QRect(x + w, y, w, h), PatchMode::SingleSlice));
        ctrl.stateFrames.setState(InteractionState::Pressed,
                                  SpriteSlice(node->activeAtlas, QRect(x + 2 * w, y, w, h), PatchMode::SingleSlice));
        ctrl.stateFrames.setState(InteractionState::Disabled,
                                  SpriteSlice(node->activeAtlas, QRect(x + 3 * w, y, w, h), PatchMode::SingleSlice));

        if (node->altImageLeft > 0 || node->altImageTop > 0 || node->downFlag == 1) {
            int ax = node->altImageLeft > 0 ? node->altImageLeft : x;
            int ay = node->altImageTop > 0 ? node->altImageTop : y;
            ctrl.stateFrames.setState(InteractionState::CheckedNormal,
                                      SpriteSlice(node->activeAtlas, QRect(ax, ay, w, h), PatchMode::SingleSlice));
            ctrl.stateFrames.setState(InteractionState::CheckedHover,
                                      SpriteSlice(node->activeAtlas, QRect(ax + w, ay, w, h), PatchMode::SingleSlice));
            ctrl.stateFrames.setState(InteractionState::CheckedPressed,
                                      SpriteSlice(node->activeAtlas, QRect(ax + 2 * w, ay, w, h), PatchMode::SingleSlice));
        }
    }

    // Sliders
    if (node->type == SkinElementType::Slider) {
        if (node->thumbWidth > 0 && node->thumbHeight > 0) {
            ctrl.thumbSlice = SpriteSlice(node->activeAtlas,
                                          QRect(node->thumbImageLeft, node->thumbImageTop, node->thumbWidth, node->thumbHeight),
                                          PatchMode::SingleSlice);
        }
    }

    // Typography & Labels
    ctrl.text = node->text;
    ctrl.typography.fontFamily = QString::fromStdString(node->fontName.empty() ? "Tahoma" : node->fontName);
    ctrl.typography.fontSizePt = node->fontSize > 0 ? node->fontSize : 9;
    ctrl.typography.alignment = node->contentAlignment();
    ctrl.normalTextColor = node->resolvedNormalColor;
    ctrl.hoverTextColor = node->resolvedHoverColor;
    ctrl.pressedTextColor = node->resolvedPressedColor;

    // Visibility rules
    ctrl.visibilityRule.minParentWidth = node->visParentMinWidth;
    ctrl.visibilityRule.minLeftOffset = node->visMinLeft;

    // PlayPauseWidget special overlay spec
    if (node->type == SkinElementType::PlayPauseWidget) {
        if (node->playImageWidth > 0 && node->playImageHeight > 0) {
            model->overlayAnimation.playSprite = SpriteSlice(
                node->activeAtlas,
                QRect(node->playImageLeft, node->playImageTop, node->playImageWidth, node->playImageHeight));
        }
        if (node->pauseImageWidth > 0 && node->pauseImageHeight > 0) {
            model->overlayAnimation.pauseSprite = SpriteSlice(
                node->activeAtlas,
                QRect(node->pauseImageLeft, node->pauseImageTop, node->pauseImageWidth, node->pauseImageHeight));
        }
    }

    for (const auto& childNode : node->children) {
        std::string childId = buildThemeModelRecursive(childNode, model, id);
        if (!childId.empty()) {
            ctrl.childControlIds.push_back(childId);
        }
    }

    model->addControl(ctrl);
    return id;
}

void PotPlayerSkinCompiler::setupScrollBarModel(const QString& skinDir, const std::shared_ptr<SkinThemeModel>& model) {
    Q_UNUSED(skinDir);
    if (!model) return;

    std::string sbAsset = "ScrollBar.bmp";
    if (!model->hasAtlas(sbAsset)) {
        sbAsset = "Main.png";
    }

    model->scrollBar.arrowUp.setState(InteractionState::Normal,
                                      SpriteSlice(sbAsset, QRect(0, 0, 13, 13)));
    model->scrollBar.arrowUp.setState(InteractionState::Hover,
                                      SpriteSlice(sbAsset, QRect(13, 0, 13, 13)));
    model->scrollBar.arrowUp.setState(InteractionState::Pressed,
                                      SpriteSlice(sbAsset, QRect(26, 0, 13, 13)));
    model->scrollBar.arrowUp.setState(InteractionState::Disabled,
                                      SpriteSlice(sbAsset, QRect(39, 0, 13, 13)));

    model->scrollBar.arrowDown.setState(InteractionState::Normal,
                                        SpriteSlice(sbAsset, QRect(0, 13, 13, 13)));
    model->scrollBar.arrowDown.setState(InteractionState::Hover,
                                        SpriteSlice(sbAsset, QRect(13, 13, 13, 13)));
    model->scrollBar.arrowDown.setState(InteractionState::Pressed,
                                        SpriteSlice(sbAsset, QRect(26, 13, 13, 13)));
    model->scrollBar.arrowDown.setState(InteractionState::Disabled,
                                        SpriteSlice(sbAsset, QRect(39, 13, 13, 13)));

    model->scrollBar.thumbCapStartVertical = SpriteSlice(sbAsset, QRect(0, 26, 13, 6));
    model->scrollBar.thumbMiddleVertical   = SpriteSlice(sbAsset, QRect(0, 32, 13, 10), PatchMode::SingleSlice, Margins(), true, true);
    model->scrollBar.thumbCapEndVertical   = SpriteSlice(sbAsset, QRect(0, 42, 13, 6));
    model->scrollBar.trackSliceVertical    = SpriteSlice(sbAsset, QRect(0, 48, 13, 20), PatchMode::SingleSlice, Margins(), true, true);

    model->scrollBar.arrowLeft = model->scrollBar.arrowUp;
    model->scrollBar.arrowRight = model->scrollBar.arrowDown;
    model->scrollBar.thumbCapStartHorizontal = model->scrollBar.thumbCapStartVertical;
    model->scrollBar.thumbMiddleHorizontal   = model->scrollBar.thumbMiddleVertical;
    model->scrollBar.thumbCapEndHorizontal   = model->scrollBar.thumbCapEndVertical;
    model->scrollBar.trackSliceHorizontal    = model->scrollBar.trackSliceVertical;
}

} // namespace Jonaki
