#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>

namespace JonakiTest {

/**
 * @brief Resolves the repository root directory reliably across platforms and CTest working directories.
 */
inline QString sourceRoot() {
#ifdef JONAKI_SOURCE_DIR
    QDir src(QString::fromUtf8(JONAKI_SOURCE_DIR));
    if (src.exists()) {
        return src.absolutePath();
    }
#endif
    const QStringList candidates = {
        QDir::currentPath(),
        QDir::current().absoluteFilePath(".."),
        QDir::current().absoluteFilePath("../.."),
        QCoreApplication::applicationDirPath() + "/../..",
        QCoreApplication::applicationDirPath() + "/..",
    };
    for (const QString& c : candidates) {
        if (QFileInfo::exists(c + "/CMakeLists.txt") && QDir(c + "/tests/test_data").exists()) {
            return QDir(c).absolutePath();
        }
    }
    return QDir::currentPath();
}

/**
 * @brief Returns an absolute path inside the repository source tree.
 */
inline QString sourcePath(const QString& relativePath) {
    return QDir(sourceRoot()).absoluteFilePath(relativePath);
}

/**
 * @brief Returns the absolute path to tests/test_data.
 */
inline QString testDataDir() {
    return sourcePath("tests/test_data");
}

/**
 * @brief Returns an absolute path to a file or subdirectory inside tests/test_data.
 */
inline QString testDataFile(const QString& relativePath) {
    return QDir(testDataDir()).absoluteFilePath(relativePath);
}

} // namespace JonakiTest
