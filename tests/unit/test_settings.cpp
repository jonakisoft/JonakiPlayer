#include <QTest>
#include "../../src/settings/SettingsManager.h"
#include "../../src/settings/SettingsTransaction.h"
#include <QDir>
#include <QFile>

class TestSettings : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        Jonaki::SettingsManager::instance().resetToDefaults();
    }

    void testDefaultValues() {
        auto& mgr = Jonaki::SettingsManager::instance();
        QCOMPARE(mgr.getInt("Window", "Width"), 960);
        QCOMPARE(mgr.getInt("Window", "Height"), 540);
        QCOMPARE(mgr.getInt("Playback", "Volume"), 100);
        QCOMPARE(mgr.getBool("Playback", "Mute"), false);
        QCOMPARE(mgr.getDouble("Playback", "Speed"), 1.0);
        QCOMPARE(mgr.getString("Video", "AspectRatio"), "Default");
    }

    void testSetAndGet() {
        auto& mgr = Jonaki::SettingsManager::instance();
        mgr.setInt("Custom", "TestInt", 42);
        mgr.setBool("Custom", "TestBool", true);
        mgr.setDouble("Custom", "TestDouble", 3.14159);
        mgr.setString("Custom", "TestString", "PotPlayer Parity");

        QCOMPARE(mgr.getInt("Custom", "TestInt"), 42);
        QCOMPARE(mgr.getBool("Custom", "TestBool"), true);
        QCOMPARE(mgr.getDouble("Custom", "TestDouble"), 3.14159);
        QCOMPARE(mgr.getString("Custom", "TestString"), "PotPlayer Parity");
    }

    void testSaveAndLoad() {
        auto& mgr = Jonaki::SettingsManager::instance();
        QString tempPath = QDir::temp().filePath("jonaki_settings_test.ini");
        std::string stdPath = tempPath.toStdString();

        mgr.setInt("SavedSection", "KeyA", 1234);
        mgr.setString("SavedSection", "KeyB", "TestVal");

        bool saved = mgr.saveToFile(stdPath);
        QVERIFY(saved);
        QVERIFY(QFile::exists(tempPath));

        // Reset to defaults and verify keys are gone
        mgr.resetToDefaults();
        QCOMPARE(mgr.getInt("SavedSection", "KeyA", -1), -1);

        // Load back
        bool loaded = mgr.loadFromFile(stdPath);
        QVERIFY(loaded);
        QCOMPARE(mgr.getInt("SavedSection", "KeyA"), 1234);
        QCOMPARE(mgr.getString("SavedSection", "KeyB"), "TestVal");

        QFile::remove(tempPath);
    }

    void testZeroAndOneIntRoundTrip() {
        auto& mgr = Jonaki::SettingsManager::instance();
        QString tempPath = QDir::temp().filePath("jonaki_settings_int_bool_test.ini");
        std::string stdPath = tempPath.toStdString();

        mgr.setInt("Playback", "RepeatMode", 1);
        mgr.setInt("Window", "OnTop", 0);
        QVERIFY(mgr.saveToFile(stdPath));

        mgr.resetToDefaults();
        mgr.setInt("Playback", "RepeatMode", 2);
        mgr.setInt("Window", "OnTop", 2);

        QVERIFY(mgr.loadFromFile(stdPath));
        QCOMPARE(mgr.getInt("Playback", "RepeatMode", -1), 1);
        QCOMPARE(mgr.getInt("Window", "OnTop", -1), 0);

        QFile::remove(tempPath);
    }

    void testNumericStringHotkeyRoundTrip() {
        auto& mgr = Jonaki::SettingsManager::instance();
        QString tempPath = QDir::temp().filePath("jonaki_settings_numeric_str_test.ini");
        std::string stdPath = tempPath.toStdString();

        mgr.setString("Hotkeys", "window.custom_size", "0");
        mgr.setString("Hotkeys", "window.scale_05x", "1");
        mgr.setString("Hotkeys", "window.max_size", "5");
        mgr.setString("Hotkeys", "window.fit_aspect", "8");
        QVERIFY(mgr.saveToFile(stdPath));

        mgr.resetToDefaults();
        QVERIFY(mgr.loadFromFile(stdPath));
        QCOMPARE(mgr.getString("Hotkeys", "window.custom_size", "bad"), std::string("0"));
        QCOMPARE(mgr.getString("Hotkeys", "window.scale_05x", "bad"), std::string("1"));
        QCOMPARE(mgr.getString("Hotkeys", "window.max_size", "bad"), std::string("5"));
        QCOMPARE(mgr.getString("Hotkeys", "window.fit_aspect", "bad"), std::string("8"));

        QFile::remove(tempPath);
    }

    void testUtf8PathAndSnapshotAll() {
        auto& mgr = Jonaki::SettingsManager::instance();
        QString utf8Name = QString::fromUtf8("jonaki_\xE0\xA6\x9C\xE0\xA7\x8B\xE0\xA6\xA8\xE0\xA6\xBE\xE0\xA6\x95\xE0\xA6\xBF.ini");
        QString tempPath = QDir::temp().filePath(utf8Name);

        mgr.setString("UnicodeSection", "Label", "Jonaki");
        mgr.setBool("UnicodeSection", "Flag", true);
        const auto snap = mgr.snapshotAll();
        QVERIFY(snap.find("UnicodeSection/Label") != snap.end());

        QVERIFY(mgr.saveToFile(tempPath.toUtf8().toStdString()));
        mgr.resetToDefaults();
        QCOMPARE(mgr.getString("UnicodeSection", "Label", ""), std::string(""));

        QVERIFY(mgr.loadFromFile(tempPath.toUtf8().toStdString()));
        QCOMPARE(mgr.getString("UnicodeSection", "Label", ""), std::string("Jonaki"));
        QCOMPARE(mgr.getBool("UnicodeSection", "Flag", false), true);
        QFile::remove(tempPath);
    }

    void testSubtitleAndPlaybackDefaultsPresent() {
        auto& mgr = Jonaki::SettingsManager::instance();
        mgr.resetToDefaults();
        QCOMPARE(mgr.getString("Subtitles", "FontColor", ""), std::string("#FFFFFFFF"));
        QCOMPARE(mgr.getInt("Subtitles", "BorderSize", -1), 2);
        QCOMPARE(mgr.getBool("Subtitles", "Bold", true), false);
        QCOMPARE(mgr.getInt("Subtitles", "VerticalMargin", -1), 90);
        QCOMPARE(mgr.getInt("Subtitles", "SecondaryPos", -1), 5);
        QCOMPARE(mgr.getInt("Playback", "FinishAction", -1), 0);
        QCOMPARE(mgr.getBool("Playlist", "AutoHide", true), false);
        QCOMPARE(mgr.getBool("Playback", "KeepAudioSync", true), false);
        QCOMPARE(mgr.getBool("Playback", "KeepSubSync", true), false);
        QCOMPARE(mgr.getBool("Playback", "RecursiveFolderAdd", false), true);
        QCOMPARE(mgr.getDouble("Playback", "SpeedStep", -1.0), 0.1);
        QCOMPARE(mgr.getString("Audio", "NormMethod", ""), std::string("dynaudnorm"));
        QCOMPARE(mgr.getString("Video", "DeinterlaceMethod", ""), std::string("Auto (Default)"));
        QCOMPARE(mgr.getString("General", "Theme", ""), std::string("default_dark"));
        QCOMPARE(mgr.getString("Video", "ExtendCropPreset", ""), std::string("Off"));
        QCOMPARE(mgr.getInt("Video", "CropTop", -1), 0);
        QCOMPARE(mgr.getBool("Video", "CropExtendMode", true), false);
        QCOMPARE(mgr.getBool("Audio", "PitchCorrection", false), true);
        QCOMPARE(mgr.getString("Capture", "FilenameTemplate", ""), std::string("%title%_%date%_%time%"));
        QCOMPARE(mgr.getBool("Playback", "RestoreLastPlaylist", false), true);
        QCOMPARE(mgr.getBool("Logo", "RandomOnLoad", true), false);
        QCOMPARE(mgr.getString("Logo", "CustomBgColor", "x"), std::string(""));
        QCOMPARE(mgr.getBool("Skin", "TouchMode", true), false);
    }

    void testSchemaPreservationAndTransactionConsistency() {
        auto& mgr = Jonaki::SettingsManager::instance();
        mgr.resetToDefaults();
        mgr.setInt("Window", "OnTop", 1);
        mgr.setInt("Playback", "RepeatMode", 0);
        mgr.setString("Hotkeys", "window.custom_size", "0");
        mgr.setString("Hotkeys", "window.scale_05x", "1");

        QString tempPath = QDir::temp().filePath("jonaki_schema_pres_test.ini");
        QVERIFY(mgr.saveToFile(tempPath.toStdString()));

        mgr.resetToDefaults();
        QVERIFY(mgr.loadFromFile(tempPath.toStdString()));

        auto onTopVal = mgr.getValue("Window", "OnTop", -1);
        QVERIFY(std::holds_alternative<int>(onTopVal));
        QCOMPARE(std::get<int>(onTopVal), 1);

        auto hkZero = mgr.getValue("Hotkeys", "window.custom_size", std::string(""));
        QVERIFY(std::holds_alternative<std::string>(hkZero));
        QCOMPARE(std::get<std::string>(hkZero), std::string("0"));

        Jonaki::SettingsTransaction tx(mgr);
        QCOMPARE(tx.getInt("Window", "OnTop", -1), 1);
        tx.setInt("Window", "OnTop", 1);
        QVERIFY(!tx.isKeyDirty("Window", "OnTop"));

        tx.setBool("Playback", "Mute", false);
        QVERIFY(!tx.isKeyDirty("Playback", "Mute"));

        QCOMPARE(tx.getString("Hotkeys", "window.scale_05x", ""), std::string("1"));
        QFile::remove(tempPath);
    }
};

QTEST_MAIN(TestSettings)
#include "test_settings.moc"
