#include "ThemeManifest.h"

#include <QFile>
#include <QJsonDocument>
#include <QDir>
#include <QRegularExpression>

namespace Jonaki {

bool ThemeManifest::fromJson(const QJsonObject& root, QString* errorMessage) {
    if (root.isEmpty()) {
        if (errorMessage) *errorMessage = "Empty JSON manifest";
        return false;
    }

    // Required field: id
    if (!root.contains("id") || !root["id"].isString()) {
        if (errorMessage) *errorMessage = "Manifest missing required string property 'id'";
        return false;
    }
    id = root["id"].toString().trimmed();
    static const QRegularExpression validIdRegex("^[a-zA-Z0-9_-]+$");
    if (!validIdRegex.match(id).hasMatch()) {
        if (errorMessage) *errorMessage = QString("Invalid theme ID '%1': must be alphanumeric, hyphen or underscore").arg(id);
        return false;
    }

    // Required field: name
    if (!root.contains("name") || !root["name"].isString()) {
        if (errorMessage) *errorMessage = "Manifest missing required string property 'name'";
        return false;
    }
    name = root["name"].toString().trimmed();
    if (name.isEmpty()) {
        if (errorMessage) *errorMessage = "Manifest property 'name' cannot be blank";
        return false;
    }

    // Required field: version
    if (!root.contains("version") || !root["version"].isString()) {
        if (errorMessage) *errorMessage = "Manifest missing required string property 'version'";
        return false;
    }
    version = root["version"].toString().trimmed();

    // Required field: schemaVersion
    if (!root.contains("schemaVersion") || !root["schemaVersion"].isString()) {
        if (errorMessage) *errorMessage = "Manifest missing required string property 'schemaVersion'";
        return false;
    }
    schemaVersion = root["schemaVersion"].toString().trimmed();
    if (schemaVersion != "1.0") {
        if (errorMessage) *errorMessage = QString("Unsupported theme schemaVersion '%1' (supported: 1.0)").arg(schemaVersion);
        return false;
    }

    // Optional fields
    if (root.contains("author") && root["author"].isString()) {
        author = root["author"].toString().trimmed();
    }
    if (root.contains("description") && root["description"].isString()) {
        description = root["description"].toString().trimmed();
    }
    if (root.contains("minAppVersion") && root["minAppVersion"].isString()) {
        minAppVersion = root["minAppVersion"].toString().trimmed();
    }
    if (root.contains("preview") && root["preview"].isString()) {
        previewImage = root["preview"].toString().trimmed();
    }

    return true;
}

bool ThemeManifest::loadFromFile(const QString& jsonPath, QString* errorMessage) {
    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorMessage) *errorMessage = QString("Cannot open manifest file: %1").arg(jsonPath);
        return false;
    }

    if (file.size() > 5 * 1024 * 1024) { // Max 5 MB JSON limit
        if (errorMessage) *errorMessage = QString("Manifest file exceeds safety size limit of 5 MB: %1").arg(jsonPath);
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        if (errorMessage) *errorMessage = QString("JSON syntax error in %1: %2").arg(jsonPath).arg(parseErr.errorString());
        return false;
    }

    if (!doc.isObject()) {
        if (errorMessage) *errorMessage = QString("Root of %1 is not a JSON object").arg(jsonPath);
        return false;
    }

    themeDirectory = QFileInfo(jsonPath).dir().canonicalPath();
    if (themeDirectory.isEmpty()) {
        themeDirectory = QFileInfo(jsonPath).dir().absolutePath();
    }

    return fromJson(doc.object(), errorMessage);
}

} // namespace Jonaki
