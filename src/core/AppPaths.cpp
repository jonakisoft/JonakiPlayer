#include "AppPaths.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QFile>
#include <QDir>

namespace Jonaki {

QString AppPaths::s_appDirOverride;
QString AppPaths::s_configFileOverride;

void AppPaths::setAppDirOverride(const QString& dir) {
    s_appDirOverride = dir;
}

void AppPaths::clearAppDirOverride() {
    s_appDirOverride.clear();
}

void AppPaths::setConfigFilePathOverride(const QString& filePath) {
    s_configFileOverride = filePath;
}

void AppPaths::clearConfigFilePathOverride() {
    s_configFileOverride.clear();
}

QString AppPaths::currentAppDir() {
    if (!s_appDirOverride.isEmpty()) {
        return s_appDirOverride;
    }
    return QCoreApplication::applicationDirPath();
}

QString AppPaths::currentStandardAppDataDir() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

bool AppPaths::resolveIsPortable(const QString& appDir) {
    if (appDir.isEmpty()) return false;
    return QFile::exists(appDir + "/portable.flag") ||
           QFile::exists(appDir + "/JonakiPlayer.ini");
}

QString AppPaths::resolveAppDataDir(const QString& appDir, const QString& standardAppDataDir) {
    if (!appDir.isEmpty()) {
        if (QFile::exists(appDir + "/portable.flag")) {
            return appDir + "/data";
        }
        if (QFile::exists(appDir + "/JonakiPlayer.ini")) {
            return appDir;
        }
    }
    if (!standardAppDataDir.isEmpty()) {
        return standardAppDataDir;
    }
    return appDir.isEmpty() ? "." : (appDir + "/data");
}

QString AppPaths::resolveConfigFilePath(const QString& appDir, const QString& standardAppDataDir) {
    return resolveAppDataDir(appDir, standardAppDataDir) + "/JonakiPlayer.ini";
}

QString AppPaths::resolveLogFilePath(const QString& appDir, const QString& standardAppDataDir) {
    return resolveAppDataDir(appDir, standardAppDataDir) + "/JonakiPlayer.log";
}

QString AppPaths::resolveResumeDbPath(const QString& appDir, const QString& standardAppDataDir) {
    return resolveAppDataDir(appDir, standardAppDataDir) + "/MediaInfo.sdb";
}

QString AppPaths::resolveUserThemesDir(const QString& appDir, const QString& standardAppDataDir) {
    return resolveAppDataDir(appDir, standardAppDataDir) + "/themes";
}

bool AppPaths::isPortableMode() {
    return resolveIsPortable(currentAppDir());
}

QString AppPaths::appDataDir() {
    QString dir = resolveAppDataDir(currentAppDir(), currentStandardAppDataDir());
    QDir().mkpath(dir);
    return dir;
}

QString AppPaths::configFilePath() {
    if (!s_configFileOverride.isEmpty()) {
        return s_configFileOverride;
    }
    return resolveConfigFilePath(currentAppDir(), currentStandardAppDataDir());
}

QString AppPaths::logFilePath() {
    return resolveLogFilePath(currentAppDir(), currentStandardAppDataDir());
}

QString AppPaths::resumeDbPath() {
    return resolveResumeDbPath(currentAppDir(), currentStandardAppDataDir());
}

QString AppPaths::userThemesDir() {
    return resolveUserThemesDir(currentAppDir(), currentStandardAppDataDir());
}

} // namespace Jonaki
