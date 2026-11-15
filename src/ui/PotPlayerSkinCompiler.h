#pragma once

#include "SkinParser.h"
#include "PaletteSampler.h"
#include "DsfArchiveExtractor.h"
#include "SkinThemeModel.h"

#include <QString>
#include <QStringList>
#include <memory>
#include <unordered_map>

namespace Jonaki {

/**
 * @brief Ingestion and normalization compiler for Daum/Kakao PotPlayer skin distributions.
 *
 * Coordinates:
 * 1. Secure archive extraction via DsfArchiveExtractor.
 * 2. Atlas loading and dynamic palette sampling via PaletteSampler.
 * 3. XXE-safe XML layout parsing and macro preprocessing via SkinParser.
 * 4. Resolving palette coordinates into concrete QColor values.
 * 5. Indexing elements for the Common Intermediate Representation (SkinThemeModel).
 */
class PotPlayerSkinCompiler {
public:
    PotPlayerSkinCompiler();
    ~PotPlayerSkinCompiler() = default;

    /**
     * @brief Compiles a skin from an uncompressed skin directory.
     */
    bool compileFromDirectory(const QString& skinDir, PaletteSampler& paletteSampler);

    /**
     * @brief Securely extracts and compiles a .dsf archive.
     */
    bool compileFromDsf(const QString& dsfPath, const QString& destinationDir, PaletteSampler& paletteSampler);

    // Results & Inspection
    std::shared_ptr<SkinThemeModel> themeModel() const { return m_themeModel; }
    std::shared_ptr<SkinElementNode> rootNode() const { return m_rootNode; }
    std::shared_ptr<SkinElementNode> findElementByCmdId(const std::string& cmdId) const;
    const std::unordered_map<std::string, std::shared_ptr<SkinElementNode>>& elementsByCmdId() const {
        return m_elementsByCmdId;
    }

    const QStringList& diagnostics() const { return m_diagnostics; }
    bool hasErrors() const { return m_hasErrors; }
    QString skinName() const { return m_skinName; }

private:
    void resolvePaletteRecursive(const std::shared_ptr<SkinElementNode>& node, const PaletteSampler& sampler);
    void indexElementsRecursive(const std::shared_ptr<SkinElementNode>& node);
    std::string buildThemeModelRecursive(const std::shared_ptr<SkinElementNode>& node,
                                         const std::shared_ptr<SkinThemeModel>& model,
                                         const std::string& parentId);
    void setupScrollBarModel(const QString& skinDir, const std::shared_ptr<SkinThemeModel>& model);

    std::shared_ptr<SkinElementNode> m_rootNode;
    std::shared_ptr<SkinThemeModel> m_themeModel;
    std::unordered_map<std::string, std::shared_ptr<SkinElementNode>> m_elementsByCmdId;
    QStringList m_diagnostics;
    QString m_skinName{"Default"};
    int m_elementCounter{0};
    bool m_hasErrors{false};
};

} // namespace Jonaki
