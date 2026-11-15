#include "ThemeManager.h"
#include "../settings/SettingsManager.h"
#include "../core/Logger.h"

#include <QDir>
#include <QCoreApplication>
#include <QStandardPaths>

namespace Jonaki {

ThemeManager& ThemeManager::instance() {
    static ThemeManager s_instance;
    return s_instance;
}

ThemeManager::ThemeManager() {
    m_activeModel = createEmbeddedFallbackModel();
    m_activeThemeId = "embedded_dark";

    // Setup default search paths
    m_searchPaths.append("resources/themes");
    m_searchPaths.append("F:/Projects/JonakiPlayer/resources/themes");
    m_searchPaths.append(QCoreApplication::applicationDirPath() + "/themes");
    m_searchPaths.append(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes");
}

void ThemeManager::initialize(const QString& preferredThemeId) {
    scanThemes();

    std::string saved = SettingsManager::instance().getString("General", "Theme", preferredThemeId.toStdString());
    QString targetTheme = QString::fromStdString(saved);

    QString err;
    if (!applyTheme(targetTheme, &err)) {
        Logger::warning("ThemeManager: Saved theme '" + targetTheme.toStdString() + "' failed: " + err.toStdString() + ", falling back to default_dark");
        if (!applyTheme("default_dark", &err)) {
            Logger::warning("ThemeManager: Default dark theme failed: " + err.toStdString() + ", falling back to embedded theme");
            m_activeModel = createEmbeddedFallbackModel();
            m_activeThemeId = "embedded_dark";
            SkinRenderer::instance().setThemeModel(m_activeModel);
            emit themeChanged(m_activeThemeId, *m_activeModel);
        }
    }
}

void ThemeManager::scanThemes() {
    m_availableThemes.clear();

    for (const auto& basePath : m_searchPaths) {
        QDir dir(basePath);
        if (!dir.exists()) continue;

        QStringList subDirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& sub : subDirs) {
            QString themeDir = dir.filePath(sub);
            QString jsonPath = themeDir + "/theme.json";
            if (QFile::exists(jsonPath)) {
                ThemeManifest manifest;
                QString err;
                if (manifest.loadFromFile(jsonPath, &err)) {
                    // Avoid duplicate IDs
                    bool duplicate = false;
                    for (const auto& existing : m_availableThemes) {
                        if (existing.id == manifest.id) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (!duplicate) {
                        m_availableThemes.append(manifest);
                    }
                } else {
                    Logger::warning("ThemeManager: Skipped invalid theme in " + themeDir.toStdString() + ": " + err.toStdString());
                }
            }
        }
    }

    emit themeListUpdated();
}

QList<ThemeManifest> ThemeManager::availableThemes() const {
    return m_availableThemes;
}

const ThemeManifest* ThemeManager::findManifest(const QString& themeId) const {
    for (const auto& m : m_availableThemes) {
        if (m.id == themeId) {
            return &m;
        }
    }
    return nullptr;
}

bool ThemeManager::registerThemeDirectory(const QString& dirPath, QString* errorMessage) {
    QString jsonPath = dirPath + "/theme.json";
    if (!QFile::exists(jsonPath)) {
        if (errorMessage) *errorMessage = "Directory does not contain theme.json: " + dirPath;
        return false;
    }

    ThemeManifest manifest;
    if (!manifest.loadFromFile(jsonPath, errorMessage)) {
        return false;
    }

    // Replace if exists, or append
    for (int i = 0; i < m_availableThemes.size(); ++i) {
        if (m_availableThemes[i].id == manifest.id) {
            m_availableThemes[i] = manifest;
            emit themeListUpdated();
            return true;
        }
    }

    m_availableThemes.append(manifest);
    emit themeListUpdated();
    return true;
}

bool ThemeManager::applyTheme(const QString& themeId, QString* errorMessage) {
    if (themeId == "embedded_dark") {
        m_activeModel = createEmbeddedFallbackModel();
        m_activeThemeId = "embedded_dark";
        SkinRenderer::instance().setThemeModel(m_activeModel);
        emit themeChanged(m_activeThemeId, *m_activeModel);
        return true;
    }

    const ThemeManifest* manifest = findManifest(themeId);
    if (!manifest) {
        // Rescan in case theme was added dynamically
        scanThemes();
        manifest = findManifest(themeId);
    }

    if (!manifest) {
        if (errorMessage) {
            *errorMessage = QString("Theme not found: '%1'").arg(themeId);
        }
        return false;
    }

    // 1. Transactional isolation: Load into temporary model
    auto tempModel = std::make_shared<SkinThemeModel>();
    QStringList diags;
    if (!NativeThemeLoader::loadThemeFromDirectory(manifest->themeDirectory, *tempModel, &diags)) {
        if (errorMessage) {
            *errorMessage = QString("Theme validation failed for '%1': %2")
                                .arg(themeId).arg(diags.join("; "));
        }
        return false;
    }

    // 2. Preflight verification: verify palette validity
    if (!tempModel->palette.windowBackground.isValid() ||
        !tempModel->palette.primaryText.isValid()) {
        if (errorMessage) {
            *errorMessage = QString("Preflight check failed: invalid theme palette in '%1'").arg(themeId);
        }
        return false;
    }

    // 3. Atomic activation: commit new model
    m_activeModel = tempModel;
    m_activeThemeId = themeId;
    SkinRenderer::instance().setThemeModel(m_activeModel);

    // 4. Persist to settings
    SettingsManager::instance().setString("General", "Theme", themeId.toStdString());
    SettingsManager::instance().saveToFile("jonaki_settings.ini");

    Logger::info("ThemeManager: Activated theme '" + themeId.toStdString() + "' (" + manifest->name.toStdString() + ")");

    // 5. Notify all components
    emit themeChanged(themeId, *m_activeModel);
    return true;
}

std::shared_ptr<SkinThemeModel> ThemeManager::createEmbeddedFallbackModel() {
    auto model = std::make_shared<SkinThemeModel>();
    model->id = "embedded_dark";
    model->name = "Embedded Default Dark";
    model->author = "Jonaki Team";
    model->version = "1.0";
    model->description = "Internal clean-room fallback theme";
    model->schemaVersion = "1.0";
    model->minAppVersion = "0.8.0";

    // Default dark palette
    model->palette.windowBackground = QColor(24, 24, 28);
    model->palette.titleBarBackground = QColor(36, 36, 40);
    model->palette.titleBarText = QColor(210, 210, 215);
    model->palette.bottomBarBackground = QColor(24, 24, 28);
    model->palette.primaryText = QColor(220, 220, 220);
    model->palette.secondaryText = QColor(140, 140, 145);
    model->palette.accentColor = QColor(240, 180, 20); // Amber
    model->palette.seekbarTrack = QColor(45, 45, 48);
    model->palette.seekbarProgress = QColor(240, 180, 20);
    model->palette.seekbarHandle = QColor(210, 210, 215);
    model->palette.buttonBackground = Qt::transparent;
    model->palette.buttonHoverBackground = QColor(48, 48, 52);
    model->palette.buttonPressedBackground = QColor(20, 20, 22);
    model->palette.buttonText = QColor(210, 210, 215);
    model->palette.buttonHoverText = Qt::white;
    model->palette.borderColor = QColor(56, 56, 60);
    model->palette.playlistBackground = QColor(26, 26, 30);
    model->palette.playlistItemHover = QColor(38, 38, 44);
    model->palette.playlistItemSelected = QColor(48, 48, 56);
    model->palette.osdBackground = QColor(0, 0, 0, 180);
    model->palette.osdText = Qt::white;

    return model;
}

} // namespace Jonaki
