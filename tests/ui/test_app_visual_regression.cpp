#include <QTest>
#include <QDir>
#include <QImage>
#include <memory>

#include "ui/MainWindow.h"
#include "ui/TitleBarWidget.h"
#include "ui/BottomControlBar.h"
#include "ui/PreferencesDialog.h"
#include "ui/OpenUrlDialog.h"
#include "ui/ContextMenuBuilder.h"
#include "ui/PlayPauseOverlayWidget.h"
#include "playback/MpvPlaybackEngine.h"
#include "playlist/PlaylistController.h"
#include "theme/ThemeManager.h"
#include "settings/SettingsManager.h"

using namespace Jonaki;

class AppVisualRegressionTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testMainWindowVisualRegression();
    void testPreferencesVisualRegression();
    void testPreferencesPagesThemed();
    void testOpenUrlVisualRegression();
    void testContextMenuVisualRegression();
    void testThemeSwitchingDuringPlayback();
    void testPlayPauseOverlayThemed();
    void testLiveControlBarSpriteFidelity();
};

void AppVisualRegressionTest::initTestCase() {
    SettingsManager::instance().resetToDefaults();
    ThemeManager::instance().initialize("default_dark");
    QDir("docs/reverse-engineering/evidence").mkpath(".");
}

void AppVisualRegressionTest::testMainWindowVisualRegression() {
    QStringList themes = {"default_dark", "classic_navy", "clean_light"};

    for (const auto& th : themes) {
        QString err;
        QVERIFY2(ThemeManager::instance().applyTheme(th, &err), qPrintable(err));

        MainWindow w;
        w.show();

        // 1. Standard 723x399
        w.resize(723, 399);
        QCoreApplication::processEvents();
        QImage img723 = w.grab().toImage();
        QVERIFY(!img723.isNull());
        QVERIFY(img723.save(QString("docs/reverse-engineering/evidence/app_main_%1_723x399.png").arg(th)));

        // 2. Medium 1024x576
        w.resize(1024, 576);
        QCoreApplication::processEvents();
        QImage img1024 = w.grab().toImage();
        QVERIFY(!img1024.isNull());
        QVERIFY(img1024.save(QString("docs/reverse-engineering/evidence/app_main_%1_1024x576.png").arg(th)));

        // 3. High resolution 1366x768
        w.resize(1366, 768);
        QCoreApplication::processEvents();
        QImage img1366 = w.grab().toImage();
        QVERIFY(!img1366.isNull());
        QVERIFY(img1366.save(QString("docs/reverse-engineering/evidence/app_main_%1_1366x768.png").arg(th)));

        // 4. Playlist Drawer Open
        w.togglePlaylist();
        QCoreApplication::processEvents();
        QImage imgPlaylist = w.grab().toImage();
        QVERIFY(!imgPlaylist.isNull());
        QVERIFY(imgPlaylist.save(QString("docs/reverse-engineering/evidence/app_playlist_open_%1.png").arg(th)));

        w.hide();
    }
}

void AppVisualRegressionTest::testPreferencesVisualRegression() {
    QStringList themes = {"default_dark", "classic_navy", "clean_light"};

    for (const auto& th : themes) {
        QString err;
        QVERIFY2(ThemeManager::instance().applyTheme(th, &err), qPrintable(err));

        PreferencesDialog dlg;
        dlg.selectCategoryAndSubPage(0, 6); // General -> Skin & Visual Theme
        dlg.resize(751, 564);
        dlg.show();
        QCoreApplication::processEvents();

        QImage img = dlg.grab().toImage();
        QVERIFY(!img.isNull());
        QVERIFY(img.save(QString("docs/reverse-engineering/evidence/app_preferences_%1.png").arg(th)));
        dlg.hide();
    }
}

void AppVisualRegressionTest::testOpenUrlVisualRegression() {
    QStringList themes = {"default_dark", "classic_navy", "clean_light"};

    for (const auto& th : themes) {
        QString err;
        QVERIFY2(ThemeManager::instance().applyTheme(th, &err), qPrintable(err));

        OpenUrlDialog dlg;
        dlg.resize(480, 220);
        dlg.show();
        QCoreApplication::processEvents();

        QImage img = dlg.grab().toImage();
        QVERIFY(!img.isNull());
        QVERIFY(img.save(QString("docs/reverse-engineering/evidence/app_open_url_%1.png").arg(th)));
        dlg.hide();
    }
}

void AppVisualRegressionTest::testContextMenuVisualRegression() {
    QStringList themes = {"default_dark", "classic_navy", "clean_light"};

    for (const auto& th : themes) {
        QString err;
        QVERIFY2(ThemeManager::instance().applyTheme(th, &err), qPrintable(err));

        MainWindow w;

        auto menu = ContextMenuBuilder::buildMenu(&w);
        menu->show();
        QCoreApplication::processEvents();

        QImage img = menu->grab().toImage();
        QVERIFY(!img.isNull());
        QVERIFY(img.save(QString("docs/reverse-engineering/evidence/app_context_menu_%1.png").arg(th)));
        menu->hide();
    }
}

void AppVisualRegressionTest::testPreferencesPagesThemed() {
    PreferencesDialog dlg;
    dlg.resize(751, 564);
    dlg.show();

    // Cycle through categories 0 to 5
    for (int cat = 0; cat < 6; ++cat) {
        dlg.selectCategoryAndSubPage(cat, 0);
        QCoreApplication::processEvents();
        QImage img = dlg.grab().toImage();
        QVERIFY(!img.isNull());
        QVERIFY(img.save(QString("docs/reverse-engineering/evidence/app_pref_cat%1.png").arg(cat)));
    }
    dlg.hide();
}

void AppVisualRegressionTest::testThemeSwitchingDuringPlayback() {
    MainWindow w;
    w.show();

    // 1. Establish simulated active playback state
    w.engine()->setSpeed(1.25);
    w.engine()->setSubtitleDelay(0.35);
    w.engine()->setLoopPointA(2.5);
    w.engine()->setLoopPointB(7.5);
    w.engine()->setHwdecProfile("auto-safe");
    w.engine()->showOsdMessage("Testing OSD Active", 3000);

    w.playlistController()->addPath("C:/test1.mp4");
    w.playlistController()->addPath("C:/test2.mp4");
    w.playlistController()->addPath("C:/test3.mp4");

    int countBefore = w.playlistController()->model()->rowCount();
    QCOMPARE(countBefore, 3);
    double speedBefore = w.engine()->getSpeed();
    double subDelayBefore = w.engine()->getSubtitleDelay();
    double loopABefore = w.engine()->getLoopPointA();
    double loopBBefore = w.engine()->getLoopPointB();
    std::string hwdecBefore = w.engine()->getRequestedHwdecProfile();

    // 2. Switch theme to classic_navy while playlist is open
    w.togglePlaylist();
    QVERIFY(ThemeManager::instance().applyTheme("classic_navy"));
    QCoreApplication::processEvents();

    // Verify invariants preserved
    QCOMPARE(w.engine()->getSpeed(), speedBefore);
    QCOMPARE(w.engine()->getSubtitleDelay(), subDelayBefore);
    QCOMPARE(w.engine()->getLoopPointA(), loopABefore);
    QCOMPARE(w.engine()->getLoopPointB(), loopBBefore);
    QCOMPARE(w.engine()->getRequestedHwdecProfile(), hwdecBefore);
    QCOMPARE(w.playlistController()->model()->rowCount(), countBefore);

    // 3. Switch to clean_light while paused / fullscreen
    w.engine()->pause();
    w.showFullScreen();
    QCoreApplication::processEvents();
    QVERIFY(w.isFullScreen());

    QVERIFY(ThemeManager::instance().applyTheme("clean_light"));
    QCoreApplication::processEvents();

    // Invariants preserved
    QCOMPARE(w.engine()->getSpeed(), speedBefore);
    QCOMPARE(w.engine()->getSubtitleDelay(), subDelayBefore);
    QCOMPARE(w.engine()->getLoopPointA(), loopABefore);
    QCOMPARE(w.engine()->getLoopPointB(), loopBBefore);
    QCOMPARE(w.engine()->getRequestedHwdecProfile(), hwdecBefore);
    QCOMPARE(w.playlistController()->model()->rowCount(), countBefore);
    QVERIFY(w.isFullScreen());

    // 4. Return to normal and default_dark
    w.showNormal();
    QVERIFY(ThemeManager::instance().applyTheme("default_dark"));
    QCoreApplication::processEvents();

    QCOMPARE(w.engine()->getSpeed(), speedBefore);
    QCOMPARE(w.engine()->getSubtitleDelay(), subDelayBefore);
    QCOMPARE(w.engine()->getLoopPointA(), loopABefore);
    QCOMPARE(w.engine()->getLoopPointB(), loopBBefore);
    QCOMPARE(w.engine()->getRequestedHwdecProfile(), hwdecBefore);
    QCOMPARE(w.playlistController()->model()->rowCount(), countBefore);

    w.hide();
}

void AppVisualRegressionTest::testPlayPauseOverlayThemed() {
    QWidget parent;
    parent.resize(400, 300);
    PlayPauseOverlayWidget overlay(&parent);
    overlay.show();

    // Trigger Play animation under classic_navy
    ThemeManager::instance().applyTheme("classic_navy");
    overlay.triggerPlay();
    QCoreApplication::processEvents();
    QImage imgPlay = overlay.grab().toImage();
    QVERIFY(!imgPlay.isNull());

    // Trigger Pause animation under clean_light
    ThemeManager::instance().applyTheme("clean_light");
    overlay.triggerPause();
    QCoreApplication::processEvents();
    QImage imgPause = overlay.grab().toImage();
    QVERIFY(!imgPause.isNull());
}

void AppVisualRegressionTest::testLiveControlBarSpriteFidelity() {
    MainWindow w;
    w.show();
    QCoreApplication::processEvents();

    // Verify TitleBar buttons have sprites
    TitleBarWidget* titleBar = w.titleBar();
    QVERIFY(titleBar != nullptr);
    QVERIFY(titleBar->minButton()->hasSprites());
    QVERIFY(titleBar->maxButton()->hasSprites());
    QVERIFY(titleBar->closeButton()->hasSprites());
    QVERIFY(titleBar->pinButton()->hasSprites());

    // Verify BottomControlBar buttons have sprites
    BottomControlBar* controlBar = w.controlBar();
    QVERIFY(controlBar != nullptr);
    QVERIFY(controlBar->playButton()->hasSprites());
    QVERIFY(controlBar->pauseButton()->hasSprites());
    QVERIFY(controlBar->stopButton()->hasSprites());
    QVERIFY(controlBar->prevButton()->hasSprites());
    QVERIFY(controlBar->nextButton()->hasSprites());
    QVERIFY(controlBar->openButton()->hasSprites());
    QVERIFY(controlBar->playlistButton()->hasSprites());

    w.hide();
}

QTEST_MAIN(AppVisualRegressionTest)
#include "test_app_visual_regression.moc"
