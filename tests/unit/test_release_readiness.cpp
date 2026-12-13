#include <QTest>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QCoreApplication>
#include <QThread>
#include <atomic>

#include "core/Constants.h"
#include "core/Version.h"
#include "core/AppPaths.h"
#include "application/SingleInstanceGuard.h"
#include "theme/ThemeManager.h"
#include "settings/SettingsManager.h"

using namespace Jonaki;

class ReleaseReadinessTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    // 1. Versioning
    void testVersionConsistency();

    // 2. AppPaths & Portable Mode
    void testAppPathsStandardMode();
    void testAppPathsPortableFlagMode();
    void testAppPathsPortableIniMode();
    void testAppPathsLiveOverride();

    // 3. Theme Discovery without Hardcoded Path
    void testThemeDiscoveryWithoutHardcodedPath();
    void testUserThemesDiscovery();

    // 4. Single-Instance IPC & Persistence
    void testSingleInstancePrimaryAndSecondary();
    void testSingleInstanceEmptyArgsForwarding();
    void testSingleInstanceStaleSocketRecovery();
    void testSingleInstanceBypassRules();
    void testThemePersistenceUsesAppPaths();
};

void ReleaseReadinessTest::initTestCase() {
    SettingsManager::instance().resetToDefaults();
    QCoreApplication::setApplicationVersion(QString::fromUtf8(APP_VERSION.data()));
}

void ReleaseReadinessTest::cleanupTestCase() {
    AppPaths::clearAppDirOverride();
}

void ReleaseReadinessTest::testVersionConsistency() {
    // Verify C++ Constants match Version.h definitions
    QCOMPARE(QString::fromUtf8(APP_VERSION.data()), QString(JONAKI_VERSION_STRING));
    QCOMPARE(QString::fromUtf8(APP_VERSION.data()), QString("0.1.2"));
    QCOMPARE(JONAKI_VERSION_MAJOR, 0);
    QCOMPARE(JONAKI_VERSION_MINOR, 1);
    QCOMPARE(JONAKI_VERSION_PATCH, 2);

    // Verify git commit is detected and non-empty
    QString gitCommit = QString::fromUtf8(GIT_COMMIT.data());
    QVERIFY(!gitCommit.isEmpty());
    QVERIFY(gitCommit != "0");

    // Verify QCoreApplication version matches
    QCOMPARE(QCoreApplication::applicationVersion(), QString("0.1.2"));
}

void ReleaseReadinessTest::testAppPathsStandardMode() {
    QTemporaryDir tempAppDir;
    QVERIFY(tempAppDir.isValid());
    QString appDir = tempAppDir.path();

    QTemporaryDir tempStdDir;
    QVERIFY(tempStdDir.isValid());
    QString stdDir = tempStdDir.path();

    // In a directory without portable.flag or JonakiPlayer.ini, isPortable should be false
    QCOMPARE(AppPaths::resolveIsPortable(appDir), false);
    QCOMPARE(AppPaths::resolveAppDataDir(appDir, stdDir), stdDir);
    QCOMPARE(AppPaths::resolveConfigFilePath(appDir, stdDir), stdDir + "/JonakiPlayer.ini");
    QCOMPARE(AppPaths::resolveLogFilePath(appDir, stdDir), stdDir + "/JonakiPlayer.log");
    QCOMPARE(AppPaths::resolveResumeDbPath(appDir, stdDir), stdDir + "/MediaInfo.sdb");
    QCOMPARE(AppPaths::resolveUserThemesDir(appDir, stdDir), stdDir + "/themes");
}

void ReleaseReadinessTest::testAppPathsPortableFlagMode() {
    QTemporaryDir tempAppDir;
    QVERIFY(tempAppDir.isValid());
    QString appDir = tempAppDir.path();

    QTemporaryDir tempStdDir;
    QVERIFY(tempStdDir.isValid());
    QString stdDir = tempStdDir.path();

    // Create portable.flag marker
    QFile flagFile(appDir + "/portable.flag");
    QVERIFY(flagFile.open(QIODevice::WriteOnly));
    flagFile.write("portable\n");
    flagFile.close();

    QCOMPARE(AppPaths::resolveIsPortable(appDir), true);
    QString expectedBase = appDir + "/data";
    QCOMPARE(AppPaths::resolveAppDataDir(appDir, stdDir), expectedBase);
    QCOMPARE(AppPaths::resolveConfigFilePath(appDir, stdDir), expectedBase + "/JonakiPlayer.ini");
    QCOMPARE(AppPaths::resolveLogFilePath(appDir, stdDir), expectedBase + "/JonakiPlayer.log");
    QCOMPARE(AppPaths::resolveResumeDbPath(appDir, stdDir), expectedBase + "/MediaInfo.sdb");
    QCOMPARE(AppPaths::resolveUserThemesDir(appDir, stdDir), expectedBase + "/themes");
}

void ReleaseReadinessTest::testAppPathsPortableIniMode() {
    QTemporaryDir tempAppDir;
    QVERIFY(tempAppDir.isValid());
    QString appDir = tempAppDir.path();

    QTemporaryDir tempStdDir;
    QVERIFY(tempStdDir.isValid());
    QString stdDir = tempStdDir.path();

    // Create local JonakiPlayer.ini without portable.flag
    QFile iniFile(appDir + "/JonakiPlayer.ini");
    QVERIFY(iniFile.open(QIODevice::WriteOnly));
    iniFile.write("[General]\nTheme=default_dark\n");
    iniFile.close();

    QCOMPARE(AppPaths::resolveIsPortable(appDir), true);
    // When portable.flag is absent but INI is present, base writable directory is appDir directly
    QCOMPARE(AppPaths::resolveAppDataDir(appDir, stdDir), appDir);
    QCOMPARE(AppPaths::resolveConfigFilePath(appDir, stdDir), appDir + "/JonakiPlayer.ini");
    QCOMPARE(AppPaths::resolveLogFilePath(appDir, stdDir), appDir + "/JonakiPlayer.log");
    QCOMPARE(AppPaths::resolveResumeDbPath(appDir, stdDir), appDir + "/MediaInfo.sdb");
    QCOMPARE(AppPaths::resolveUserThemesDir(appDir, stdDir), appDir + "/themes");
}

void ReleaseReadinessTest::testAppPathsLiveOverride() {
    QTemporaryDir tempAppDir;
    QVERIFY(tempAppDir.isValid());
    QString appDir = tempAppDir.path();

    // Put a portable.flag in the override directory
    QFile flagFile(appDir + "/portable.flag");
    QVERIFY(flagFile.open(QIODevice::WriteOnly));
    flagFile.close();

    AppPaths::setAppDirOverride(appDir);
    QVERIFY(AppPaths::isPortableMode());

    QString dataDir = AppPaths::appDataDir();
    QCOMPARE(dataDir, appDir + "/data");
    QVERIFY(QDir(dataDir).exists());

    QCOMPARE(AppPaths::configFilePath(), appDir + "/data/JonakiPlayer.ini");
    QCOMPARE(AppPaths::logFilePath(), appDir + "/data/JonakiPlayer.log");
    QCOMPARE(AppPaths::resumeDbPath(), appDir + "/data/MediaInfo.sdb");
    QCOMPARE(AppPaths::userThemesDir(), appDir + "/data/themes");

    AppPaths::clearAppDirOverride();
}

void ReleaseReadinessTest::testThemeDiscoveryWithoutHardcodedPath() {
    ThemeManager& tm = ThemeManager::instance();
    tm.scanThemes();

    const auto& themes = tm.availableThemes();
    QVERIFY(themes.size() >= 3);

    QStringList ids;
    for (const auto& manifest : themes) {
        ids.append(manifest.id);
    }

    QVERIFY(ids.contains("default_dark"));
    QVERIFY(ids.contains("classic_navy"));
    QVERIFY(ids.contains("clean_light"));
}

void ReleaseReadinessTest::testUserThemesDiscovery() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // Create a mock user theme directory
    QString themeDir = tempDir.path() + "/my_custom_theme";
    QDir().mkpath(themeDir);

    QFile jsonFile(themeDir + "/theme.json");
    QVERIFY(jsonFile.open(QIODevice::WriteOnly));
    QString jsonContent = R"({
        "schemaVersion": "1.0",
        "id": "my_custom_theme",
        "name": "Custom User Theme",
        "author": "Test Author",
        "version": "1.0.0",
        "palette": {
            "windowBackground": "#121212",
            "titleBarBackground": "#1e1e1e",
            "bottomControlBackground": "#1e1e1e",
            "primaryText": "#ffffff",
            "secondaryText": "#aaaaaa",
            "accentColor": "#0078d4"
        }
    })";
    jsonFile.write(jsonContent.toUtf8());
    jsonFile.close();

    ThemeManager& tm = ThemeManager::instance();
    tm.addSearchPath(tempDir.path());
    tm.scanThemes();

    bool foundCustom = false;
    for (const auto& manifest : tm.availableThemes()) {
        if (manifest.id == "my_custom_theme") {
            foundCustom = true;
            QCOMPARE(manifest.name, QString("Custom User Theme"));
            break;
        }
    }
    QVERIFY(foundCustom);
}

void ReleaseReadinessTest::testSingleInstancePrimaryAndSecondary() {
    QString testServerName = QString("Jonaki_Test_IPC_%1_%2")
                                 .arg(QCoreApplication::applicationPid())
                                 .arg(QDateTime::currentMSecsSinceEpoch());

    SingleInstanceGuard primary(testServerName);
    QVERIFY(primary.tryAcquire(QStringList{}));

    QSignalSpy spy(&primary, &SingleInstanceGuard::argumentsReceived);

    // Launch secondary instance on concurrent thread to simulate secondary process
    QStringList forwardedArgs = {"video_test.mp4", "--hwdec", "d3d11va"};
    std::atomic<bool> secondaryAcquired{true};

    QThread* thread = QThread::create([&]() {
        SingleInstanceGuard secondary(testServerName);
        secondaryAcquired = secondary.tryAcquire(forwardedArgs);
    });
    thread->start();

    // Primary processes events and receives forwarded arguments
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);

    thread->wait();
    delete thread;

    QCOMPARE(secondaryAcquired.load(), false);

    QList<QVariant> argsList = spy.takeFirst();
    QStringList received = argsList.at(0).toStringList();
    QCOMPARE(received, forwardedArgs);

    primary.release();
}

void ReleaseReadinessTest::testSingleInstanceStaleSocketRecovery() {
    QString testServerName = QString("Jonaki_Test_Stale_%1_%2")
                                 .arg(QCoreApplication::applicationPid())
                                 .arg(QDateTime::currentMSecsSinceEpoch());

    // First primary instance acquires and then releases cleanly
    {
        SingleInstanceGuard primary(testServerName);
        QVERIFY(primary.tryAcquire(QStringList{}));
    }

    // New instance should successfully acquire the same server name without deadlocking or failing
    SingleInstanceGuard newPrimary(testServerName);
    QVERIFY(newPrimary.tryAcquire(QStringList{}));
    newPrimary.release();
}

void ReleaseReadinessTest::testSingleInstanceBypassRules() {
    QByteArray originalQpa = qgetenv("QT_QPA_PLATFORM");
    qunsetenv("QT_QPA_PLATFORM");

    // Bypass conditions
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"--new-instance"}));
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"video.mp4", "--new-instance"}));
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"--version"}));
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"-v"}));
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"--telemetry-file", "telemetry.csv"}));
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"--exit-after", "10"}));

    // Normal non-bypassed launch
    QVERIFY(!SingleInstanceGuard::shouldBypass(QStringList{"video.mp4"}));
    QVERIFY(!SingleInstanceGuard::shouldBypass(QStringList{"video.mp4", "--start-muted"}));

    // Environmental bypass
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QVERIFY(SingleInstanceGuard::shouldBypass(QStringList{"video.mp4"}));

    // Restore original QPA
    if (!originalQpa.isEmpty()) {
        qputenv("QT_QPA_PLATFORM", originalQpa);
    } else {
        qunsetenv("QT_QPA_PLATFORM");
    }
}

void ReleaseReadinessTest::testSingleInstanceEmptyArgsForwarding() {
    QString testServerName = QString("Jonaki_Test_Empty_%1_%2")
                                 .arg(QCoreApplication::applicationPid())
                                 .arg(QDateTime::currentMSecsSinceEpoch());

    SingleInstanceGuard primary(testServerName);
    QVERIFY(primary.tryAcquire(QStringList{}));
    QSignalSpy spy(&primary, &SingleInstanceGuard::argumentsReceived);

    std::atomic<bool> secondaryAcquired{true};
    QThread* thread = QThread::create([&]() {
        SingleInstanceGuard secondary(testServerName);
        secondaryAcquired = secondary.tryAcquire(QStringList{});
    });
    thread->start();

    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 2000);
    thread->wait();
    delete thread;

    QCOMPARE(secondaryAcquired.load(), false);
    QCOMPARE(spy.takeFirst().at(0).toStringList(), QStringList{});
    primary.release();
}

void ReleaseReadinessTest::testThemePersistenceUsesAppPaths() {
    QTemporaryDir tempAppDir;
    QVERIFY(tempAppDir.isValid());
    QFile flagFile(tempAppDir.filePath("portable.flag"));
    QVERIFY(flagFile.open(QIODevice::WriteOnly));
    flagFile.close();

    AppPaths::setAppDirOverride(tempAppDir.path());
    ThemeManager& tm = ThemeManager::instance();
    tm.scanThemes();
    QString err;
    QVERIFY2(tm.applyTheme("classic_navy", &err), qPrintable(err));
    QVERIFY(QFile::exists(AppPaths::configFilePath()));

    auto& sm = SettingsManager::instance();
    sm.resetToDefaults();
    QVERIFY(sm.loadFromFile(AppPaths::configFilePath().toStdString()));
    QCOMPARE(QString::fromStdString(sm.getString("General", "Theme", "")), QString("classic_navy"));

    tm.applyTheme("default_dark");
    AppPaths::clearAppDirOverride();
}

QTEST_MAIN(ReleaseReadinessTest)
#include "test_release_readiness.moc"
