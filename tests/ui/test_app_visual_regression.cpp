#include <QTest>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QBuffer>
#include <QTemporaryDir>
#include <QEnterEvent>
#include <QKeyEvent>
#include <memory>
#include <functional>
#include <zlib.h>

#include "ui/MainWindow.h"
#include "ui/TitleBarWidget.h"
#include "ui/BottomControlBar.h"
#include "ui/PreferencesDialog.h"
#include "ui/ControlBoxDialog.h"
#include "ui/PlaylistDrawer.h"
#include "ui/OpenUrlDialog.h"
#include "ui/JumpToTimeDialog.h"
#include "ui/MediaInfoDialog.h"
#include "ui/FilterManagerDialog.h"
#include "ui/SubtitleBrowserDialog.h"
#include "ui/ExtendCropDialog.h"
#include "ui/FileNavigatorDialog.h"
#include "ui/FrameCaptureHelper.h"
#include "ui/PotPlayerSkinCompiler.h"
#include "ui/PaletteSampler.h"
#include "ui/preferences/AudioPreferencesPage.h"
#include "ui/SkinParser.h"
#include "ui/ContextMenuBuilder.h"
#include "settings/SettingsTransaction.h"
#include <QPushButton>
#include <QComboBox>
#include <QAbstractItemView>
#include "audio/AudioPresets.h"
#include "playlist/BookmarkManager.h"
#include "input/ActionManager.h"
#include "network/UrlValidator.h"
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
    void testSyntheticDsfToLiveWindowPipeline();
    void testMainWindowShortcutsAndWiring();
    void testPotPlayerGapParityFeatures();
    void testRound7GapClosureRegression();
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

    // Verify BottomControlBar buttons have sprites and paint valid pixel artwork
    BottomControlBar* controlBar = w.controlBar();
    QVERIFY(controlBar != nullptr);
    QVERIFY(controlBar->playButton()->hasSprites());
    QVERIFY(controlBar->pauseButton()->hasSprites());
    QVERIFY(controlBar->stopButton()->hasSprites());
    QVERIFY(controlBar->prevButton()->hasSprites());
    QVERIFY(controlBar->nextButton()->hasSprites());
    QVERIFY(controlBar->openButton()->hasSprites());
    QVERIFY(controlBar->playlistButton()->hasSprites());

    // Verify actual painted sprite pixels on live playButton under active theme
    QImage playImg = controlBar->playButton()->grab().toImage();
    QVERIFY(!playImg.isNull());
    QColor playCenterCol = playImg.pixelColor(controlBar->playButton()->width() / 2, controlBar->playButton()->height() / 2);
    QVERIFY2(playCenterCol.alpha() > 180, "Live play button must paint an opaque sprite glyph");

    w.hide();
}

namespace {

struct TestZipEntry {
    QString name;
    QByteArray data;
    TestZipEntry(QString n, QByteArray d) : name(std::move(n)), data(std::move(d)) {}
};

static QByteArray createSyntheticDsfZip(const QList<TestZipEntry>& files) {
    QByteArray zipBytes;
    QByteArray cdBytes;

    for (const auto& f : files) {
        QString name = f.name;
        QByteArray data = f.data;
        uint32_t uncompSize = static_cast<uint32_t>(data.size());

        QByteArray compData;
        uint16_t compMethod = 8;
        uint32_t crc = crc32(0L, reinterpret_cast<const Bytef*>(data.constData()), data.size());

        compData.resize(uncompSize + 128);
        z_stream strm{};
        strm.zalloc = Z_NULL;
        strm.zfree = Z_NULL;
        strm.opaque = Z_NULL;
        strm.avail_in = uncompSize;
        strm.next_in = reinterpret_cast<Bytef*>(data.data());
        strm.avail_out = compData.size();
        strm.next_out = reinterpret_cast<Bytef*>(compData.data());

        deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
        deflate(&strm, Z_FINISH);
        deflateEnd(&strm);
        compData.resize(strm.total_out);

        uint32_t compSize = static_cast<uint32_t>(compData.size());
        uint32_t localHeaderOffset = static_cast<uint32_t>(zipBytes.size());
        QByteArray nameBytes = name.toUtf8();
        uint16_t nameLen = static_cast<uint16_t>(nameBytes.size());

        // Local header (30 bytes)
        QByteArray localHdr(30, 0);
        localHdr[0] = 0x50; localHdr[1] = 0x4B; localHdr[2] = 0x03; localHdr[3] = 0x04;
        localHdr[4] = 20; localHdr[5] = 0;
        localHdr[6] = 0; localHdr[7] = 0;
        localHdr[8] = static_cast<char>(compMethod & 0xFF);
        localHdr[9] = static_cast<char>((compMethod >> 8) & 0xFF);
        localHdr[14] = static_cast<char>(crc & 0xFF);
        localHdr[15] = static_cast<char>((crc >> 8) & 0xFF);
        localHdr[16] = static_cast<char>((crc >> 16) & 0xFF);
        localHdr[17] = static_cast<char>((crc >> 24) & 0xFF);
        localHdr[18] = static_cast<char>(compSize & 0xFF);
        localHdr[19] = static_cast<char>((compSize >> 8) & 0xFF);
        localHdr[20] = static_cast<char>((compSize >> 16) & 0xFF);
        localHdr[21] = static_cast<char>((compSize >> 24) & 0xFF);
        localHdr[22] = static_cast<char>(uncompSize & 0xFF);
        localHdr[23] = static_cast<char>((uncompSize >> 8) & 0xFF);
        localHdr[24] = static_cast<char>((uncompSize >> 16) & 0xFF);
        localHdr[25] = static_cast<char>((uncompSize >> 24) & 0xFF);
        localHdr[26] = static_cast<char>(nameLen & 0xFF);
        localHdr[27] = static_cast<char>((nameLen >> 8) & 0xFF);

        zipBytes.append(localHdr);
        zipBytes.append(nameBytes);
        zipBytes.append(compData);

        // Central Directory Header (46 bytes)
        QByteArray cdHdr(46, 0);
        cdHdr[0] = 0x50; cdHdr[1] = 0x4B; cdHdr[2] = 0x01; cdHdr[3] = 0x02;
        cdHdr[4] = 20; cdHdr[5] = 0;
        cdHdr[6] = 20; cdHdr[7] = 0;
        cdHdr[8] = 0; cdHdr[9] = 0;
        cdHdr[10] = static_cast<char>(compMethod & 0xFF);
        cdHdr[11] = static_cast<char>((compMethod >> 8) & 0xFF);
        cdHdr[16] = static_cast<char>(crc & 0xFF);
        cdHdr[17] = static_cast<char>((crc >> 8) & 0xFF);
        cdHdr[18] = static_cast<char>((crc >> 16) & 0xFF);
        cdHdr[19] = static_cast<char>((crc >> 24) & 0xFF);
        cdHdr[20] = static_cast<char>(compSize & 0xFF);
        cdHdr[21] = static_cast<char>((compSize >> 8) & 0xFF);
        cdHdr[22] = static_cast<char>((compSize >> 16) & 0xFF);
        cdHdr[23] = static_cast<char>((compSize >> 24) & 0xFF);
        cdHdr[24] = static_cast<char>(uncompSize & 0xFF);
        cdHdr[25] = static_cast<char>((uncompSize >> 8) & 0xFF);
        cdHdr[26] = static_cast<char>((uncompSize >> 16) & 0xFF);
        cdHdr[27] = static_cast<char>((uncompSize >> 24) & 0xFF);
        cdHdr[28] = static_cast<char>(nameLen & 0xFF);
        cdHdr[29] = static_cast<char>((nameLen >> 8) & 0xFF);
        cdHdr[42] = static_cast<char>(localHeaderOffset & 0xFF);
        cdHdr[43] = static_cast<char>((localHeaderOffset >> 8) & 0xFF);
        cdHdr[44] = static_cast<char>((localHeaderOffset >> 16) & 0xFF);
        cdHdr[45] = static_cast<char>((localHeaderOffset >> 24) & 0xFF);

        cdBytes.append(cdHdr);
        cdBytes.append(nameBytes);
    }

    uint32_t cdOffset = static_cast<uint32_t>(zipBytes.size());
    uint32_t cdSize = static_cast<uint32_t>(cdBytes.size());
    uint16_t totalEntries = static_cast<uint16_t>(files.size());

    zipBytes.append(cdBytes);

    // End of Central Directory (22 bytes)
    QByteArray eocd(22, 0);
    eocd[0] = 0x50; eocd[1] = 0x4B; eocd[2] = 0x05; eocd[3] = 0x06;
    eocd[8] = static_cast<char>(totalEntries & 0xFF);
    eocd[9] = static_cast<char>((totalEntries >> 8) & 0xFF);
    eocd[10] = static_cast<char>(totalEntries & 0xFF);
    eocd[11] = static_cast<char>((totalEntries >> 8) & 0xFF);
    eocd[12] = static_cast<char>(cdSize & 0xFF);
    eocd[13] = static_cast<char>((cdSize >> 8) & 0xFF);
    eocd[14] = static_cast<char>((cdSize >> 16) & 0xFF);
    eocd[15] = static_cast<char>((cdSize >> 24) & 0xFF);
    eocd[16] = static_cast<char>(cdOffset & 0xFF);
    eocd[17] = static_cast<char>((cdOffset >> 8) & 0xFF);
    eocd[18] = static_cast<char>((cdOffset >> 16) & 0xFF);
    eocd[19] = static_cast<char>((cdOffset >> 24) & 0xFF);

    zipBytes.append(eocd);
    return zipBytes;
}

} // namespace

void AppVisualRegressionTest::testSyntheticDsfToLiveWindowPipeline() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // 1. Minimal valid clean-room skin XML mapping CMD_PLAY and CMD_CLOSE
    QString xmlContent =
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<Skin Title=\"Synthetic Clean-Room DSF\" Author=\"Jonaki Verification\" Version=\"1.0\">\n"
        "  <Image File=\"Main.png\">\n"
        "    <Button CmdID=\"CMD_PLAY\" Left=\"10\" Top=\"10\" Width=\"41\" Height=\"36\" ImageLeft=\"0\" ImageTop=\"0\" ImageWidth=\"41\" ImageHeight=\"36\" />\n"
        "    <Button CmdID=\"CMD_CLOSE\" Left=\"100\" Top=\"5\" Width=\"16\" Height=\"16\" ImageLeft=\"0\" ImageTop=\"36\" ImageWidth=\"16\" ImageHeight=\"16\" />\n"
        "  </Image>\n"
        "</Skin>";

    // 2. Atlas with distinct identifiable RGB per state frame
    // Dimensions: 164 x 52
    QImage atlas(164, 52, QImage::Format_ARGB32_Premultiplied);
    atlas.fill(Qt::transparent);
    QPainter p(&atlas);
    // CMD_PLAY: 41x36 at Y=0
    p.fillRect(0, 0, 41, 36, QColor(15, 65, 120));     // Normal: Deep Blue
    p.fillRect(41, 0, 41, 36, QColor(30, 130, 240));   // Hover: Bright Cyan/Blue
    p.fillRect(82, 0, 41, 36, QColor(230, 160, 20));   // Pressed: Amber Gold
    p.fillRect(123, 0, 41, 36, QColor(50, 50, 50));    // Disabled: Dark Gray

    // CMD_CLOSE: 16x16 at Y=36
    p.fillRect(0, 36, 16, 16, QColor(180, 25, 25));    // Normal: Crimson Red
    p.fillRect(16, 36, 16, 16, QColor(240, 50, 50));   // Hover: Bright Red
    p.fillRect(32, 36, 16, 16, QColor(100, 10, 10));   // Pressed: Dark Red
    p.fillRect(48, 36, 16, 16, QColor(60, 60, 60));    // Disabled: Slate Gray
    p.end();

    QByteArray atlasPng;
    QBuffer buf(&atlasPng);
    buf.open(QIODevice::WriteOnly);
    atlas.save(&buf, "PNG");
    buf.close();

    // 3. Assemble synthetic .dsf archive
    QList<TestZipEntry> entries;
    entries.append(TestZipEntry("Skin.xml", xmlContent.toUtf8()));
    entries.append(TestZipEntry("Main.png", atlasPng));
    QByteArray dsfData = createSyntheticDsfZip(entries);

    QString dsfPath = tempDir.filePath("synthetic_test.dsf");
    QFile dsfFile(dsfPath);
    QVERIFY(dsfFile.open(QIODevice::WriteOnly));
    dsfFile.write(dsfData);
    dsfFile.close();

    // 4. Ingest and compile through actual ThemeManager pipeline
    QString err;
    bool loaded = ThemeManager::instance().loadPotPlayerSkin(dsfPath, &err);
    QVERIFY2(loaded, qPrintable(err));
    QVERIFY(ThemeManager::instance().activeModel() != nullptr);
    QVERIFY(ThemeManager::instance().activeModel()->hasAtlas("Main.png"));

    // 5. Instantiate actual live MainWindow
    MainWindow w;
    w.show();
    QCoreApplication::processEvents();

    // 6. Verify live BottomControlBar Play button renders synthetic sprite
    BottomControlBar* controlBar = w.controlBar();
    QVERIFY(controlBar != nullptr);
    SkinButton* playBtn = controlBar->playButton();
    QVERIFY(playBtn != nullptr);
    QVERIFY2(playBtn->hasSprites(), "PlayButton must have sprites loaded from synthetic DSF");

    // Grab normal rendered state
    QImage playImgNormal = playBtn->grab().toImage();
    QVERIFY(!playImgNormal.isNull());
    QColor playNormColor = playImgNormal.pixelColor(playBtn->width() / 2, playBtn->height() / 2);
    QCOMPARE(playNormColor, QColor(15, 65, 120));

    // Test live state transitions: Hover
    QEnterEvent enterEv(QPointF(playBtn->width() / 2, playBtn->height() / 2),
                        QPointF(playBtn->width() / 2, playBtn->height() / 2),
                        QPointF(playBtn->width() / 2, playBtn->height() / 2));
    QCoreApplication::sendEvent(playBtn, &enterEv);
    QCoreApplication::processEvents();
    QImage playImgHover = playBtn->grab().toImage();
    QColor playHovColor = playImgHover.pixelColor(playBtn->width() / 2, playBtn->height() / 2);
    QCOMPARE(playHovColor, QColor(30, 130, 240));

    // Test live state transitions: Pressed
    playBtn->setDown(true);
    QCoreApplication::processEvents();
    QImage playImgPressed = playBtn->grab().toImage();
    QColor playPressColor = playImgPressed.pixelColor(playBtn->width() / 2, playBtn->height() / 2);
    QCOMPARE(playPressColor, QColor(230, 160, 20));

    // Test live state transitions: Release back to Hover
    playBtn->setDown(false);
    QCoreApplication::processEvents();
    QImage playImgReleased = playBtn->grab().toImage();
    QColor playRelColor = playImgReleased.pixelColor(playBtn->width() / 2, playBtn->height() / 2);
    QCOMPARE(playRelColor, QColor(30, 130, 240));

    // Leave event back to Normal
    QEvent leaveEv(QEvent::Leave);
    QCoreApplication::sendEvent(playBtn, &leaveEv);
    QCoreApplication::processEvents();
    QImage playImgLeft = playBtn->grab().toImage();
    QColor playLeftColor = playImgLeft.pixelColor(playBtn->width() / 2, playBtn->height() / 2);
    QCOMPARE(playLeftColor, QColor(15, 65, 120));

    // 7. Verify live TitleBar Close button renders synthetic sprite
    TitleBarWidget* titleBar = w.titleBar();
    QVERIFY(titleBar != nullptr);
    SkinButton* closeBtn = titleBar->closeButton();
    QVERIFY(closeBtn != nullptr);
    QVERIFY2(closeBtn->hasSprites(), "CloseButton must have sprites loaded from synthetic DSF");
    QImage closeImg = closeBtn->grab().toImage();
    QColor closeColor = closeImg.pixelColor(closeBtn->width() / 2, closeBtn->height() / 2);
    QCOMPARE(closeColor, QColor(180, 25, 25));

    // 8. Capture visual evidence of the synthetic DSF live window
    QImage ctrlBarImg = controlBar->grab().toImage();
    ctrlBarImg.save("docs/reverse-engineering/evidence/app_synthetic_dsf_live_controlbar.png");
    QImage titleBarImg = titleBar->grab().toImage();
    titleBarImg.save("docs/reverse-engineering/evidence/app_synthetic_dsf_live_titlebar.png");

    // 9. Revert to default_dark and verify sprite cache invalidation
    QVERIFY(ThemeManager::instance().applyTheme("default_dark"));
    QCoreApplication::processEvents();
    QImage revertPlayImg = playBtn->grab().toImage();
    QColor revertPlayColor = revertPlayImg.pixelColor(playBtn->width() / 2, playBtn->height() / 2);
    QVERIFY2(revertPlayColor != QColor(15, 65, 120), "Theme switch must refresh sprite cache and remove synthetic DSF colors");

    w.hide();
}

void AppVisualRegressionTest::testMainWindowShortcutsAndWiring() {
    MainWindow w;
    w.show();
    QCoreApplication::processEvents();

    // 1. PlayPauseOverlayWidget is attached over VideoOpenGLWidget
    auto* overlay = w.findChild<PlayPauseOverlayWidget*>();
    QVERIFY(overlay != nullptr);

    // 2. Speed hotkeys (C / X / Z)
    QKeyEvent evFast(QEvent::KeyPress, Qt::Key_C, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evFast);
    QVERIFY(w.engine()->getSpeed() > 1.05);

    QKeyEvent evReset(QEvent::KeyPress, Qt::Key_Z, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evReset);
    QCOMPARE(w.engine()->getSpeed(), 1.0);

    // 3. Volume boost above 100% via Up key and control bar slider range
    w.engine()->setVolume(100);
    QKeyEvent evVolUp(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evVolUp);
    QCOMPARE(w.engine()->getVolume(), 105);

    // 4. Audio sync Shift+> and Shift+? reset (Key_Question on US keyboard)
    QKeyEvent evAudInc(QEvent::KeyPress, Qt::Key_Greater, Qt::ShiftModifier);
    QCoreApplication::sendEvent(&w, &evAudInc);
    QVERIFY(w.engine()->getAudioDelay() > 0.04);

    QKeyEvent evAudReset(QEvent::KeyPress, Qt::Key_Question, Qt::ShiftModifier);
    QCoreApplication::sendEvent(&w, &evAudReset);
    QCOMPARE(w.engine()->getAudioDelay(), 0.0);

    // 5. Ctrl+T Always-on-Top toggle (in-place SetWindowPos without HWND recreation on Windows)
    QVERIFY(!w.isAlwaysOnTop());
    QVERIFY(w.titleBar() != nullptr && w.titleBar()->fullscreenButton() != nullptr);
    WId initialWinId = w.effectiveWinId();
    QKeyEvent evPinOn(QEvent::KeyPress, Qt::Key_T, Qt::ControlModifier);
    QCoreApplication::sendEvent(&w, &evPinOn);
    QVERIFY(w.isAlwaysOnTop());
    QVERIFY(w.titleBar()->pinButton()->isChecked());
#ifdef Q_OS_WIN
    QCOMPARE(w.effectiveWinId(), initialWinId);
#else
    Q_UNUSED(initialWinId);
#endif
    QKeyEvent evPinOff(QEvent::KeyPress, Qt::Key_T, Qt::ControlModifier);
    QCoreApplication::sendEvent(&w, &evPinOff);
    QVERIFY(!w.isAlwaysOnTop());
    QVERIFY(!w.titleBar()->pinButton()->isChecked());
#ifdef Q_OS_WIN
    QCOMPARE(w.effectiveWinId(), initialWinId);
#endif

    // 6. Context menu PotPlayer parity entries
    auto menu = ContextMenuBuilder::buildMenu(&w);
    QVERIFY(menu != nullptr);
    QStringList allLabels;
    std::function<void(QMenu*)> collect = [&](QMenu* m) {
        for (QAction* a : m->actions()) {
            if (!a->text().isEmpty()) allLabels << a->text();
            if (a->menu()) collect(a->menu());
        }
    };
    collect(menu.get());
    const QString joined = allLabels.join("\n");
    QVERIFY(joined.contains("Audio Track"));
    QVERIFY(joined.contains("Subtitle Track"));
    QVERIFY(joined.contains("Video Rotation"));
    QVERIFY(joined.contains("Repeat / Playback Order"));
    QVERIFY(joined.contains("Always on Top"));
    QVERIFY(joined.contains("Jump to Beginning"));
    QVERIFY(joined.contains("Show Playback Info"));
    QVERIFY(joined.contains("Recent Files"));
    QVERIFY(joined.contains("Pan & Scan / Zoom"));
    QVERIFY(joined.contains("Control Box..."));

    // 7. Floating non-modal PotPlayer Control Box (F7)
    QKeyEvent evCtrlBoxOn(QEvent::KeyPress, Qt::Key_F7, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evCtrlBoxOn);
    QVERIFY(w.controlBox() != nullptr);
    QVERIFY(w.controlBox()->isVisible());
    QImage ctrlBoxImg = w.controlBox()->grab().toImage();
    QVERIFY(!ctrlBoxImg.isNull());
    QVERIFY(ctrlBoxImg.save("docs/reverse-engineering/evidence/app_control_box_default_dark.png"));
    QCoreApplication::sendEvent(&w, &evCtrlBoxOn);
    QVERIFY(!w.controlBox()->isVisible());

    // 8. Zoom, Reset Zoom, Video Fill Mode & Color hotkeys (Q/W/E)
    QKeyEvent evZoomIn(QEvent::KeyPress, Qt::Key_Plus, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evZoomIn);
    QVERIFY(w.engine()->getVideoZoom() > 0.05);
    QKeyEvent evZoomReset(QEvent::KeyPress, Qt::Key_5, Qt::KeypadModifier);
    QCoreApplication::sendEvent(&w, &evZoomReset);
    QCOMPARE(w.engine()->getVideoZoom(), 0.0);

    QKeyEvent evFill(QEvent::KeyPress, Qt::Key_Return, Qt::ControlModifier);
    QCoreApplication::sendEvent(&w, &evFill);
    QVERIFY(w.engine()->isVideoFillMode());
    QCoreApplication::sendEvent(&w, &evFill);
    QVERIFY(!w.engine()->isVideoFillMode());

    QKeyEvent evBrightUp(QEvent::KeyPress, Qt::Key_E, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evBrightUp);
    QCOMPARE(w.engine()->getVideoBrightness(), 5);
    QKeyEvent evColorReset(QEvent::KeyPress, Qt::Key_Q, Qt::NoModifier);
    QCoreApplication::sendEvent(&w, &evColorReset);
    QCOMPARE(w.engine()->getVideoBrightness(), 0);

    // 9. Docked Playlist Drawer spans full body height alongside BottomControlBar
    w.togglePlaylist();
    QCoreApplication::processEvents();
    QVERIFY(w.playlistDrawer()->isVisible());
    QVERIFY(w.playlistDrawer()->height() > w.controlBar()->height() + 200);
    w.togglePlaylist();

    w.hide();
}

void AppVisualRegressionTest::testPotPlayerGapParityFeatures() {
    // 1. JumpToTimeDialog parsing
    bool ok = false;
    QCOMPARE(JumpToTimeDialog::parseTimeExpression("01:02:03", &ok), 3723.0);
    QVERIFY(ok);
    QCOMPARE(JumpToTimeDialog::parseTimeExpression("12:30", &ok), 750.0);
    QVERIFY(ok);
    QCOMPARE(JumpToTimeDialog::parseTimeExpression("90.5", &ok), 90.5);
    QVERIFY(ok);

    // 2. BookmarkManager (.pbf) round-trip
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QString fakeMedia = tmp.filePath("movie.mkv");
    QFile mf(fakeMedia);
    QVERIFY(mf.open(QIODevice::WriteOnly));
    mf.close();

    QVERIFY(BookmarkManager::addBookmark(fakeMedia, 45000, "Opening Scene"));
    QVERIFY(BookmarkManager::addBookmark(fakeMedia, 120000, "Action"));
    auto bms = BookmarkManager::loadBookmarks(fakeMedia);
    QCOMPARE(bms.size(), static_cast<size_t>(2));
    QCOMPARE(bms[0].timeMs, static_cast<int64_t>(45000));
    QCOMPARE(bms[0].title, QString("Opening Scene"));
    QVERIFY(BookmarkManager::removeBookmark(fakeMedia, 0));
    QCOMPARE(BookmarkManager::loadBookmarks(fakeMedia).size(), static_cast<size_t>(1));

    // 3. SubtitleBrowserDialog SRT parsing
    QString srtPath = tmp.filePath("sample.srt");
    QFile sf(srtPath);
    QVERIFY(sf.open(QIODevice::WriteOnly | QIODevice::Text));
    sf.write("1\n00:00:01,500 --> 00:00:04,000\nHello <b>Jonaki</b>!\n\n2\n00:00:05,000 --> 00:00:07,000\nSecond line\n");
    sf.close();
    auto cues = SubtitleBrowserDialog::parseSubtitleFile(srtPath);
    QCOMPARE(cues.size(), static_cast<size_t>(2));
    QCOMPARE(cues[0].text, QString("Hello Jonaki!"));

    // 4. ActionManager custom hotkey override & match
    ActionManager::instance().resetAllHotkeys();
    ActionManager::instance().setCustomHotkey("playback.jump_time", "Ctrl+J");
    QKeyEvent evJump(QEvent::KeyPress, Qt::Key_J, Qt::ControlModifier);
    PlayerAction matched{};
    QVERIFY(ActionManager::instance().matchAction(&evJump, matched, true));
    QCOMPARE(matched, PlayerAction::JumpToTime);
    ActionManager::instance().resetAllHotkeys();

    // 5. MainWindow engine parity methods & ContextMenuBuilder new submenus
    MainWindow w;
    w.show();
    QCoreApplication::processEvents();

    w.engine()->setVideoFlip(true, false);
    QVERIFY(w.engine()->isVideoFlipHorizontal());
    QVERIFY(!w.engine()->isVideoFlipVertical());
    w.engine()->setVideoFlip(false, false);

    w.engine()->setVideoStretch(1.2, 1.0);
    QCOMPARE(w.engine()->getVideoScaleX(), 1.2);
    w.engine()->setVideoStretch(1.0, 1.0);

    w.applyPixelShader("grayscale.glsl");
    QCOMPARE(w.activeShader(), QString("grayscale.glsl"));
    QVERIFY(!w.engine()->getGlslShaders().empty());
    w.togglePixelShader("vibrance.glsl");
    QCOMPARE(w.activeShaders().size(), 2);
    QCOMPARE(w.engine()->getGlslShaders().size(), static_cast<size_t>(2));
    w.clearPixelShaders();
    QVERIFY(w.activeShaders().isEmpty());

    // Round-2: AudioEffects + Custom EQ Presets
    AudioEffects fx;
    fx.crystal = true;
    fx.echo = true;
    fx.channelMode = 1;
    w.engine()->setAudioEffects(fx);
    QVERIFY(QString::fromStdString(w.engine()->getActiveAudioFilterString()).contains("treble="));
    QVERIFY(QString::fromStdString(w.engine()->getActiveAudioFilterString()).contains("aecho="));
    w.engine()->setAudioEffects(AudioEffects{});

    saveCustomEqPreset("JonakiTestCustom", {3, 2, 1, 0, -1, -1, 0, 2, 3, 4});
    auto customList = loadCustomEqPresets();
    QVERIFY(!customList.empty());
    QVERIFY(deleteCustomEqPreset("JonakiTestCustom"));

    // Round-2: MicroDVD .sub & SAMI .smi SubtitleBrowserDialog parsing
    QString subPath = tmp.filePath("sample.sub");
    QFile subf(subPath);
    QVERIFY(subf.open(QIODevice::WriteOnly | QIODevice::Text));
    subf.write("{24}{72}MicroDVD Line One|Second\n");
    subf.close();
    auto subCues = SubtitleBrowserDialog::parseSubtitleFile(subPath, 24.0);
    QCOMPARE(subCues.size(), static_cast<size_t>(1));
    QCOMPARE(subCues[0].startSec, 1.0);
    QCOMPARE(subCues[0].text, QString("MicroDVD Line One Second"));

    QString smiPath = tmp.filePath("sample.smi");
    QFile smif(smiPath);
    QVERIFY(smif.open(QIODevice::WriteOnly | QIODevice::Text));
    smif.write("<SAMI><BODY><SYNC Start=1500><P>SAMI Hello<SYNC Start=3500><P>&nbsp;</BODY></SAMI>");
    smif.close();
    auto smiCues = SubtitleBrowserDialog::parseSubtitleFile(smiPath);
    QCOMPARE(smiCues.size(), static_cast<size_t>(1));
    QCOMPARE(smiCues[0].startSec, 1.5);
    QCOMPARE(smiCues[0].text, QString("SAMI Hello"));

    // Round-2: ActionManager cleared hotkey disabling & KeypadModifier separation
    ActionManager::instance().resetAllHotkeys();
    ActionManager::instance().setCustomHotkey("playback.toggle_play_pause", "");
    QKeyEvent evSpace(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier);
    QVERIFY(!ActionManager::instance().matchAction(&evSpace, matched, false));
    QKeyEvent evNum2(QEvent::KeyPress, Qt::Key_2, Qt::KeypadModifier);
    QVERIFY(ActionManager::instance().matchAction(&evNum2, matched, false));
    QCOMPARE(matched, PlayerAction::VideoPanDown);
    QKeyEvent evRow2(QEvent::KeyPress, Qt::Key_2, Qt::NoModifier);
    QVERIFY(ActionManager::instance().matchAction(&evRow2, matched, false));
    QCOMPARE(matched, PlayerAction::WindowScale10x);
    ActionManager::instance().resetAllHotkeys();

    // Round-2: PlaylistController Playback Queue FIFO
    PlaylistController qCtrl(w.engine());
    PlaylistItem pi1{1, "a.mp4", "Track A", 1000, 0, {}};
    PlaylistItem pi2{2, "b.mp4", "Track B", 1000, 0, {}};
    PlaylistItem pi3{3, "c.mp4", "Track C", 1000, 0, {}};
    qCtrl.model()->setItems({pi1, pi2, pi3});
    qCtrl.enqueueIndex(2);
    qCtrl.enqueueIndex(0);
    QCOMPARE(qCtrl.queuePosition(2), 1);
    QCOMPARE(qCtrl.queuePosition(0), 2);
    QCOMPARE(qCtrl.queuePosition(1), -1);
    qCtrl.clearQueue();
    QVERIFY(qCtrl.playbackQueue().empty());

    FilterManagerDialog fmDlg(w.engine(), {"grayscale.glsl"}, &w);
    QVERIFY(fmDlg.windowTitle().contains("Manage Active Filters"));

    MediaInfoDialog miDlg(w.engine(), &w);
    QVERIFY(miDlg.windowTitle().contains("Media Information"));

    auto menu = ContextMenuBuilder::buildMenu(&w);
    QVERIFY(menu != nullptr);
    QStringList labels;
    std::function<void(QMenu*)> collect = [&](QMenu* m) {
        for (QAction* a : m->actions()) {
            if (!a->text().isEmpty()) labels << a->text();
            if (a->menu()) collect(a->menu());
        }
    };
    collect(menu.get());
    const QString joined = labels.join("\n");
    QVERIFY(joined.contains("Jump to Time..."));
    QVERIFY(joined.contains("Chapters"));
    QVERIFY(joined.contains("Bookmarks"));
    QVERIFY(joined.contains("Secondary Subtitle"));
    QVERIFY(joined.contains("Browse / Sync Subtitles..."));
    QVERIFY(joined.contains("Audio Output Device"));
    QVERIFY(joined.contains("Load External Audio..."));
    QVERIFY(joined.contains("Pixel Shaders"));
    QVERIFY(joined.contains("Video Transform"));
    QVERIFY(joined.contains("Record Stream / Video"));
    QVERIFY(joined.contains("Playback / System Info..."));
    QVERIFY(joined.contains("Desktop Wallpaper Mode"));
    QVERIFY(joined.contains("Window Opacity"));
    QVERIFY(joined.contains("Skins / Themes"));
    QVERIFY(joined.contains("Manage Active Filters..."));
    QVERIFY(joined.contains("Equalizer Presets"));
    QVERIFY(joined.contains("Audio Effects"));
    QVERIFY(joined.contains("Custom Window Size..."));
    QVERIFY(joined.contains("Compact Audio Mini-Mode"));
    QVERIFY(joined.contains("Copy Current Subtitle"));
    QVERIFY(joined.contains("Capture Format"));

    // Verify stationary seekbar click emits seekMoved once with exact clicked ratio
    BottomControlBar bar;
    bar.resize(723, 62);
    bar.setPosition(40.0, 100.0);
    bar.setBookmarks({15.0, 70.0});
    auto* slider = bar.findChild<QSlider*>();
    QVERIFY(slider != nullptr);
    QList<int> emittedSeeks;
    connect(&bar, &BottomControlBar::seekMoved, this, [&](int pos) {
        emittedSeeks.append(pos);
    });
    const QPoint clickPt(slider->width() / 4, slider->height() / 2);
    QTest::mouseClick(slider, Qt::LeftButton, Qt::NoModifier, clickPt);
    QCOMPARE(emittedSeeks.size(), 1);
    QVERIFY(emittedSeeks.first() >= 200 && emittedSeeks.first() <= 300);

    // Round-3 assertions: PreAmp/Pitch/SampleRate, ExtendCrop/3D, ActionManager Ctrl+Num+, ContextMenu submenus, Playlist extensions
    w.engine()->setAudioPreampDb(6.0);
    QCOMPARE(w.engine()->getAudioPreampDb(), 6.0);
    QVERIFY(QString::fromStdString(w.engine()->getActiveAudioFilterString()).contains("volume=6dB"));
    w.engine()->setAudioPreampDb(0.0);

    w.engine()->setExtendCropPreset("16:9 Crop");
    QCOMPARE(w.engine()->getExtendCropPreset(), std::string("16:9 Crop"));
    w.engine()->setStereo3DMode("SBS -> Anaglyph");
    QVERIFY(QString::fromStdString(w.engine()->getActiveVideoFilterString()).contains("stereo3d=sbsl:arcd"));
    w.engine()->setExtendCropPreset("Off");
    w.engine()->setStereo3DMode("Off");

    QKeyEvent evCtrlNum6(QEvent::KeyPress, Qt::Key_6, Qt::ControlModifier | Qt::KeypadModifier);
    QVERIFY(ActionManager::instance().matchAction(&evCtrlNum6, matched, false));
    QCOMPARE(matched, PlayerAction::VideoStretchHorizInc);

    QVERIFY(qCtrl.isSupportedMediaFile("movie.vob"));
    QVERIFY(qCtrl.isSupportedMediaFile("lossless.alac"));
    QVERIFY(qCtrl.isSupportedMediaFile("studio.aiff"));
    qCtrl.model()->updateDuration(0, 42000);
    QCOMPARE(qCtrl.model()->getItem(0)->durationMs, static_cast<int64_t>(42000));
    qCtrl.model()->updateTitle(0, "Renamed Track A");
    QCOMPARE(qCtrl.model()->getItem(0)->title, std::string("Renamed Track A"));

    w.setOnTopMode(2);
    QCOMPARE(w.onTopMode(), 2);
    w.setOnTopMode(0);

    labels.clear();
    auto menu3 = ContextMenuBuilder::buildMenu(&w);
    collect(menu3.get());
    const QString joined3 = labels.join("\n");
    QVERIFY(joined3.contains("PreAmp Gain"));
    QVERIFY(joined3.contains("Output Sample Rate"));
    QVERIFY(joined3.contains("Extend / Crop"));
    QVERIFY(joined3.contains("3D Video Mode"));
    QVERIFY(joined3.contains("Subtitle Character Encoding"));
    QVERIFY(joined3.contains("ASS/SSA Style Handling"));
    QVERIFY(joined3.contains("While Playing in Fullscreen"));

    // Round-4 assertions: Visualization, Skip Intro/Outro, Record Audio, Window actions, Sec Sub cycle, Stream URL protocols
    QKeyEvent evShiftQuote(QEvent::KeyPress, Qt::Key_QuoteDbl, Qt::ShiftModifier);
    QVERIFY(ActionManager::instance().matchAction(&evShiftQuote, matched, false));
    QCOMPARE(matched, PlayerAction::ToggleSkipIntroOutro);
    QKeyEvent evCtrlV(QEvent::KeyPress, Qt::Key_V, Qt::ControlModifier);
    QVERIFY(ActionManager::instance().matchAction(&evCtrlV, matched, false));
    QCOMPARE(matched, PlayerAction::PasteClipboard);
    QKeyEvent evShiftTab(QEvent::KeyPress, Qt::Key_Backtab, Qt::ShiftModifier);
    QVERIFY(ActionManager::instance().matchAction(&evShiftTab, matched, false));
    QCOMPARE(matched, PlayerAction::ShowShortInfoOsd);

    QVERIFY(UrlValidator::isOpenableStreamUrl("ftp://files.example.org/movie.mkv"));
    QVERIFY(UrlValidator::isOpenableStreamUrl("smb://nas.local/media/film.mp4"));

    w.setAudioVisualizationMode(1);
    QCOMPARE(SettingsManager::instance().getInt("Audio", "VisualizationMode", 0), 1);
    w.setAudioVisualizationMode(0);

    labels.clear();
    auto menu4 = ContextMenuBuilder::buildMenu(&w);
    collect(menu4.get());
    const QString joined4 = labels.join("\n");
    QVERIFY(joined4.contains("Audio Visualization"));
    QVERIFY(joined4.contains("Skip Intro / Outro"));
    QVERIFY(joined4.contains("Record Audio Only..."));
    QVERIFY(joined4.contains("Cycle Secondary Subtitle"));
    QVERIFY(joined4.contains("Center Window on Screen"));
    QVERIFY(joined4.contains("Show Short Playback Info OSD"));

    // Round-5 assertions: P0 fixes (ControlBox strings, Audio/Video Fx, LRC, Favorites, BossKey, Shaders)
    VideoEffects vfx;
    vfx.sharpen = true;
    vfx.denoise3d = true;
    w.engine()->setVideoEffects(vfx);
    QVERIFY(QString::fromStdString(w.engine()->getActiveVideoFilterString()).contains("unsharp"));
    QVERIFY(QString::fromStdString(w.engine()->getActiveVideoFilterString()).contains("hqdn3d"));
    w.engine()->setVideoEffects(VideoEffects{});

    ControlBoxDialog cb(w.engine(), &qCtrl);
    auto combos = cb.findChildren<QComboBox*>();
    bool foundCanonicalCrop = false;
    bool foundCanonical3D = false;
    for (auto* c : combos) {
        if (c->findText("16:9 Crop") >= 0 && c->findText("16:10 Expand") >= 0) foundCanonicalCrop = true;
        if (c->findText("SBS -> Anaglyph") >= 0) foundCanonical3D = true;
    }
    QVERIFY(foundCanonicalCrop);
    QVERIFY(foundCanonical3D);

    QKeyEvent evShiftC(QEvent::KeyPress, Qt::Key_C, Qt::ShiftModifier);
    QVERIFY(ActionManager::instance().matchAction(&evShiftC, matched, false));
    QCOMPARE(matched, PlayerAction::AudioFxCrystal);
    QKeyEvent evCtrlR(QEvent::KeyPress, Qt::Key_R, Qt::ControlModifier);
    QVERIFY(ActionManager::instance().matchAction(&evCtrlR, matched, false));
    QCOMPARE(matched, PlayerAction::VideoFxSharpen);
    QKeyEvent evHome(QEvent::KeyPress, Qt::Key_Home, Qt::NoModifier);
    QVERIFY(ActionManager::instance().matchAction(&evHome, matched, false));
    QCOMPARE(matched, PlayerAction::SubJumpPrevCue);

    w.addFavoriteItem("C:/Media/fav_demo.mkv");
    QVERIFY(w.favoriteItems().contains("C:/Media/fav_demo.mkv"));
    w.clearFavorites();

    labels.clear();
    auto menu5 = ContextMenuBuilder::buildMenu(&w);
    collect(menu5.get());
    const QString joined5 = labels.join("\n");
    QVERIFY(joined5.contains("Video Effects (Filters)"));
    QVERIFY(joined5.contains("Playback Speed Presets"));
    QVERIFY(joined5.contains("Subtitle Cue Navigation"));
    QVERIFY(joined5.contains("Album / Favorites"));
    QVERIFY(joined5.contains("Secondary Subtitle Position"));

    // Round-6 assertions: Audio norm methods, custom extend/crop, 360 VR, pre/post shaders, RealText, PBF repeat, AutoHide, XML case, Hotkeys
    QTemporaryDir r6Dir;
    QVERIFY(r6Dir.isValid());
    QString r6Media = r6Dir.filePath("sample.mkv");
    {
        QFile mf(r6Media);
        QVERIFY(mf.open(QIODevice::WriteOnly));
    }
    QVERIFY(BookmarkManager::addBookmark(r6Media, 12000, "Intro End"));
    MediaRepeatSection rep;
    rep.startMs = 20000;
    rep.endMs = 45000;
    rep.loopCount = 3;
    rep.delayMs = 250;
    rep.title = "Chorus Loop";
    QVERIFY(BookmarkManager::addRepeatSection(r6Media, rep));
    // Re-saving bookmarks must preserve [Repeat] sections
    QVERIFY(BookmarkManager::addBookmark(r6Media, 60000, "Midpoint"));
    auto r6Bms = BookmarkManager::loadBookmarks(r6Media);
    auto r6Reps = BookmarkManager::loadRepeatSections(r6Media);
    QCOMPARE(r6Bms.size(), static_cast<size_t>(2));
    QCOMPARE(r6Reps.size(), static_cast<size_t>(1));
    QCOMPARE(r6Reps[0].loopCount, 3);
    QCOMPARE(r6Reps[0].delayMs, 250);

    QString rtPath = r6Dir.filePath("sample.rt");
    {
        QFile rf(rtPath);
        QVERIFY(rf.open(QIODevice::WriteOnly | QIODevice::Text));
        rf.write("<Window><Time begin=\"00:00:01.00\" end=\"00:00:03.50\"/>Hello RealText Cue</Window>");
    }
    auto rtCues = SubtitleBrowserDialog::parseSubtitleFile(rtPath);
    QCOMPARE(rtCues.size(), static_cast<size_t>(1));
    QVERIFY(rtCues[0].text.contains("Hello RealText Cue"));

    w.engine()->setAudioNormalization(true);
    w.engine()->setAudioNormalizationMethod("loudnorm");
    QVERIFY(QString::fromStdString(w.engine()->getActiveAudioFilterString()).contains("loudnorm"));
    w.engine()->setAudioNormalizationMethod("acompressor");
    QVERIFY(QString::fromStdString(w.engine()->getActiveAudioFilterString()).contains("acompressor"));
    w.engine()->setAudioNormalizationMethod("dynaudnorm");
    w.engine()->setAudioNormalization(false);

    w.engine()->setCustomExtendCrop(20, 20, 40, 40, true);
    QVERIFY(QString::fromStdString(w.engine()->getActiveVideoFilterString()).contains("pad=iw+80:ih+40:40:20"));
    w.engine()->setVr360Enabled(true);
    w.engine()->setVr360View(45.0, -10.0, 80.0);
    QVERIFY(QString::fromStdString(w.engine()->getActiveVideoFilterString()).contains("v360=equirect:rectilinear:yaw=45"));
    w.engine()->setVr360Enabled(false);
    w.engine()->setCustomExtendCrop(0, 0, 0, 0, false);
    w.engine()->setExtendCropPreset("Off");

    QStringList availSh = w.availableShaders();
    QVERIFY(availSh.contains("super_resolution_edge.glsl"));
    QVERIFY(availSh.contains("lanczos_sharpen.glsl"));
    QVERIFY(availSh.contains("chroma_upsample.glsl"));
    QVERIFY(availSh.contains("lcd_angle.glsl"));

    if (auto* drawer = w.playlistDrawer()) {
        drawer->setAutoHideEnabled(true);
        QVERIFY(drawer->isAutoHideEnabled());
        QVERIFY(SettingsManager::instance().getBool("Playlist", "AutoHide", false));
        drawer->setAutoHideEnabled(false);
    }

    SkinParser upperParser;
    std::shared_ptr<SkinElementNode> upperRoot;
    QVERIFY(upperParser.parseXmlString("<?XML version=\"1.0\"?><Skin><Panel Name=\"Audio\"/></Skin>", upperRoot));

    QKeyEvent evH(QEvent::KeyPress, Qt::Key_H, Qt::NoModifier);
    QVERIFY(ActionManager::instance().matchAction(&evH, matched, false));
    QCOMPARE(matched, PlayerAction::ChapterBookmarkManager);
    QKeyEvent evShiftZ(QEvent::KeyPress, Qt::Key_Z, Qt::ShiftModifier);
    QVERIFY(ActionManager::instance().matchAction(&evShiftZ, matched, false));
    QCOMPARE(matched, PlayerAction::SceneBrowserTime);
    QKeyEvent evF12(QEvent::KeyPress, Qt::Key_F12, Qt::NoModifier);
    QVERIFY(ActionManager::instance().matchAction(&evF12, matched, false));
    QCOMPARE(matched, PlayerAction::FileNavigator);
    QKeyEvent evShiftP(QEvent::KeyPress, Qt::Key_P, Qt::ShiftModifier);
    QVERIFY(ActionManager::instance().matchAction(&evShiftP, matched, false));
    QCOMPARE(matched, PlayerAction::ShaderPreResizeStack);
    QKeyEvent evShiftBackslash(QEvent::KeyPress, Qt::Key_Backslash, Qt::ShiftModifier);
    QVERIFY(ActionManager::instance().matchAction(&evShiftBackslash, matched, false));
    QCOMPARE(matched, PlayerAction::AbRepeatList);

    labels.clear();
    auto menu6 = ContextMenuBuilder::buildMenu(&w);
    collect(menu6.get());
    const QString joined6 = labels.join("\n");
    QVERIFY(joined6.contains("File Navigator..."));
    QVERIFY(joined6.contains("Edit Favorites..."));
    QVERIFY(joined6.contains("Chapter / Bookmark Manager..."));
    QVERIFY(joined6.contains("Scene Browser (Time Interval)..."));
    QVERIFY(joined6.contains("360° VR Projection"));
    QVERIFY(joined6.contains("When Playback Finished"));

    w.hide();
}

void AppVisualRegressionTest::testRound7GapClosureRegression() {
    // 1. Hotkey table conflict check (VideoFxDeblock Ctrl+Shift+D vs AddBookmark Ctrl+H)
    const auto conflicts = ActionManager::instance().findHotkeyConflicts();
    QVERIFY2(conflicts.empty(), "Default ActionManager hotkeys must have zero collisions");

    // 2. AudioPreferencesPage OutputDevice preservation across loadFrom -> setPlaybackEngine
    {
        SettingsTransaction tx(SettingsManager::instance());
        tx.setString("Audio", "OutputDevice", "wasapi/{round7-custom-dev}");
        AudioPreferencesPage audioPage;
        audioPage.loadFrom(tx);
        MpvPlaybackEngine dummyEngine;
        audioPage.setPlaybackEngine(&dummyEngine);
        QComboBox* devCombo = nullptr;
        for (auto* cb : audioPage.findChildren<QComboBox*>()) {
            if (cb->findData("auto") >= 0) {
                devCombo = cb;
                break;
            }
        }
        QVERIFY(devCombo != nullptr);
        QCOMPARE(devCombo->currentData().toString(), QString("wasapi/{round7-custom-dev}"));
    }

    // 3. MpvPlaybackEngine Pre-Resize vs Post-Resize GLSL stage separation & A-B loop reset/reactivation
    {
        QTemporaryDir shDir;
        QVERIFY(shDir.isValid());
        QString prePath = shDir.filePath("pre_test.glsl");
        QString postPath = shDir.filePath("post_test.glsl");
        for (const QString& p : {prePath, postPath}) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            f.write("//!HOOK MAIN\nvec4 hook() { return vec4(1.0); }\n");
        }
        MpvPlaybackEngine eng;
        eng.setGlslShaderStacks({prePath.toStdString()}, {postPath.toStdString()});
        QCOMPARE(eng.getPreResizeShaders().size(), static_cast<size_t>(1));
        QCOMPARE(eng.getPostResizeShaders().size(), static_cast<size_t>(1));
        const auto active = eng.getGlslShaders();
        QCOMPARE(active.size(), static_cast<size_t>(2));
        auto readText = [](const std::string& p) {
            QFile f(QString::fromStdString(p));
            return f.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(f.readAll()) : QString();
        };
        QVERIFY(readText(active[0]).contains("//!HOOK PREKERNEL"));
        QVERIFY(readText(active[1]).contains("//!HOOK OUTPUT"));

        eng.setLoopPointA(10.0);
        eng.setLoopPointB(20.0);
        eng.setLoopRepeatCount(2);
        QVERIFY(eng.isLoopActive());
        eng.toggleLoop();
        QVERIFY(!eng.isLoopActive());
        eng.setLoopRepeatCount(3);
        QVERIFY(eng.isLoopActive());
        QCOMPARE(eng.getLoopCompletedCount(), 0);
    }

    // 4. ExtendCropDialog persistence & Cancel revert
    {
        MpvPlaybackEngine eng;
        eng.setCustomExtendCrop(10, 12, 0, 0, false);
        SettingsManager::instance().setString("Video", "ExtendCropPreset", "Custom");
        SettingsManager::instance().setInt("Video", "CropTop", 10);
        SettingsManager::instance().setInt("Video", "CropBottom", 12);
        SettingsManager::instance().setInt("Video", "CropLeft", 0);
        SettingsManager::instance().setInt("Video", "CropRight", 0);

        ExtendCropDialog dlg(&eng);
        QCOMPARE(dlg.windowTitle(), QString("Extend / Crop Video (Ctrl+Shift+Q)"));
        dlg.reject();
        int t = 0, b = 0, l = 0, r = 0;
        bool ext = false;
        eng.getCustomExtendCrop(t, b, l, r, ext);
        QCOMPARE(t, 10);
        QCOMPARE(b, 12);
    }

    // 5. FileNavigatorDialog buttons must not hijack Enter key via autoDefault
    {
        FileNavigatorDialog nav({}, {}, QDir::tempPath());
        for (auto* btn : nav.findChildren<QPushButton*>()) {
            QVERIFY(!btn->autoDefault());
            QVERIFY(!btn->isDefault());
        }
    }

    // 6. PlaylistDrawer undo removal stack
    {
        MpvPlaybackEngine eng;
        PlaylistController ctrl(&eng);
        PlaylistDrawer drawer(&ctrl);
        PlaylistItem i1; i1.filePath = "a.mp4"; i1.title = "Alpha";
        PlaylistItem i2; i2.filePath = "b.mp4"; i2.title = "Beta";
        ctrl.model()->setItems({i1, i2});
        QListView* lv = drawer.findChild<QListView*>();
        QVERIFY(lv != nullptr);
        lv->setCurrentIndex(lv->model()->index(0, 0));
        lv->selectionModel()->select(lv->model()->index(0, 0), QItemSelectionModel::Select);
        QKeyEvent delEv(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(lv, &delEv);
        QCOMPARE(ctrl.model()->rowCount(), 1);
        QKeyEvent undoEv(QEvent::KeyPress, Qt::Key_Z, Qt::ControlModifier);
        QCoreApplication::sendEvent(lv, &undoEv);
        QCOMPARE(ctrl.model()->rowCount(), 2);
    }

    // 7. PotPlayerSkinCompiler AudioSkin WidthLimit/HeightLimit + TouchBottom metadata
    {
        QTemporaryDir skinDir;
        QVERIFY(skinDir.isValid());
        {
            QFile xmlF(skinDir.filePath("Skin.xml"));
            QVERIFY(xmlF.open(QIODevice::WriteOnly | QIODevice::Text));
            xmlF.write("<Skin Width=\"400\" Height=\"300\"/>");
            QFile audioF(skinDir.filePath("AudioSkin.xml"));
            QVERIFY(audioF.open(QIODevice::WriteOnly | QIODevice::Text));
            audioF.write("<Skin WidthLimit=\"480\" HeightLimit=\"112\"/>");
            QFile touchF(skinDir.filePath("TouchBottom.txt"));
            QVERIFY(touchF.open(QIODevice::WriteOnly | QIODevice::Text));
            touchF.write("<Skin><Static Height=\"72\"/></Skin>");
        }
        PotPlayerSkinCompiler comp;
        PaletteSampler paletteSampler;
        QVERIFY(comp.compileFromDirectory(skinDir.path(), paletteSampler));
        QVERIFY(comp.themeModel() != nullptr);
        QVERIFY(comp.themeModel()->hasAudioSkin);
        QCOMPARE(comp.themeModel()->audioWindowSize, QSize(480, 112));
        QVERIFY(comp.themeModel()->hasTouchSkin);
        QVERIFY(comp.themeModel()->touchBarHeight >= 72);
    }

    // 8. Capture Filename Template & Wave 3/4 ContextMenu / ActionManager wiring
    {
        FrameCaptureHelper::setFilenameTemplate("Shot_%date%_%time%");
        QString out = FrameCaptureHelper::generateTemplatedFilePath(nullptr, QDir::tempPath(), "png");
        QVERIFY(QFileInfo(out).fileName().startsWith("Shot_"));
        FrameCaptureHelper::setFilenameTemplate("%title%_%date%_%time%");

        QKeyEvent evAltS(QEvent::KeyPress, Qt::Key_S, Qt::AltModifier);
        PlayerAction matched = PlayerAction::Play;
        QVERIFY(ActionManager::instance().matchAction(&evAltS, matched, false));
        QCOMPARE(matched, PlayerAction::SubtitleSave);

        QKeyEvent evCtrlShiftS(QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(ActionManager::instance().matchAction(&evCtrlShiftS, matched, false));
        QCOMPARE(matched, PlayerAction::SubtitleSaveAsVideoName);

        MainWindow w;
        QStringList labels;
        std::function<void(QMenu*)> collect = [&](QMenu* m) {
            for (QAction* a : m->actions()) {
                labels.append(a->text());
                if (a->menu()) collect(a->menu());
            }
        };
        auto menu7 = ContextMenuBuilder::buildMenu(&w);
        collect(menu7.get());
        const QString joined7 = labels.join("\n");
        QVERIFY(joined7.contains("Recent Folders"));
        QVERIFY(joined7.contains("Capture Filename Template..."));
        QVERIFY(joined7.contains("Save Subtitle"));
        QVERIFY(joined7.contains("Save Subtitle As Video Name"));
        QVERIFY(joined7.contains("Convert Subtitle FPS..."));
        QVERIFY(joined7.contains("Touchscreen Enlarged Toolbar"));
    }

    // 9. Round-8 Regressions: TouchMode sprite preservation, UTF-16BE/BOM SRT, new hotkeys & menu items
    {
        BottomControlBar bar;
        SkinThemeModel model;
        model.id = "custom_skin_check";
        model.palette.windowBackground = QColor("#181820");
        model.palette.bottomBarBackground = QColor("#202028");
        model.palette.primaryText = QColor("#e8e8ee");
        bar.applyTheme(model);
        QCOMPARE(bar.height(), 62);
        bar.setTouchMode(true);
        QVERIFY(bar.height() >= 76);
        bar.setTouchMode(false);
        QCOMPARE(bar.height(), 62);

        // UTF-8 BOM & UTF-16BE subtitle parsing checks
        QTemporaryDir subTmp;
        QVERIFY(subTmp.isValid());
        const QString bomSrt = subTmp.filePath("bom_test.srt");
        {
            QFile f(bomSrt);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("\xEF\xBB\xBF" "1\n00:00:01,000 --> 00:00:03,000\nBOM Line\n");
        }
        auto bomCues = SubtitleBrowserDialog::parseSubtitleFile(bomSrt);
        QCOMPARE(bomCues.size(), static_cast<size_t>(1));
        QCOMPARE(bomCues[0].text, QString("BOM Line"));

        const QString beSrt = subTmp.filePath("utf16be_test.srt");
        {
            QFile f(beSrt);
            QVERIFY(f.open(QIODevice::WriteOnly));
            QByteArray raw;
            raw.append("\xFE\xFF", 2);
            QString s = QStringLiteral("1\n00:00:02,000 --> 00:00:04,500\nBE Line\n");
            for (QChar ch : s) {
                raw.append(static_cast<char>((ch.unicode() >> 8) & 0xFF));
                raw.append(static_cast<char>(ch.unicode() & 0xFF));
            }
            f.write(raw);
        }
        auto beCues = SubtitleBrowserDialog::parseSubtitleFile(beSrt);
        QCOMPARE(beCues.size(), static_cast<size_t>(1));
        QCOMPARE(beCues[0].text, QString("BE Line"));

        // ActionManager bindings (Ctrl+Alt+S -> SaveAs, Alt+\ -> RepeatMarkedSection, 9 -> RecallCustomSize, Alt+Num+6 -> SubSpacingHInc)
        PlayerAction actMatch = PlayerAction::Play;
        QKeyEvent evCtrlAltS(QEvent::KeyPress, Qt::Key_S, Qt::ControlModifier | Qt::AltModifier);
        QVERIFY(ActionManager::instance().matchAction(&evCtrlAltS, actMatch, false));
        QCOMPARE(actMatch, PlayerAction::SubtitleSaveAs);

        QKeyEvent evAltBackslash(QEvent::KeyPress, Qt::Key_Backslash, Qt::AltModifier);
        QVERIFY(ActionManager::instance().matchAction(&evAltBackslash, actMatch, false));
        QCOMPARE(actMatch, PlayerAction::RepeatMarkedSection);

        QKeyEvent evNine(QEvent::KeyPress, Qt::Key_9, Qt::NoModifier);
        QVERIFY(ActionManager::instance().matchAction(&evNine, actMatch, false));
        QCOMPARE(actMatch, PlayerAction::WindowRecallCustomSize);

        QKeyEvent evAltNum6(QEvent::KeyPress, Qt::Key_6, Qt::AltModifier | Qt::KeypadModifier);
        QVERIFY(ActionManager::instance().matchAction(&evAltNum6, actMatch, false));
        QCOMPARE(actMatch, PlayerAction::SubSpacingHInc);

        SettingsManager::instance().setBool("Keyboard", "DisableDefaultHotkeys", true);
        QVERIFY(!ActionManager::instance().matchAction(&evNine, actMatch, false));
        SettingsManager::instance().setBool("Keyboard", "DisableDefaultHotkeys", false);

        MainWindow w8;
        QStringList labels8;
        std::function<void(QMenu*)> collect8 = [&](QMenu* m) {
            for (QAction* a : m->actions()) {
                labels8.append(a->text());
                if (a->menu()) collect8(a->menu());
            }
        };
        auto menu8 = ContextMenuBuilder::buildMenu(&w8);
        collect8(menu8.get());
        const QString joined8 = labels8.join("\n");
        QVERIFY(joined8.contains("When Files Opened"));
        QVERIFY(joined8.contains("Add Subtitle (Keep Existing)..."));
        QVERIFY(joined8.contains("Adjust Subtitle Sync (ms)..."));
        QVERIFY(joined8.contains("Align Subtitle Center"));
        QVERIFY(joined8.contains("Store captured images into play folders"));
        QVERIFY(joined8.contains("Include message and subtitles in image"));
        QVERIFY(joined8.contains("Swap Left / Right Images"));
        QVERIFY(joined8.contains("Deband (Gradient Smooth)"));
        QVERIFY(joined8.contains("Disable Default Hotkeys"));
    }
}

QTEST_MAIN(AppVisualRegressionTest)
#include "test_app_visual_regression.moc"
