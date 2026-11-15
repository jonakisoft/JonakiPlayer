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
    m_elementsByCmdId.clear();
    m_hasErrors = false;

    QDir dir(skinDir);
    if (!dir.exists()) {
        m_hasErrors = true;
        m_diagnostics.append(QString("Skin directory does not exist: %1").arg(skinDir));
        return false;
    }

    // If atlas is not yet loaded and Main.png exists in skinDir, load it
    QString atlasPath = dir.filePath("Main.png");
    if (!paletteSampler.hasAtlas() && QFileInfo::exists(atlasPath)) {
        paletteSampler.loadAtlas(atlasPath);
    }

    SkinParser parser;

    // Standard PotPlayer layout files to compile in logical order
    static const QStringList layoutFiles = {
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

} // namespace Jonaki
