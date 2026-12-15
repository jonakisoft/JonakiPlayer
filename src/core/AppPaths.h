#pragma once

#include <QString>

namespace Jonaki {

/**
 * @brief Centralized path resolver and portable-mode data router.
 *
 * Provides deterministic resolution of user data, settings, logs, and cache.
 * Supports:
 * - Portable flag mode: `<appDir>/portable.flag` -> `<appDir>/data`
 * - Portable INI mode: `<appDir>/JonakiPlayer.ini` (without portable.flag) -> `<appDir>`
 * - Standard installed mode: `QStandardPaths::AppDataLocation`
 */
class AppPaths {
public:
    // Pure/injectable resolution helpers (for testability without touching system AppData)
    static bool resolveIsPortable(const QString& appDir);
    static QString resolveAppDataDir(const QString& appDir, const QString& standardAppDataDir);
    static QString resolveConfigFilePath(const QString& appDir, const QString& standardAppDataDir);
    static QString resolveLogFilePath(const QString& appDir, const QString& standardAppDataDir);
    static QString resolveResumeDbPath(const QString& appDir, const QString& standardAppDataDir);
    static QString resolveUserThemesDir(const QString& appDir, const QString& standardAppDataDir);

    // Live runtime path accessors
    static bool isPortableMode();
    static QString appDataDir();
    static QString configFilePath();
    static QString logFilePath();
    static QString resumeDbPath();
    static QString userThemesDir();

    // Testing/override hooks
    static void setAppDirOverride(const QString& dir);
    static void clearAppDirOverride();
    static void setConfigFilePathOverride(const QString& filePath);
    static void clearConfigFilePathOverride();

private:
    static QString currentAppDir();
    static QString currentStandardAppDataDir();

    static QString s_appDirOverride;
    static QString s_configFileOverride;
};

} // namespace Jonaki
