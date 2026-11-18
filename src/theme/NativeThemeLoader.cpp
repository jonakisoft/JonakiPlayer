#include "NativeThemeLoader.h"
#include "../core/Logger.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

namespace Jonaki {

static QColor parseColor(const QJsonValue& val, const QColor& defaultCol) {
    if (val.isString()) {
        QString s = val.toString().trimmed();
        QColor col(s);
        if (col.isValid()) {
            return col;
        }
    }
    return defaultCol;
}

bool NativeThemeLoader::isSafeAssetPath(const QString& relativePath,
                                        const QString& themeDirectory,
                                        QString* outCanonicalPath) {
    QString norm = relativePath.trimmed();
    norm.replace('\\', '/');

    if (norm.isEmpty() || norm.contains(QChar('\0')) || norm.contains(':')) {
        return false;
    }
    if (norm.startsWith('/') || norm.startsWith("//")) {
        return false;
    }

    QStringList segments = norm.split('/', Qt::SkipEmptyParts);
    for (const auto& s : segments) {
        if (s == ".." || s == ".") {
            return false;
        }
    }

    QDir baseDir(themeDirectory);
    QString baseCanonical = baseDir.canonicalPath();
    if (baseCanonical.isEmpty()) {
        baseCanonical = baseDir.absolutePath();
    }

    QString fullPath = QDir::cleanPath(baseDir.filePath(norm));
    QFileInfo fi(fullPath);
    if (!fi.exists()) {
        return false;
    }

    // Explicitly reject symlinks, shortcuts, and non-regular files
    if (fi.isSymLink() || fi.isSymbolicLink() || !fi.isFile()) {
        return false;
    }

    QString canonical = fi.canonicalFilePath();
    if (canonical.isEmpty() || (!canonical.startsWith(baseCanonical + "/") && canonical != baseCanonical)) {
        return false;
    }

    if (outCanonicalPath) {
        *outCanonicalPath = canonical;
    }
    return true;
}

bool NativeThemeLoader::validateSvgSecurity(const QString& filePath, QString* outError) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (outError) *outError = "Cannot open SVG asset for validation: " + filePath;
        return false;
    }

    if (file.size() > 2 * 1024 * 1024) { // Max 2 MB for SVG vector
        if (outError) *outError = "SVG asset exceeds size limit (2 MB)";
        return false;
    }

    QByteArray content = file.readAll();
    file.close();

    QString text = QString::fromUtf8(content).toLower();

    // 1. XXE & DTD entity expansion protection
    if (text.contains("<!entity") || (text.contains("<!doctype") && (text.contains("system") || text.contains("public")))) {
        if (outError) *outError = "SVG security rejection: XML Entity or external DTD definition detected";
        return false;
    }

    // 2. Script injection protection
    if (text.contains("<script") || text.contains("onload") || text.contains("onerror") || text.contains("javascript:")) {
        if (outError) *outError = "SVG security rejection: Executable script or event handler detected";
        return false;
    }

    // 3. External network link protection
    if (text.contains("http://") || text.contains("https://") || text.contains("ftp://")) {
        if (outError) *outError = "SVG security rejection: External network URL detected in SVG";
        return false;
    }

    return true;
}

bool NativeThemeLoader::loadThemeFromDirectory(const QString& dirPath,
                                               SkinThemeModel& outModel,
                                               QStringList* diagnostics) {
    outModel.clear();

    QString jsonPath = QDir::cleanPath(dirPath + "/theme.json");
    if (!QFile::exists(jsonPath)) {
        if (diagnostics) diagnostics->append(QString("Missing theme.json in directory: %1").arg(dirPath));
        return false;
    }

    ThemeManifest manifest;
    QString err;
    if (!manifest.loadFromFile(jsonPath, &err)) {
        if (diagnostics) diagnostics->append(QString("Failed parsing manifest: %1").arg(err));
        return false;
    }

    // Populate model metadata
    outModel.id = manifest.id.toStdString();
    outModel.name = manifest.name.toStdString();
    outModel.author = manifest.author.toStdString();
    outModel.version = manifest.version.toStdString();
    outModel.description = manifest.description.toStdString();
    outModel.schemaVersion = manifest.schemaVersion.toStdString();
    outModel.minAppVersion = manifest.minAppVersion.toStdString();
    outModel.themeDirectory = manifest.themeDirectory.toStdString();

    QFile file(jsonPath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (diagnostics) diagnostics->append("Failed reopening theme.json");
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    QJsonObject root = doc.object();

    // 1. Parse Palette
    if (root.contains("palette") && root["palette"].isObject()) {
        parsePalette(root["palette"].toObject(), outModel.palette, diagnostics);
    }

    // 2. Parse and load Assets
    if (root.contains("assets") && root["assets"].isObject()) {
        QJsonObject assetsObj = root["assets"].toObject();
        for (auto it = assetsObj.begin(); it != assetsObj.end(); ++it) {
            QString assetKey = it.key();
            QString relPath = it.value().toString().trimmed();

            QString canonicalAsset;
            if (!isSafeAssetPath(relPath, manifest.themeDirectory, &canonicalAsset)) {
                if (diagnostics) {
                    diagnostics->append(QString("Security violation or missing asset '%1' -> '%2'").arg(assetKey, relPath));
                }
                return false;
            }

            if (canonicalAsset.endsWith(".svg", Qt::CaseInsensitive)) {
                QString svgErr;
                if (!validateSvgSecurity(canonicalAsset, &svgErr)) {
                    if (diagnostics) {
                        diagnostics->append(QString("Security violation in SVG '%1': %2").arg(assetKey, svgErr));
                    }
                    return false;
                }
            }

            QImage img(canonicalAsset);
            if (img.isNull()) {
                if (diagnostics) {
                    diagnostics->append(QString("Failed decoding image asset: %1").arg(canonicalAsset));
                }
                return false;
            }

            if (img.width() > MaxImageDimension || img.height() > MaxImageDimension) {
                if (diagnostics) {
                    diagnostics->append(QString("Asset '%1' exceeds dimension limit (%2x%3)").arg(assetKey).arg(img.width()).arg(img.height()));
                }
                return false;
            }

            if (img.sizeInBytes() > MaxDecodedImageBytes) {
                if (diagnostics) {
                    diagnostics->append(QString("Asset '%1' exceeds decoded memory limit (%2 MB)").arg(assetKey).arg(img.sizeInBytes() / (1024 * 1024)));
                }
                return false;
            }

            outModel.addAtlas(assetKey.toStdString(), img);
            // Also alias with the raw file name (e.g. "atlas.png")
            outModel.addAtlas(QFileInfo(relPath).fileName().toStdString(), img);
        }
    }

    // 3. Parse Window Chrome
    if (root.contains("window") && root["window"].isObject()) {
        parseWindowChrome(root["window"].toObject(), outModel.windowChrome, diagnostics);
    }

    // 4. Parse Controls
    if (root.contains("controls") && root["controls"].isObject()) {
        parseControls(root["controls"].toObject(), outModel, diagnostics);
    }

    // 5. Parse Overlay Animation
    if (root.contains("overlayAnimation") && root["overlayAnimation"].isObject()) {
        parseOverlayAnimation(root["overlayAnimation"].toObject(), outModel.overlayAnimation, diagnostics);
    }

    // 6. Parse ScrollBar
    if (root.contains("scrollBar") && root["scrollBar"].isObject()) {
        parseScrollBar(root["scrollBar"].toObject(), outModel.scrollBar, diagnostics);
    }

    return true;
}

bool NativeThemeLoader::parsePalette(const QJsonObject& p, ThemePalette& pal, QStringList* diags) {
    Q_UNUSED(diags);
    pal.windowBackground = parseColor(p["windowBackground"], pal.windowBackground);
    pal.titleBarBackground = parseColor(p["titleBarBackground"], pal.titleBarBackground);
    pal.titleBarText = parseColor(p["titleBarText"], pal.titleBarText);
    pal.bottomBarBackground = parseColor(p["bottomBarBackground"], pal.bottomBarBackground);
    pal.primaryText = parseColor(p["primaryText"], pal.primaryText);
    pal.secondaryText = parseColor(p["secondaryText"], pal.secondaryText);
    pal.accentColor = parseColor(p["accentColor"], pal.accentColor);

    pal.seekbarTrack = parseColor(p["seekbarTrack"], pal.seekbarTrack);
    pal.seekbarProgress = parseColor(p["seekbarProgress"], pal.seekbarProgress);
    pal.seekbarHandle = parseColor(p["seekbarHandle"], pal.seekbarHandle);

    pal.buttonBackground = parseColor(p["buttonBackground"], pal.buttonBackground);
    pal.buttonHoverBackground = parseColor(p["buttonHoverBackground"], pal.buttonHoverBackground);
    pal.buttonPressedBackground = parseColor(p["buttonPressedBackground"], pal.buttonPressedBackground);
    pal.buttonText = parseColor(p["buttonText"], pal.buttonText);
    pal.buttonHoverText = parseColor(p["buttonHoverText"], pal.buttonHoverText);

    pal.borderColor = parseColor(p["borderColor"], pal.borderColor);
    pal.playlistBackground = parseColor(p["playlistBackground"], pal.playlistBackground);
    pal.playlistItemHover = parseColor(p["playlistItemHover"], pal.playlistItemHover);
    pal.playlistItemSelected = parseColor(p["playlistItemSelected"], pal.playlistItemSelected);
    pal.osdBackground = parseColor(p["osdBackground"], pal.osdBackground);
    pal.osdText = parseColor(p["osdText"], pal.osdText);

    return true;
}

bool NativeThemeLoader::parseWindowChrome(const QJsonObject& c, WindowChromeSpec& chrome, QStringList* diags) {
    Q_UNUSED(diags);
    if (c.contains("titleBarHeight") && c["titleBarHeight"].isDouble()) chrome.titleBarHeight = c["titleBarHeight"].toInt();
    if (c.contains("bottomControlHeight") && c["bottomControlHeight"].isDouble()) chrome.bottomControlHeight = c["bottomControlHeight"].toInt();
    if (c.contains("defaultWidth") && c["defaultWidth"].isDouble()) chrome.defaultWidth = c["defaultWidth"].toInt();
    if (c.contains("defaultHeight") && c["defaultHeight"].isDouble()) chrome.defaultHeight = c["defaultHeight"].toInt();
    if (c.contains("minWidth") && c["minWidth"].isDouble()) chrome.minWidth = c["minWidth"].toInt();
    if (c.contains("minHeight") && c["minHeight"].isDouble()) chrome.minHeight = c["minHeight"].toInt();
    return true;
}

SpriteSlice NativeThemeLoader::parseSpriteSlice(const QJsonObject& obj, const std::string& defaultAtlas) {
    SpriteSlice slice;
    slice.assetId = obj.contains("asset") ? obj["asset"].toString().toStdString() : defaultAtlas;

    if (obj.contains("rect") && obj["rect"].isArray()) {
        QJsonArray arr = obj["rect"].toArray();
        if (arr.size() >= 4) {
            slice.sourceRect = QRect(arr[0].toInt(), arr[1].toInt(), arr[2].toInt(), arr[3].toInt());
        }
    }

    if (obj.contains("margins") && obj["margins"].isArray()) {
        QJsonArray arr = obj["margins"].toArray();
        if (arr.size() >= 4) {
            slice.sliceMargins = Margins(arr[0].toInt(), arr[1].toInt(), arr[2].toInt(), arr[3].toInt());
        }
    }

    if (obj.contains("patchMode") && obj["patchMode"].isString()) {
        QString m = obj["patchMode"].toString();
        if (m == "threePatchHorizontal") slice.patchMode = PatchMode::ThreePatchHorizontal;
        else if (m == "threePatchVertical") slice.patchMode = PatchMode::ThreePatchVertical;
        else if (m == "ninePatch") slice.patchMode = PatchMode::NinePatch;
        else slice.patchMode = PatchMode::SingleSlice;
    } else if (!slice.sliceMargins.isZero()) {
        slice.patchMode = PatchMode::NinePatch;
    }

    if (obj.contains("tileCenter") && obj["tileCenter"].isBool()) {
        slice.tileCenter = obj["tileCenter"].toBool();
    }

    return slice;
}

bool NativeThemeLoader::parseControls(const QJsonObject& controlsObj, SkinThemeModel& outModel, QStringList* diags) {
    Q_UNUSED(diags);
    std::string defaultAtlas = "atlas.png";

    for (auto it = controlsObj.begin(); it != controlsObj.end(); ++it) {
        QString ctrlKey = it.key();
        if (!it.value().isObject()) continue;

        QJsonObject c = it.value().toObject();
        ControlDefinition def;
        def.id = ctrlKey.toStdString();
        def.commandId = c.contains("commandId") ? c["commandId"].toString().toStdString() : def.id;
        def.altCommandId = c.contains("altCommandId") ? c["altCommandId"].toString().toStdString() : "";
        def.tooltipKey = c.contains("tooltip") ? c["tooltip"].toString().toStdString() : "";

        if (c.contains("width") && c["width"].isDouble()) def.width = c["width"].toInt();
        if (c.contains("height") && c["height"].isDouble()) def.height = c["height"].toInt();

        // Parse States
        if (c.contains("states") && c["states"].isObject()) {
            def.type = ControlType::Button;
            QJsonObject statesObj = c["states"].toObject();
            if (statesObj.contains("normal")) {
                def.stateFrames.setState(InteractionState::Normal, parseSpriteSlice(statesObj["normal"].toObject(), defaultAtlas));
            }
            if (statesObj.contains("hover")) {
                def.stateFrames.setState(InteractionState::Hover, parseSpriteSlice(statesObj["hover"].toObject(), defaultAtlas));
            }
            if (statesObj.contains("pressed")) {
                def.stateFrames.setState(InteractionState::Pressed, parseSpriteSlice(statesObj["pressed"].toObject(), defaultAtlas));
            }
            if (statesObj.contains("disabled")) {
                def.stateFrames.setState(InteractionState::Disabled, parseSpriteSlice(statesObj["disabled"].toObject(), defaultAtlas));
            }
            if (statesObj.contains("checked")) {
                def.stateFrames.setState(InteractionState::CheckedNormal, parseSpriteSlice(statesObj["checked"].toObject(), defaultAtlas));
            }
        }

        // Background slice
        if (c.contains("background") && c["background"].isObject()) {
            def.backgroundSlice = parseSpriteSlice(c["background"].toObject(), defaultAtlas);
        }

        outModel.addControl(def);
    }

    return true;
}

bool NativeThemeLoader::parseOverlayAnimation(const QJsonObject& a, OverlayAnimationSpec& anim, QStringList* diags) {
    Q_UNUSED(diags);
    if (a.contains("fadeInMs") && a["fadeInMs"].isDouble()) anim.fadeInDurationMs = a["fadeInMs"].toInt();
    if (a.contains("holdMs") && a["holdMs"].isDouble()) anim.holdDurationMs = a["holdMs"].toInt();
    if (a.contains("fadeOutMs") && a["fadeOutMs"].isDouble()) anim.fadeOutDurationMs = a["fadeOutMs"].toInt();
    if (a.contains("maxOpacity") && a["maxOpacity"].isDouble()) anim.maxOpacity = a["maxOpacity"].toDouble();

    if (a.contains("playSprite") && a["playSprite"].isObject()) {
        anim.playSprite = parseSpriteSlice(a["playSprite"].toObject(), "atlas.png");
    }
    if (a.contains("pauseSprite") && a["pauseSprite"].isObject()) {
        anim.pauseSprite = parseSpriteSlice(a["pauseSprite"].toObject(), "atlas.png");
    }
    return true;
}

bool NativeThemeLoader::parseScrollBar(const QJsonObject& s, ScrollBarDefinition& sb, QStringList* diags) {
    Q_UNUSED(diags);
    std::string defAtlas = "atlas.png";
    if (s.contains("arrowUp") && s["arrowUp"].isObject()) {
        sb.arrowUp.setState(InteractionState::Normal, parseSpriteSlice(s["arrowUp"].toObject(), defAtlas));
    }
    if (s.contains("arrowDown") && s["arrowDown"].isObject()) {
        sb.arrowDown.setState(InteractionState::Normal, parseSpriteSlice(s["arrowDown"].toObject(), defAtlas));
    }
    if (s.contains("trackVertical") && s["trackVertical"].isObject()) {
        sb.trackSliceVertical = parseSpriteSlice(s["trackVertical"].toObject(), defAtlas);
    }
    if (s.contains("thumbMiddleVertical") && s["thumbMiddleVertical"].isObject()) {
        sb.thumbMiddleVertical = parseSpriteSlice(s["thumbMiddleVertical"].toObject(), defAtlas);
    }
    return true;
}

} // namespace Jonaki
