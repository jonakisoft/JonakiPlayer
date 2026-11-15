#pragma once

#include <QString>
#include <QJsonObject>
#include <QFileInfo>

namespace Jonaki {

/**
 * @brief Metadata descriptor and validator for JonakiPlayer theme packages.
 */
class ThemeManifest {
public:
    ThemeManifest() = default;

    QString id;
    QString name;
    QString author;
    QString version{"1.0"};
    QString description;
    QString schemaVersion{"1.0"};
    QString minAppVersion{"0.8.0"};
    QString previewImage{"preview.png"};
    QString themeDirectory;
    bool isNativeJson{true};

    bool isValid() const {
        return !id.trimmed().isEmpty() &&
               !name.trimmed().isEmpty() &&
               !version.trimmed().isEmpty() &&
               schemaVersion == "1.0";
    }

    /**
     * @brief Parses and validates manifest from QJsonObject.
     */
    bool fromJson(const QJsonObject& root, QString* errorMessage = nullptr);

    /**
     * @brief Loads and parses theme.json manifest from disk.
     */
    bool loadFromFile(const QString& jsonPath, QString* errorMessage = nullptr);
};

} // namespace Jonaki
