#pragma once

#include "ThemeManifest.h"
#include "../ui/SkinThemeModel.h"

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QImage>

namespace Jonaki {

/**
 * @brief High-security native JSON theme loader for JonakiPlayer.
 *
 * Enforces:
 * - Strict schema validation against version 1.0.
 * - Path traversal (Zip Slip / directory escape) prevention for all assets.
 * - Bounded document size (max 5 MB) and image dimension bounds (max 4096x4096).
 * - Decoded memory limits (max 64 MB per image asset).
 * - Safe asset resolution strictly within the theme package directory.
 */
class NativeThemeLoader {
public:
    static constexpr int MaxImageDimension = 4096;
    static constexpr qint64 MaxDecodedImageBytes = 64 * 1024 * 1024; // 64 MB
    static constexpr qint64 MaxJsonSizeBytes = 5 * 1024 * 1024;     // 5 MB

    NativeThemeLoader() = default;

    /**
     * @brief Loads and validates a theme package from an unpacked directory containing theme.json.
     */
    static bool loadThemeFromDirectory(const QString& dirPath,
                                       SkinThemeModel& outModel,
                                       QStringList* diagnostics = nullptr);

    /**
     * @brief Validates an asset path relative to the theme directory to prevent directory escape.
     */
    static bool isSafeAssetPath(const QString& relativePath,
                                const QString& themeDirectory,
                                QString* outCanonicalPath = nullptr);

    /**
     * @brief Inspects an SVG file to ensure it does not contain XXE, scripts, or external network references.
     */
    static bool validateSvgSecurity(const QString& filePath, QString* outError = nullptr);

private:
    static bool parsePalette(const QJsonObject& paletteObj, ThemePalette& outPalette, QStringList* diags);
    static bool parseControls(const QJsonObject& controlsObj, SkinThemeModel& outModel, QStringList* diags);
    static bool parseWindowChrome(const QJsonObject& chromeObj, WindowChromeSpec& outChrome, QStringList* diags);
    static bool parseOverlayAnimation(const QJsonObject& animObj, OverlayAnimationSpec& outAnim, QStringList* diags);
    static bool parseScrollBar(const QJsonObject& sbObj, ScrollBarDefinition& outSb, QStringList* diags);
    static SpriteSlice parseSpriteSlice(const QJsonObject& sliceObj, const std::string& defaultAtlas);
};

} // namespace Jonaki
