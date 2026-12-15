#include "ThemeManager.h"
#include "../settings/SettingsManager.h"
#include "../core/Logger.h"
#include "../core/AppPaths.h"
#include "../ui/PotPlayerSkinCompiler.h"
#include "../ui/PaletteSampler.h"

#include <QDir>
#include <QFileInfo>
#include <QPalette>
#include <QApplication>
#include <QGuiApplication>
#include <QStyleHints>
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

    // 1. Environment variable override (if set by test/environment)
    QByteArray envThemes = qgetenv("JONAKI_THEMES_DIR");
    if (!envThemes.isEmpty()) {
        m_searchPaths.append(QString::fromLocal8Bit(envThemes));
    }

    // 2. Application-relative paths (portable / installed / build tree layouts)
    QString appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        m_searchPaths.append(appDir + "/themes");
        m_searchPaths.append(appDir + "/../themes");
        m_searchPaths.append(appDir + "/../../resources/themes");
        m_searchPaths.append(appDir + "/../share/jonaki/themes");
    }

    // 3. User themes directory via AppPaths
    m_searchPaths.append(AppPaths::userThemesDir());

    // 4. Linux standard system installation paths
    m_searchPaths.append("/usr/share/jonaki/themes");
    m_searchPaths.append("/usr/local/share/jonaki/themes");

    // 5. Working-directory relative paths
    m_searchPaths.append("resources/themes");
    m_searchPaths.append("themes");
}

void ThemeManager::initialize(const QString& preferredThemeId) {
    if (m_initialized) return;
    m_initialized = true;
    scanThemes();

    std::string saved = SettingsManager::instance().getString("General", "Theme", preferredThemeId.toStdString());
    QString targetTheme = QString::fromStdString(saved);

    QString err;
    if (targetTheme.startsWith("dsf:")) {
        QString skinPath = QString::fromStdString(SettingsManager::instance().getString("Skin", "ImportedSkinPath", ""));
        if (skinPath.isEmpty()) {
            skinPath = AppPaths::appDataDir() + "/skins/" + targetTheme.mid(4);
        }
        if (QFileInfo::exists(skinPath) && loadPotPlayerSkin(skinPath, &err)) {
            return;
        }
        Logger::warning("ThemeManager: Saved PotPlayer skin '" + targetTheme.toStdString() + "' failed: " + err.toStdString() + ", falling back to default_dark");
        targetTheme = "default_dark";
    }
    if (!applyTheme(targetTheme, &err)) {
        Logger::warning("ThemeManager: Saved theme '" + targetTheme.toStdString() + "' failed: " + err.toStdString() + ", falling back to default_dark");
        if (!applyTheme("default_dark", &err)) {
            Logger::warning("ThemeManager: Default dark theme failed: " + err.toStdString() + ", falling back to embedded theme");
            m_activeModel = createEmbeddedFallbackModel();
            m_activeThemeId = "embedded_dark";
            SkinRenderer::instance().setThemeModel(m_activeModel);
            applyApplicationPalette(*m_activeModel);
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

    // Also scan persisted imported PotPlayer skins in <appDataDir>/skins
    QDir userSkinsDir(AppPaths::appDataDir() + "/skins");
    if (userSkinsDir.exists()) {
        for (const auto& sub : userSkinsDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            QString skinDir = userSkinsDir.filePath(sub);
            if (!QFile::exists(skinDir + "/Skin.xml") &&
                !QFile::exists(skinDir + "/VideoSkin.xml") &&
                !QFile::exists(skinDir + "/BottomVideo.txt")) {
                continue;
            }
            QString id = "dsf:" + sub;
            bool duplicate = false;
            for (const auto& existing : m_availableThemes) {
                if (existing.id == id) { duplicate = true; break; }
            }
            if (!duplicate) {
                ThemeManifest m;
                m.id = id;
                m.name = sub + " (PotPlayer Skin)";
                m.author = "PotPlayer DSF";
                m.version = "1.0";
                m.schemaVersion = "1.0";
                m.minAppVersion = "0.1.0";
                m.description = "Imported PotPlayer .dsf skin";
                m.themeDirectory = skinDir;
                m_availableThemes.append(m);
            }
        }
    }

    emit themeListUpdated();
}

void ThemeManager::addSearchPath(const QString& path) {
    if (!path.isEmpty() && !m_searchPaths.contains(path)) {
        m_searchPaths.append(path);
    }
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

    if (themeId.startsWith("dsf:")) {
        const ThemeManifest* m = findManifest(themeId);
        if (!m) {
            scanThemes();
            m = findManifest(themeId);
        }
        if (m && loadPotPlayerSkin(m->themeDirectory, errorMessage)) {
            return true;
        }
        if (errorMessage && errorMessage->isEmpty()) {
            *errorMessage = QString("PotPlayer skin not found: '%1'").arg(themeId);
        }
        return false;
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
    applyApplicationPalette(*m_activeModel);

    // 4. Persist to centralized settings path
    AppPaths::appDataDir();
    SettingsManager::instance().setString("General", "Theme", themeId.toStdString());
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());

    Logger::info("ThemeManager: Activated theme '" + themeId.toStdString() + "' (" + manifest->name.toStdString() + ")");

    // 5. Notify all components
    emit themeChanged(themeId, *m_activeModel);
    return true;
}

bool ThemeManager::loadPotPlayerSkin(const QString& skinPath, QString* errorMessage) {
    QFileInfo fi(skinPath);
    if (!fi.exists()) {
        if (errorMessage) *errorMessage = "Skin file or directory does not exist: " + skinPath;
        return false;
    }

    PotPlayerSkinCompiler compiler;
    PaletteSampler sampler;

    bool success = false;
    QString persistedSkinDir;
    if (fi.isDir()) {
        persistedSkinDir = fi.absoluteFilePath();
        success = compiler.compileFromDirectory(persistedSkinDir, sampler);
    } else if (fi.isFile() && fi.suffix().compare("dsf", Qt::CaseInsensitive) == 0) {
        QString skinName = fi.completeBaseName();
        persistedSkinDir = AppPaths::appDataDir() + "/skins/" + skinName;
        QDir().mkpath(persistedSkinDir);
        success = compiler.compileFromDsf(skinPath, persistedSkinDir, sampler);
    } else {
        if (errorMessage) *errorMessage = "Unsupported skin format (must be .dsf or directory): " + skinPath;
        return false;
    }

    if (!success) {
        if (errorMessage) {
            *errorMessage = compiler.diagnostics().join("; ");
            if (errorMessage->isEmpty()) *errorMessage = "PotPlayer skin compilation failed";
        }
        return false;
    }

    auto model = compiler.themeModel();
    if (!model) {
        if (errorMessage) *errorMessage = "Skin compilation did not produce a valid ThemeModel";
        return false;
    }

    // Preflight fallback checks
    if (!model->palette.windowBackground.isValid()) {
        model->palette.windowBackground = QColor(24, 24, 28);
    }
    if (!model->palette.primaryText.isValid()) {
        model->palette.primaryText = QColor(220, 220, 220);
    }

    m_activeModel = model;
    m_activeThemeId = "dsf:" + fi.completeBaseName();
    if (model->id.empty() || model->id == "default_dark") {
        model->id = m_activeThemeId.toStdString();
    }

    SkinRenderer::instance().setThemeModel(m_activeModel);
    applyApplicationPalette(*m_activeModel);

    AppPaths::appDataDir();
    SettingsManager::instance().setString("General", "Theme", m_activeThemeId.toStdString());
    if (!persistedSkinDir.isEmpty()) {
        SettingsManager::instance().setString("Skin", "ImportedSkinPath", persistedSkinDir.toStdString());
    }
    SettingsManager::instance().saveToFile(AppPaths::configFilePath().toStdString());
    scanThemes();

    Logger::info("ThemeManager: Successfully compiled and activated PotPlayer skin '" + m_activeThemeId.toStdString() + "'");
    emit themeChanged(m_activeThemeId, *m_activeModel);
    return true;
}

void ThemeManager::applyApplicationPalette(const SkinThemeModel& model) {
    if (!qApp) return;

    QPalette pal = qApp->palette();
    const auto& tp = model.palette;

    if (tp.windowBackground.isValid()) pal.setColor(QPalette::Window, tp.windowBackground);
    if (tp.primaryText.isValid()) pal.setColor(QPalette::WindowText, tp.primaryText);
    if (tp.playlistBackground.isValid()) pal.setColor(QPalette::Base, tp.playlistBackground);
    if (tp.playlistItemHover.isValid()) pal.setColor(QPalette::AlternateBase, tp.playlistItemHover);
    if (tp.osdBackground.isValid()) pal.setColor(QPalette::ToolTipBase, tp.osdBackground);
    if (tp.osdText.isValid()) pal.setColor(QPalette::ToolTipText, tp.osdText);
    if (tp.primaryText.isValid()) pal.setColor(QPalette::Text, tp.primaryText);
    if (tp.buttonBackground.isValid() && tp.buttonBackground != Qt::transparent) {
        pal.setColor(QPalette::Button, tp.buttonBackground);
    } else if (tp.windowBackground.isValid()) {
        pal.setColor(QPalette::Button, tp.windowBackground.lighter(115));
    }
    if (tp.buttonText.isValid()) pal.setColor(QPalette::ButtonText, tp.buttonText);
    if (tp.accentColor.isValid()) pal.setColor(QPalette::Highlight, tp.accentColor);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    if (tp.borderColor.isValid()) pal.setColor(QPalette::Mid, tp.borderColor);
    if (tp.secondaryText.isValid()) pal.setColor(QPalette::PlaceholderText, tp.secondaryText);

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const bool darkMode = SettingsManager::instance().getBool("Skin", "DarkMode", true);
    if (auto* hints = QGuiApplication::styleHints()) {
        hints->setColorScheme(darkMode ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    }
#endif
    qApp->setPalette(pal);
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
