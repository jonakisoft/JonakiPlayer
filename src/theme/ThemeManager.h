#pragma once

#include "ThemeManifest.h"
#include "NativeThemeLoader.h"
#include "../ui/SkinThemeModel.h"
#include "../ui/SkinRenderer.h"

#include <QObject>
#include <QString>
#include <QList>
#include <memory>
#include <unordered_map>

namespace Jonaki {

/**
 * @brief Transactional theme lifecycle and distribution manager for JonakiPlayer.
 *
 * Coordinates:
 * - Theme package discovery and enumeration across built-in and user theme directories.
 * - Transactional 7-step theme switching with preflight validation and atomic rollback.
 * - Settings persistence and startup recovery.
 * - Cross-component signal dispatch on theme changes.
 */
class ThemeManager : public QObject {
    Q_OBJECT

public:
    static ThemeManager& instance();

    /**
     * @brief Initializes theme directories, enumerates themes, and activates initial theme.
     */
    void initialize(const QString& preferredThemeId = "default_dark");

    /**
     * @brief Scans theme search paths and refreshes available theme manifests.
     */
    void scanThemes();

    /**
     * @brief Adds an additional directory to the theme discovery search paths.
     */
    void addSearchPath(const QString& path);

    /**
     * @brief Returns all discovered and validated themes.
     */
    QList<ThemeManifest> availableThemes() const;

    /**
     * @brief Finds a manifest by theme identifier.
     */
    const ThemeManifest* findManifest(const QString& themeId) const;

    bool isInitialized() const { return m_initialized; }

    /**
     * @brief Currently active theme identifier.
     */
    QString activeThemeId() const { return m_activeThemeId; }

    /**
     * @brief Currently active SkinThemeModel.
     */
    std::shared_ptr<SkinThemeModel> activeModel() const { return m_activeModel; }

    /**
     * @brief Transactionally switches to themeId with rollback on error.
     * @param themeId Target theme identifier.
     * @param errorMessage Detailed diagnostic output if activation fails.
     * @return true if successfully loaded and activated; false with rollback.
     */
    bool applyTheme(const QString& themeId, QString* errorMessage = nullptr);

    /**
     * @brief Registers an external custom theme directory.
     */
    bool registerThemeDirectory(const QString& dirPath, QString* errorMessage = nullptr);

    /**
     * @brief Ingests, compiles, and activates a Daum/Kakao PotPlayer skin (.dsf or directory).
     * Compiles to SkinThemeModel and activates through the unified SkinRenderer.
     */
    bool loadPotPlayerSkin(const QString& skinPath, QString* errorMessage = nullptr);

    /**
     * @brief Applies theme palette colors globally to QApplication.
     */
    void applyApplicationPalette(const SkinThemeModel& model);

signals:
    void themeChanged(const QString& themeId, const SkinThemeModel& model);
    void themeListUpdated();

private:
    ThemeManager();
    ~ThemeManager() override = default;

    ThemeManager(const ThemeManager&) = delete;
    ThemeManager& operator=(const ThemeManager&) = delete;

    std::shared_ptr<SkinThemeModel> createEmbeddedFallbackModel();

    bool m_initialized{false};
    QString m_activeThemeId;
    std::shared_ptr<SkinThemeModel> m_activeModel;
    QList<ThemeManifest> m_availableThemes;
    QStringList m_searchPaths;
};

} // namespace Jonaki
