#include <QTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QFile>
#include <QImage>
#include <QJsonObject>
#include <QJsonDocument>

#include "theme/ThemeManifest.h"
#include "theme/NativeThemeLoader.h"
#include "theme/ThemeManager.h"
#include "settings/SettingsManager.h"

using namespace Jonaki;

class ThemeManagerTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testManifestValid();
    void testManifestInvalidSchema();
    void testManifestMissingFields();
    void testSafeAssetPathTraversal();
    void testSafeAssetPathAbsolute();
    void testSafeAssetPathValid();
    void testLoadThreeThemes();
    void testTransactionalSwitching();
    void testSwitchingRollbackOnError();
    void testSettingsPersistence();
    void testEmbeddedFallback();
    void testSymlinkEscapeRejection();
    void testMaliciousSvgRejection();
    void testCorruptedThemeJsonRejection();
    void testOversizedImageRejection();
    void testMissingAtlasRejection();
    void testStartupFallback();
    void testPotPlayerSkinCompilation();
    void testGenerateVisualEvidence();
};

void ThemeManagerTest::initTestCase() {
    SettingsManager::instance().resetToDefaults();
}

void ThemeManagerTest::testManifestValid() {
    QJsonObject obj;
    obj["id"] = "test_theme";
    obj["name"] = "Test Theme";
    obj["author"] = "Jonaki Team";
    obj["version"] = "1.0";
    obj["schemaVersion"] = "1.0";
    obj["minAppVersion"] = "0.8.0";
    obj["description"] = "Test Description";

    ThemeManifest m;
    QString err;
    QVERIFY2(m.fromJson(obj, &err), qPrintable(err));
    QCOMPARE(m.id, QString("test_theme"));
    QCOMPARE(m.name, QString("Test Theme"));
    QCOMPARE(m.schemaVersion, QString("1.0"));
    QVERIFY(m.isValid());
}

void ThemeManagerTest::testManifestInvalidSchema() {
    QJsonObject obj;
    obj["id"] = "test_theme";
    obj["name"] = "Test Theme";
    obj["version"] = "1.0";
    obj["schemaVersion"] = "2.0"; // Unsupported schema

    ThemeManifest m;
    QString err;
    QVERIFY(!m.fromJson(obj, &err));
    QVERIFY(err.contains("Unsupported theme schemaVersion"));
}

void ThemeManagerTest::testManifestMissingFields() {
    QJsonObject obj;
    obj["name"] = "Missing ID";
    obj["version"] = "1.0";
    obj["schemaVersion"] = "1.0";

    ThemeManifest m;
    QString err;
    QVERIFY(!m.fromJson(obj, &err));
    QVERIFY(err.contains("Manifest missing required string property 'id'"));
}

void ThemeManagerTest::testSafeAssetPathTraversal() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QString canonicalOut;
    // Directory escape attempt
    QVERIFY(!NativeThemeLoader::isSafeAssetPath("../outside.png", tempDir.path(), &canonicalOut));
    QVERIFY(!NativeThemeLoader::isSafeAssetPath("subdir/../../outside.png", tempDir.path(), &canonicalOut));
    QVERIFY(!NativeThemeLoader::isSafeAssetPath("././../escape.png", tempDir.path(), &canonicalOut));
}

void ThemeManagerTest::testSafeAssetPathAbsolute() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QString canonicalOut;
    // Absolute paths
    QVERIFY(!NativeThemeLoader::isSafeAssetPath("/etc/passwd", tempDir.path(), &canonicalOut));
    QVERIFY(!NativeThemeLoader::isSafeAssetPath("C:/Windows/win.ini", tempDir.path(), &canonicalOut));
    QVERIFY(!NativeThemeLoader::isSafeAssetPath("D:\\test.png", tempDir.path(), &canonicalOut));
}

void ThemeManagerTest::testSafeAssetPathValid() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QString assetPath = tempDir.filePath("atlas.png");
    QImage dummy(16, 16, QImage::Format_ARGB32);
    dummy.fill(Qt::blue);
    QVERIFY(dummy.save(assetPath));

    QString canonicalOut;
    QVERIFY(NativeThemeLoader::isSafeAssetPath("atlas.png", tempDir.path(), &canonicalOut));
    QVERIFY(canonicalOut.endsWith("atlas.png"));
}

void ThemeManagerTest::testLoadThreeThemes() {
    QStringList themeIds = {"default_dark", "classic_navy", "clean_light"};

    for (const auto& tid : themeIds) {
        QString dir = QString("themes/%1").arg(tid);
        if (!QFile::exists(dir + "/theme.json")) {
            dir = QString("resources/themes/%1").arg(tid);
        }
        if (!QFile::exists(dir + "/theme.json")) {
            dir = QString("../resources/themes/%1").arg(tid);
        }
        if (!QFile::exists(dir + "/theme.json")) {
            QByteArray envThemes = qgetenv("JONAKI_THEMES_DIR");
            if (!envThemes.isEmpty()) {
                dir = QString::fromLocal8Bit(envThemes) + "/" + tid;
            }
        }

        SkinThemeModel model;
        QStringList diags;
        bool ok = NativeThemeLoader::loadThemeFromDirectory(dir, model, &diags);
        QVERIFY2(ok, qPrintable(QString("Failed loading theme %1: %2").arg(tid, diags.join("; "))));

        QCOMPARE(QString::fromStdString(model.id), tid);
        QVERIFY(model.palette.windowBackground.isValid());
        QVERIFY(model.palette.titleBarBackground.isValid());
        QVERIFY(model.palette.accentColor.isValid());
        QVERIFY(model.palette.primaryText.isValid());

        // Window chrome verification
        QCOMPARE(model.windowChrome.titleBarHeight, 31);
        QCOMPARE(model.windowChrome.bottomControlHeight, 62);
        QCOMPARE(model.windowChrome.defaultWidth, 723);
        QCOMPARE(model.windowChrome.defaultHeight, 399);

        // Control definitions verification
        const auto* btnPlay = model.findControl("btn_play");
        QVERIFY(btnPlay != nullptr);
        QCOMPARE(btnPlay->width, 41);
        QCOMPARE(btnPlay->height, 36);

        // Overlay animation
        QCOMPARE(model.overlayAnimation.fadeInDurationMs, 150);
        QVERIFY(!model.overlayAnimation.playSprite.sourceRect.isEmpty());

        // Scrollbar
        QVERIFY(!model.scrollBar.trackSliceVertical.sourceRect.isEmpty());
    }
}

void ThemeManagerTest::testTransactionalSwitching() {
    auto& mgr = ThemeManager::instance();
    mgr.scanThemes();

    auto themes = mgr.availableThemes();
    QVERIFY(themes.size() >= 3);

    QSignalSpy spy(&mgr, &ThemeManager::themeChanged);

    // Apply classic_navy
    QString err;
    QVERIFY(mgr.applyTheme("classic_navy", &err));
    QCOMPARE(mgr.activeThemeId(), QString("classic_navy"));
    QCOMPARE(spy.count(), 1);

    // Apply clean_light
    QVERIFY(mgr.applyTheme("clean_light", &err));
    QCOMPARE(mgr.activeThemeId(), QString("clean_light"));
    QCOMPARE(spy.count(), 2);

    // Apply default_dark
    QVERIFY(mgr.applyTheme("default_dark", &err));
    QCOMPARE(mgr.activeThemeId(), QString("default_dark"));
    QCOMPARE(spy.count(), 3);
}

void ThemeManagerTest::testSwitchingRollbackOnError() {
    auto& mgr = ThemeManager::instance();
    mgr.applyTheme("default_dark");
    QCOMPARE(mgr.activeThemeId(), QString("default_dark"));
    auto previousModel = mgr.activeModel();

    QSignalSpy spy(&mgr, &ThemeManager::themeChanged);

    // Attempt to apply a non-existent theme
    QString err;
    bool ok = mgr.applyTheme("non_existent_corrupt_theme", &err);
    QVERIFY(!ok);
    QVERIFY(!err.isEmpty());

    // Active theme and model must be untouched (Rollback invariant)
    QCOMPARE(mgr.activeThemeId(), QString("default_dark"));
    QCOMPARE(mgr.activeModel(), previousModel);
    QCOMPARE(spy.count(), 0); // No signal emitted on rollback
}

void ThemeManagerTest::testSettingsPersistence() {
    auto& mgr = ThemeManager::instance();
    mgr.applyTheme("classic_navy");

    std::string saved = SettingsManager::instance().getString("General", "Theme", "");
    QCOMPARE(QString::fromStdString(saved), QString("classic_navy"));

    // Switch to clean_light
    mgr.applyTheme("clean_light");
    saved = SettingsManager::instance().getString("General", "Theme", "");
    QCOMPARE(QString::fromStdString(saved), QString("clean_light"));
}

void ThemeManagerTest::testEmbeddedFallback() {
    auto& mgr = ThemeManager::instance();
    QString err;
    QVERIFY(mgr.applyTheme("embedded_dark", &err));
    QCOMPARE(mgr.activeThemeId(), QString("embedded_dark"));
    QVERIFY(mgr.activeModel() != nullptr);
    QVERIFY(mgr.activeModel()->palette.windowBackground.isValid());
}

void ThemeManagerTest::testSymlinkEscapeRejection() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QTemporaryDir outsideDir;
    QVERIFY(outsideDir.isValid());
    QString outsideFile = outsideDir.filePath("secret.txt");
    QFile f(outsideFile);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("secret");
    f.close();

    QString symlinkPath = tempDir.filePath("symlink.png");
    QFile::link(outsideFile, symlinkPath);

    QString canonical;
    bool ok = NativeThemeLoader::isSafeAssetPath("symlink.png", tempDir.path(), &canonical);
    if (QFileInfo(symlinkPath).isSymLink()) {
        QVERIFY(!ok);
    }
}

void ThemeManagerTest::testMaliciousSvgRejection() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // 1. XXE attack SVG
    QString xxeSvg = tempDir.filePath("xxe.svg");
    QFile f1(xxeSvg);
    QVERIFY(f1.open(QIODevice::WriteOnly));
    f1.write(
        "<?xml version=\"1.0\"?>\n"
        "<!DOCTYPE svg SYSTEM \"http://attacker.com/evil.dtd\">\n"
        "<svg><text>XXE</text></svg>"
    );
    f1.close();
    QString err;
    QVERIFY(!NativeThemeLoader::validateSvgSecurity(xxeSvg, &err));
    QVERIFY(err.contains("XML Entity") || err.contains("external DTD"));

    // 2. Script injection SVG
    QString scriptSvg = tempDir.filePath("script.svg");
    QFile f2(scriptSvg);
    QVERIFY(f2.open(QIODevice::WriteOnly));
    f2.write(
        "<svg><script>alert('xss')</script></svg>"
    );
    f2.close();
    QVERIFY(!NativeThemeLoader::validateSvgSecurity(scriptSvg, &err));
    QVERIFY(err.contains("script") || err.contains("Executable"));

    // 3. External network URL SVG
    QString urlSvg = tempDir.filePath("url.svg");
    QFile f3(urlSvg);
    QVERIFY(f3.open(QIODevice::WriteOnly));
    f3.write(
        "<svg><image href=\"https://malicious.com/tracker.png\"/></svg>"
    );
    f3.close();
    QVERIFY(!NativeThemeLoader::validateSvgSecurity(urlSvg, &err));
    QVERIFY(err.contains("External network URL"));

    // 4. Valid clean SVG
    QString validSvg = tempDir.filePath("valid.svg");
    QFile f4(validSvg);
    QVERIFY(f4.open(QIODevice::WriteOnly));
    f4.write(
        "<svg width=\"100\" height=\"100\"><rect width=\"100\" height=\"100\" fill=\"red\"/></svg>"
    );
    f4.close();
    QVERIFY(NativeThemeLoader::validateSvgSecurity(validSvg, &err));
}

void ThemeManagerTest::testCorruptedThemeJsonRejection() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QString jsonPath = tempDir.filePath("theme.json");
    QFile f(jsonPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{ invalid json [}");
    f.close();

    SkinThemeModel model;
    QStringList diags;
    QVERIFY(!NativeThemeLoader::loadThemeFromDirectory(tempDir.path(), model, &diags));
    QVERIFY(!diags.isEmpty());
}

void ThemeManagerTest::testOversizedImageRejection() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QJsonObject root;
    root["id"] = "oversized_theme";
    root["name"] = "Oversized Theme";
    root["version"] = "1.0";
    root["schemaVersion"] = "1.0";
    root["minAppVersion"] = "0.8.0";

    QJsonObject assets;
    assets["atlas"] = "huge.png";
    root["assets"] = assets;

    QFile jsonFile(tempDir.filePath("theme.json"));
    QVERIFY(jsonFile.open(QIODevice::WriteOnly));
    jsonFile.write(QJsonDocument(root).toJson());
    jsonFile.close();

    QImage huge(4097, 10, QImage::Format_ARGB32);
    huge.fill(Qt::black);
    QVERIFY(huge.save(tempDir.filePath("huge.png")));

    SkinThemeModel model;
    QStringList diags;
    QVERIFY(!NativeThemeLoader::loadThemeFromDirectory(tempDir.path(), model, &diags));
    QVERIFY(diags.join(" ").contains("exceeds dimension limit"));
}

void ThemeManagerTest::testMissingAtlasRejection() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QJsonObject root;
    root["id"] = "missing_atlas_theme";
    root["name"] = "Missing Atlas Theme";
    root["version"] = "1.0";
    root["schemaVersion"] = "1.0";
    root["minAppVersion"] = "0.8.0";

    QJsonObject assets;
    assets["atlas"] = "missing.png";
    root["assets"] = assets;

    QFile jsonFile(tempDir.filePath("theme.json"));
    QVERIFY(jsonFile.open(QIODevice::WriteOnly));
    jsonFile.write(QJsonDocument(root).toJson());
    jsonFile.close();

    SkinThemeModel model;
    QStringList diags;
    QVERIFY(!NativeThemeLoader::loadThemeFromDirectory(tempDir.path(), model, &diags));
    QVERIFY(diags.join(" ").contains("Security violation or missing asset"));
}

void ThemeManagerTest::testStartupFallback() {
    auto& mgr = ThemeManager::instance();
    SettingsManager::instance().setString("General", "Theme", "completely_nonexistent_theme_404");

    mgr.initialize("completely_nonexistent_theme_404");
    QVERIFY(mgr.activeThemeId() == "default_dark" || mgr.activeThemeId() == "embedded_dark");
    QVERIFY(mgr.activeModel() != nullptr);
}

void ThemeManagerTest::testPotPlayerSkinCompilation() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    QString xmlContent =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Skin Title=\"Synthetic PotPlayer Test Skin\" Author=\"Tester\" Version=\"1.0\">\n"
        "  <Image File=\"Main.png\">\n"
        "    <SubImage Id=\"play_btn\" Left=\"0\" Top=\"0\" Width=\"20\" Height=\"20\" Alignment=\"5\"/>\n"
        "  </Image>\n"
        "</Skin>";

    QFile xmlFile(tempDir.filePath("Skin.xml"));
    QVERIFY(xmlFile.open(QIODevice::WriteOnly));
    xmlFile.write(xmlContent.toUtf8());
    xmlFile.close();

    QImage atlas(64, 64, QImage::Format_ARGB32);
    atlas.fill(Qt::darkCyan);
    QVERIFY(atlas.save(tempDir.filePath("Main.png")));

    auto& mgr = ThemeManager::instance();
    QString err;
    bool ok = mgr.loadPotPlayerSkin(tempDir.path(), &err);
    QVERIFY2(ok, qPrintable(err));

    QVERIFY(mgr.activeModel() != nullptr);
    QVERIFY(mgr.activeModel()->hasAtlas("Main.png"));

    mgr.applyTheme("default_dark");
}

void ThemeManagerTest::testGenerateVisualEvidence() {
    auto& mgr = ThemeManager::instance();
    QDir("docs/reverse-engineering/evidence").mkpath(".");

    QStringList themeIds = {"default_dark", "classic_navy", "clean_light"};
    for (const auto& tid : themeIds) {
        QString err;
        QVERIFY2(mgr.applyTheme(tid, &err), qPrintable(err));

        // 1. Standard resolution: 723x399 (100% DPI)
        QImage img723 = SkinRenderer::instance().renderSkinPreview(723, 399);
        QVERIFY(!img723.isNull());
        QVERIFY(img723.save(QString("docs/reverse-engineering/evidence/theme_%1_723x399.png").arg(tid)));

        // 2. Medium resolution: 1024x576
        QImage img1024 = SkinRenderer::instance().renderSkinPreview(1024, 576);
        QVERIFY(!img1024.isNull());
        QVERIFY(img1024.save(QString("docs/reverse-engineering/evidence/theme_%1_1024x576.png").arg(tid)));

        // 3. High resolution: 1366x768
        QImage img1366 = SkinRenderer::instance().renderSkinPreview(1366, 768);
        QVERIFY(!img1366.isNull());
        QVERIFY(img1366.save(QString("docs/reverse-engineering/evidence/theme_%1_1366x768.png").arg(tid)));

        // 4. DPI scalings: 125% (904x499) and 150% (1085x599)
        QImage img125 = SkinRenderer::instance().renderSkinPreview(904, 499);
        QVERIFY(img125.save(QString("docs/reverse-engineering/evidence/theme_%1_904x499_125dpi.png").arg(tid)));

        QImage img150 = SkinRenderer::instance().renderSkinPreview(1085, 599);
        QVERIFY(img150.save(QString("docs/reverse-engineering/evidence/theme_%1_1085x599_150dpi.png").arg(tid)));
    }
}

QTEST_MAIN(ThemeManagerTest)
#include "test_theme_manager.moc"
