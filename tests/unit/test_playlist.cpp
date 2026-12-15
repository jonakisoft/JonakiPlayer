#include <QTest>
#include <QDir>
#include <QFile>
#include <QMimeData>
#include <QTemporaryDir>
#include <QCoreApplication>

#include "playlist/DplPlaylistParser.h"
#include "playlist/ResumeStore.h"
#include "playlist/PlaylistModel.h"
#include "playlist/PlaylistController.h"
#include "settings/SettingsManager.h"
#include "MockPlaybackEngine.h"

using namespace Jonaki;

class TestPlaylist : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QDir().mkpath("build/test_output");
        ResumeStore::instance().initialize("build/test_output/test_mediainfo.sdb");
    }

    void cleanupTestCase() {
        ResumeStore::instance().close();
    }

    void testDplParsingRoundTrip() {
        // Multi-entry synthetic DPL with extra fields
        std::string sampleDpl = 
            "\xEF\xBB\xBF"
            "DAUMPLAYLIST\r\n"
            "playname=F:\\Media\\movie1.mkv\r\n"
            "playtime=123450\r\n"
            "topindex=0\r\n"
            "saveplaypos=1\r\n"
            "1*file*F:\\Media\\movie1.mkv\r\n"
            "1*title*Movie One (2024)\r\n"
            "1*duration2*7200000\r\n"
            "1*start*123450\r\n"
            "1*played*1\r\n"
            "2*file*F:\\Media\\movie2.mp4\r\n"
            "2*title*Movie Two\r\n"
            "2*duration2*5400000\r\n"
            "2*start*0\r\n";

        PlaylistData data;
        QVERIFY(DplPlaylistParser::parse(sampleDpl, data));

        QCOMPARE(data.playName, std::string("F:\\Media\\movie1.mkv"));
        QCOMPARE(data.playTimeMs, static_cast<int64_t>(123450));
        QCOMPARE(data.savePlayPos, 1);
        QCOMPARE(data.items.size(), static_cast<size_t>(2));

        // Check item 1
        QCOMPARE(data.items[0].id, 1);
        QCOMPARE(data.items[0].filePath, std::string("F:\\Media\\movie1.mkv"));
        QCOMPARE(data.items[0].title, std::string("Movie One (2024)"));
        QCOMPARE(data.items[0].durationMs, static_cast<int64_t>(7200000));
        QCOMPARE(data.items[0].startPosMs, static_cast<int64_t>(123450));
        QCOMPARE(data.items[0].extraFields.count("played"), static_cast<size_t>(1));
        QCOMPARE(data.items[0].extraFields["played"], std::string("1"));

        // Round-trip serialization
        std::string serialized = DplPlaylistParser::serialize(data);
        PlaylistData roundTripData;
        QVERIFY(DplPlaylistParser::parse(serialized, roundTripData));

        QCOMPARE(roundTripData.playName, data.playName);
        QCOMPARE(roundTripData.playTimeMs, data.playTimeMs);
        QCOMPARE(roundTripData.items.size(), static_cast<size_t>(2));
        QCOMPARE(roundTripData.items[0].extraFields["played"], std::string("1"));
    }

    void testReferencePotPlayerDpl() {
        QString refPath = "C:/Users/User/AppData/Roaming/PotPlayerMini64/Playlist/PotPlayerMini64.dpl";
        if (QFile::exists(refPath)) {
            PlaylistData data;
            QVERIFY(DplPlaylistParser::parseFile(refPath.toStdString(), data));
            QVERIFY(!data.items.empty());
            QVERIFY(!data.playName.empty());
            QVERIFY(data.items[0].durationMs > 0);
        }
    }

    void testResumeStorePersistence() {
        std::string testPath = "F:\\Movies\\TestMovie.mkv";
        int64_t expectedPos = 45200;
        int64_t expectedDur = 180000;

        QVERIFY(ResumeStore::instance().savePosition(testPath, expectedPos, expectedDur));

        int64_t readPos = 0;
        int64_t readDur = 0;
        QVERIFY(ResumeStore::instance().getPosition(testPath, readPos, readDur));
        QCOMPARE(readPos, expectedPos);
        QCOMPARE(readDur, expectedDur);

        // Clear
        QVERIFY(ResumeStore::instance().clearPosition(testPath));
        QCOMPARE(ResumeStore::instance().getPosition(testPath, readPos, readDur), false);
    }

    void testPlaylistModelOperations() {
        PlaylistModel model;
        QCOMPARE(model.rowCount(), 0);

        PlaylistItem item1{1, "video1.mp4", "Video 1", 60000, 0, {}};
        PlaylistItem item2{2, "video2.mp4", "Video 2", 120000, 0, {}};

        model.addItem(item1);
        model.addItem(item2);
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(model.data(model.index(0, 0), Qt::DisplayRole).toString(), QString("Video 1"));
        QCOMPARE(model.data(model.index(1, 0), Qt::DisplayRole).toString(), QString("Video 2"));

        // Move
        model.moveItem(0, 1);
        QCOMPARE(model.data(model.index(0, 0), Qt::DisplayRole).toString(), QString("Video 2"));

        // Remove
        model.removeItem(0);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), Qt::DisplayRole).toString(), QString("Video 1"));

        // Clear
        model.clear();
        QCOMPARE(model.rowCount(), 0);
    }

    void testStoreOnlyEnteredUrlsPlaylistBehavior() {
        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());

        PlaylistController controller(&engine);

        // Case 1: StoreEnteredUrlsOnly = true (default)
        SettingsManager::instance().setBool("Network", "StoreEnteredUrlsOnly", true);
        SettingsManager::instance().setString("Network", "RecentUrls", "");

        PlaylistItem item1{1, "https://stream.playlist.org/feed1.m3u8", "Feed 1", 0, 0, {}};
        controller.model()->addItem(item1);

        bool played1 = controller.playIndex(0);
        QVERIFY(played1);

        // RecentUrls should remain EMPTY because StoreEnteredUrlsOnly is TRUE
        QString recents1 = QString::fromStdString(SettingsManager::instance().getString("Network", "RecentUrls", ""));
        QVERIFY(recents1.isEmpty());

        // Case 2: StoreEnteredUrlsOnly = false
        SettingsManager::instance().setBool("Network", "StoreEnteredUrlsOnly", false);

        PlaylistItem item2{2, "https://stream.playlist.org/feed2.m3u8", "Feed 2", 0, 0, {}};
        controller.model()->addItem(item2);

        bool played2 = controller.playIndex(1);
        QVERIFY(played2);

        // RecentUrls should now CONTAIN feed2 because StoreEnteredUrlsOnly is FALSE
        QString recents2 = QString::fromStdString(SettingsManager::instance().getString("Network", "RecentUrls", ""));
        QVERIFY(recents2.contains("https://stream.playlist.org/feed2.m3u8"));
    }

    void testM3uParsingAndMultiListenerResume() {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());
        QString m3uPath = tmpDir.filePath("sample.m3u8");
        QFile f(m3uPath);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
        f.write("#EXTM3U\n#EXTINF:90,Track Alpha\nsubdir/alpha.mp4\nhttps://example.org/live.m3u8\n");
        f.close();

        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);

        // Register a second state listener (like MainWindow does) and ensure PlaylistController still saves resume pos
        bool externalListenerCalled = false;
        engine.addOnStateChanged([&](PlaybackState st) {
            if (st == PlaybackState::Stopped) externalListenerCalled = true;
        });

        QVERIFY(controller.loadM3u(m3uPath));
        QCOMPARE(controller.model()->rowCount(), 2);
        QCOMPARE(QString::fromStdString(controller.model()->getItem(0)->title), QString("Track Alpha"));
        QVERIFY(QString::fromStdString(controller.model()->getItem(0)->filePath).endsWith("subdir/alpha.mp4"));

        QVERIFY(controller.playIndex(0));
        engine.seek(35.0, true);
        engine.stop();
        QVERIFY(externalListenerCalled);

        int64_t savedPos = 0;
        int64_t savedDur = 0;
        QVERIFY(ResumeStore::instance().getPosition(controller.model()->getItem(0)->filePath, savedPos, savedDur));
        QCOMPARE(savedPos, static_cast<int64_t>(35000));
    }

    void testInsertAfterCurrentAndM3uSave() {
        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);

        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());
        QString a = tmpDir.filePath("a.mp4");
        QString b = tmpDir.filePath("b.mp4");
        QString c = tmpDir.filePath("c.mp4");
        for (const QString& p : {a, b, c}) {
            QFile f(p);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.close();
        }
        controller.addPaths({a, c});
        QVERIFY(controller.playIndex(0));
        controller.insertPathsAfterCurrent({b});
        QCOMPARE(controller.model()->rowCount(), 3);
        QCOMPARE(QString::fromStdString(controller.model()->getItem(1)->filePath), b);

        QString outM3u = tmpDir.filePath("saved.m3u8");
        QVERIFY(controller.saveM3u(outM3u));
        QVERIFY(QFile::exists(outM3u));
    }

    void testPlsAsxWplAndReconcileIndex() {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        QString plsPath = tmpDir.filePath("test.pls");
        {
            QFile f(plsPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            f.write("[playlist]\nFile1=ep1.mkv\nTitle1=Episode 1\nLength1=120\nFile2=https://stream.example.org/ep2.m3u8\nNumberOfEntries=2\n");
        }
        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);
        QVERIFY(controller.loadPls(plsPath));
        QCOMPARE(controller.model()->rowCount(), 2);
        QCOMPARE(QString::fromStdString(controller.model()->getItem(0)->title), QString("Episode 1"));
        QCOMPARE(controller.model()->getItem(0)->durationMs, static_cast<int64_t>(120000));

        QString asxPath = tmpDir.filePath("test.asx");
        {
            QFile f(asxPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            f.write("<ASX version=\"3.0\"><ENTRY><TITLE>Radio Stream</TITLE><REF HREF=\"https://radio.example.org/live\"/></ENTRY></ASX>");
        }
        QVERIFY(controller.loadAsx(asxPath));
        QCOMPARE(controller.model()->rowCount(), 1);
        QCOMPARE(QString::fromStdString(controller.model()->getItem(0)->title), QString("Radio Stream"));

        QString wplPath = tmpDir.filePath("test.wpl");
        {
            QFile f(wplPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
            f.write("<?wpl version=\"1.0\"?><smil><body><seq><media src=\"clipA.mp4\"/><media src=\"clipB.mp4\"/></seq></body></smil>");
        }
        QVERIFY(controller.loadWpl(wplPath));
        QCOMPARE(controller.model()->rowCount(), 2);

        controller.setCurrentIndexExplicit(1);
        QCOMPARE(controller.currentIndex(), 1);
        controller.model()->removeItem(0);
        QCOMPARE(controller.currentIndex(), 0);
    }

    void testCueAndXspfParsingAndShuffleNoRepeat() {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());
        QString flacPath = tmpDir.filePath("album.flac");
        {
            QFile af(flacPath);
            QVERIFY(af.open(QIODevice::WriteOnly));
        }

        QString cuePath = tmpDir.filePath("album.cue");
        {
            QFile cf(cuePath);
            QVERIFY(cf.open(QIODevice::WriteOnly | QIODevice::Text));
            cf.write("PERFORMER \"Artist\"\nFILE \"album.flac\" WAVE\n  TRACK 01 AUDIO\n    TITLE \"Intro\"\n    INDEX 01 00:00:00\n  TRACK 02 AUDIO\n    TITLE \"Main Track\"\n    INDEX 01 01:30:00\n");
        }
        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);
        QVERIFY(controller.loadCue(cuePath));
        QCOMPARE(controller.model()->rowCount(), 2);
        QCOMPARE(controller.model()->getItem(0)->startPosMs, static_cast<int64_t>(0));
        QCOMPARE(controller.model()->getItem(0)->durationMs, static_cast<int64_t>(90000));
        QCOMPARE(controller.model()->getItem(1)->startPosMs, static_cast<int64_t>(90000));
        QCOMPARE(QString::fromStdString(controller.model()->getItem(1)->title), QString("Artist - Main Track"));

        QString xspfPath = tmpDir.filePath("list.xspf");
        {
            QFile xf(xspfPath);
            QVERIFY(xf.open(QIODevice::WriteOnly | QIODevice::Text));
            xf.write("<?xml version=\"1.0\" encoding=\"UTF-8\"?><playlist version=\"1\"><trackList><track><location>album.flac</location><title>Full Album</title><duration>240000</duration></track></trackList></playlist>");
        }
        QVERIFY(controller.loadXspf(xspfPath));
        QCOMPARE(controller.model()->rowCount(), 1);
        QCOMPARE(controller.model()->getItem(0)->durationMs, static_cast<int64_t>(240000));

        // Shuffle with 2 items must never repeat currentIndex immediately
        controller.loadCue(cuePath);
        QVERIFY(controller.playIndex(0));
        controller.setPlaybackOrder(PlaybackOrder::Shuffle);
        QVERIFY(controller.playNext());
        QCOMPARE(controller.currentIndex(), 1);
    }

    void testRound6CueOptionalTokenXspfDecodeAndSortedFolder() {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());

        QDir sub(tmpDir.path());
        QVERIFY(sub.mkpath("subdir"));
        {
            QFile af1(tmpDir.filePath("subdir/track one.flac"));
            QVERIFY(af1.open(QIODevice::WriteOnly));
            QFile af2(tmpDir.filePath("z_last.mp4"));
            QVERIFY(af2.open(QIODevice::WriteOnly));
            QFile af3(tmpDir.filePath("a_first.mp4"));
            QVERIFY(af3.open(QIODevice::WriteOnly));
        }

        // CUE FILE without trailing WAVE token
        QString cuePath = tmpDir.filePath("notype.cue");
        {
            QFile cf(cuePath);
            QVERIFY(cf.open(QIODevice::WriteOnly | QIODevice::Text));
            cf.write("FILE \"subdir/track one.flac\"\n  TRACK 01 AUDIO\n    TITLE \"Solo\"\n    INDEX 01 00:05:00\n");
        }
        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);
        QVERIFY(controller.loadCue(cuePath));
        QCOMPARE(controller.model()->rowCount(), 1);
        QCOMPARE(controller.model()->getItem(0)->startPosMs, static_cast<int64_t>(5000));

        // XSPF with relative %20 percent-encoded path
        QString xspfPath = tmpDir.filePath("encoded.xspf");
        {
            QFile xf(xspfPath);
            QVERIFY(xf.open(QIODevice::WriteOnly | QIODevice::Text));
            xf.write("<?xml version=\"1.0\"?><playlist version=\"1\"><trackList><track><location>subdir/track%20one.flac</location><title>Decoded Track</title></track></trackList></playlist>");
        }
        QVERIFY(controller.loadXspf(xspfPath));
        QCOMPARE(controller.model()->rowCount(), 1);
        QVERIFY(QFileInfo::exists(QString::fromStdString(controller.model()->getItem(0)->filePath)));

        // Deterministic recursive folder sort (a_first.mp4 < subdir/track one.flac < z_last.mp4)
        controller.model()->clear();
        SettingsManager::instance().setBool("Playback", "RecursiveFolderAdd", true);
        controller.addPath(tmpDir.path());
        QVERIFY(controller.model()->rowCount() >= 3);
        QString firstFile = QFileInfo(QString::fromStdString(controller.model()->getItem(0)->filePath)).fileName();
        QCOMPARE(firstFile, QString("a_first.mp4"));
    }

    void testCueResumeIsolationAndRemainingDuration() {
        QTemporaryDir tmpDir;
        QVERIFY(tmpDir.isValid());
        QString audioPath = tmpDir.filePath("album_r7.flac");
        {
            QFile af(audioPath);
            QVERIFY(af.open(QIODevice::WriteOnly));
            af.write("fake flac");
        }
        QString cuePath = tmpDir.filePath("album_r7.cue");
        {
            QFile cf(cuePath);
            QVERIFY(cf.open(QIODevice::WriteOnly | QIODevice::Text));
            cf.write("FILE \"album_r7.flac\" WAVE\n"
                     "  TRACK 01 AUDIO\n"
                     "    TITLE \"Track One\"\n"
                     "    INDEX 01 00:05:00\n"
                     "  TRACK 02 AUDIO\n"
                     "    TITLE \"Track Two\"\n"
                     "    INDEX 01 01:05:00\n");
        }

        ResumeStore::instance().savePosition(audioPath.toStdString(), 90000, 180000);

        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);
        SettingsManager::instance().setBool("Playback", "AutoResume", true);
        QVERIFY(controller.loadCue(cuePath));
        QCOMPARE(controller.model()->rowCount(), 2);

        QVERIFY(controller.playIndex(0));
        QCOMPARE(engine.getCurrentTime(), 5.0);

        // Saving resume must not clobber underlying file's ResumeStore entry for CUE sub-tracks
        engine.seek(25.0, true);
        controller.saveCurrentResumePosition();
        int64_t posMs = 0, durMs = 0;
        QVERIFY(ResumeStore::instance().getPosition(audioPath.toStdString(), posMs, durMs));
        QCOMPARE(posMs, static_cast<int64_t>(90000));

        // Last CUE track duration update must subtract startPosMs (120000 - 65000 = 55000)
        QVERIFY(controller.playIndex(1));
        QCOMPARE(engine.getCurrentTime(), 65.0);
        QCoreApplication::processEvents();
        QCOMPARE(controller.model()->getItem(1)->durationMs, static_cast<int64_t>(55000));
    }

    void testRound8QueueTrackingManualNextAndDragReorder() {
        MockPlaybackEngine engine;
        QVERIFY(engine.initialize());
        PlaylistController controller(&engine);

        PlaylistItem a; a.id = 1; a.filePath = "alpha.mp4"; a.title = "Alpha";
        PlaylistItem b; b.id = 2; b.filePath = "beta.mp4"; b.title = "Beta";
        PlaylistItem c; c.id = 3; c.filePath = "gamma.mp4"; c.title = "Gamma";
        controller.model()->setItems({a, b, c});

        // 1. RepeatOne repeats on EOF/auto next, but manual Next advances to next track
        QVERIFY(controller.playIndex(0));
        controller.setPlaybackOrder(PlaybackOrder::RepeatOne);
        QVERIFY(controller.playNext(false));
        QCOMPARE(controller.currentIndex(), 0);
        QVERIFY(controller.playNext(true));
        QCOMPARE(controller.currentIndex(), 1);
        controller.setPlaybackOrder(PlaybackOrder::Sequential);

        // 2. Enqueue row 2 (gamma.mp4), then delete row 0 (alpha.mp4): queue index must track gamma -> row 1!
        controller.enqueueIndex(2);
        QCOMPARE(controller.playbackQueue().size(), static_cast<size_t>(1));
        QCOMPARE(controller.playbackQueue()[0], 2);
        controller.model()->removeItem(0);
        QCOMPARE(controller.playbackQueue().size(), static_cast<size_t>(1));
        QCOMPARE(controller.playbackQueue()[0], 1);

        // 3. Verify PlaylistModel MIME drag-and-drop reorder moves item cleanly and preserves current item
        QMimeData* mime = controller.model()->mimeData({controller.model()->index(1, 0)});
        QVERIFY(mime != nullptr);
        QVERIFY(controller.model()->dropMimeData(mime, Qt::MoveAction, 0, 0, QModelIndex()));
        QVERIFY(controller.model()->removeRows(2, 1));
        delete mime;
        QCOMPARE(QString::fromStdString(controller.model()->getItem(0)->filePath), QString("gamma.mp4"));
        QCOMPARE(controller.currentIndex(), 1); // beta.mp4 shifted from 0 to 1
    }
};

QTEST_MAIN(TestPlaylist)
#include "test_playlist.moc"
