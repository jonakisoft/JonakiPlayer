#include <QTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <atomic>
#include <memory>
#include <string>

#include "../TestPaths.h"
#include "../../src/playback/MpvPlaybackEngine.h"
#include "../../src/settings/SettingsManager.h"
#include "../../src/core/Logger.h"

using namespace Jonaki;

/**
 * @brief Embedded minimal HTTP fault server for simulating network errors.
 */
class LocalFaultServer : public QTcpServer {
    Q_OBJECT

public:
    explicit LocalFaultServer(const QString& validVideoPath, QObject* parent = nullptr)
        : QTcpServer(parent), m_validVideoPath(validVideoPath) {}

    quint16 serverPort() const {
        return QTcpServer::serverPort();
    }

    QString getUrl(const QString& path) const {
        return QString("http://127.0.0.1:%1%2").arg(serverPort()).arg(path);
    }

protected:
    void incomingConnection(qintptr socketDescriptor) override {
        auto* socket = new QTcpSocket(this);
        if (!socket->setSocketDescriptor(socketDescriptor)) {
            delete socket;
            return;
        }

        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            QByteArray req = socket->readAll();
            QString reqStr = QString::fromUtf8(req);
            QStringList lines = reqStr.split("\r\n");
            if (lines.isEmpty()) {
                socket->disconnectFromHost();
                return;
            }

            QString firstLine = lines[0];
            QStringList tokens = firstLine.split(' ');
            if (tokens.size() < 2 || tokens[0] != "GET") {
                socket->disconnectFromHost();
                return;
            }

            QString path = tokens[1].split('?')[0];

            if (path == "/404.mp4") {
                QByteArray resp = "HTTP/1.1 404 Not Found\r\n"
                                  "Content-Type: text/plain\r\n"
                                  "Content-Length: 9\r\n\r\nNot Found";
                socket->write(resp);
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            if (path == "/500.mp4") {
                QByteArray resp = "HTTP/1.1 500 Internal Server Error\r\n"
                                  "Content-Type: text/plain\r\n"
                                  "Content-Length: 14\r\n\r\nInternal Error";
                socket->write(resp);
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            if (path == "/drop_stream.mp4") {
                // Send headers and partial content, then abruptly disconnect
                QByteArray resp = "HTTP/1.1 200 OK\r\n"
                                  "Content-Type: video/mp4\r\n"
                                  "Content-Length: 1048576\r\n\r\n";
                resp.append(QByteArray(1024, '\0'));
                socket->write(resp);
                socket->flush();
                socket->abort();
                return;
            }

            if (path == "/valid.mp4") {
                QFile file(m_validVideoPath);
                if (file.open(QIODevice::ReadOnly)) {
                    QByteArray data = file.readAll();
                    QByteArray resp = QString("HTTP/1.1 200 OK\r\n"
                                              "Content-Type: video/mp4\r\n"
                                              "Content-Length: %1\r\n\r\n")
                                          .arg(data.size()).toUtf8();
                    resp.append(data);
                    socket->write(resp);
                    socket->flush();
                } else {
                    socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n");
                    socket->flush();
                }
                socket->disconnectFromHost();
                return;
            }

            socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n");
            socket->flush();
            socket->disconnectFromHost();
        });
    }

private:
    QString m_validVideoPath;
};

class TestCorruptedMedia : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    // 1. Zero-byte, one-byte, all-zeros
    void testZeroByteFile();
    void testOneByteFile();
    void testAllZeros1MbFile();

    // 2. Truncated containers
    void testTruncatedMp4Files();
    void testTruncatedMkvAndAvi();

    // 3. Damaged headers
    void testDamagedFtypAndMoov();
    void testDamagedEbmlAndRiff();

    // 4. Corrupted bitstreams
    void testCorruptedH264Bitstream();
    void testCorruptedHevcBitstream();

    // 5. Unsupported formats
    void testUnsupportedCodecFourcc();

    // 6. Vanishing / Inaccessible file
    void testVanishingAndInaccessibleFile();

    // 7. Malformed subtitles
    void testMalformedSubtitlesResilience();

    // 8. Network fault injection
    void testNetworkHttp404();
    void testNetworkHttp500();
    void testNetworkInterruptedStream();
    void testInvalidTlsCertificate();

    // 9. Hardware decoder fallback & profiles
    void testHwdecExplicitSoftware();
    void testHwdecAutoSafeH264();
    void testHwdecUnsupportedBackendFallback();
    void testHwdecUnsupportedProfileSoftwareTakeover();
    void testHwdecCorruptedBitstreamVsContext();

private:
    void verifyRecovery();

    QString m_validVideoPath;
    QString m_fuzzedDir;
    std::unique_ptr<MpvPlaybackEngine> m_engine;
    std::unique_ptr<LocalFaultServer> m_faultServer;
};

void TestCorruptedMedia::initTestCase() {
    SettingsManager::instance().resetToDefaults();

    QDir testDataDir(JonakiTest::testDataDir());
    m_validVideoPath = testDataDir.absoluteFilePath("test_video_aac.mp4");
    QVERIFY2(QFile::exists(m_validVideoPath), "test_video_aac.mp4 must exist");

    m_fuzzedDir = testDataDir.absoluteFilePath("fuzzed");
    QVERIFY2(QDir(m_fuzzedDir).exists(), "tests/test_data/fuzzed directory must exist");

    m_faultServer = std::make_unique<LocalFaultServer>(m_validVideoPath);
    QVERIFY2(m_faultServer->listen(QHostAddress::LocalHost, 0), "LocalFaultServer must bind to localhost");
}

void TestCorruptedMedia::cleanupTestCase() {
    if (m_faultServer) {
        m_faultServer->close();
        m_faultServer.reset();
    }
    SettingsManager::instance().resetToDefaults();
}

void TestCorruptedMedia::init() {
    m_engine = std::make_unique<MpvPlaybackEngine>();
    QVERIFY(m_engine->initialize());
}

void TestCorruptedMedia::cleanup() {
    if (m_engine) {
        m_engine->setOnStateChanged(nullptr);
        m_engine->setOnError(nullptr);
        m_engine->shutdown();
        m_engine.reset();
    }
}

void TestCorruptedMedia::verifyRecovery() {
    QTest::qWait(200);
    auto playing = std::make_shared<std::atomic<bool>>(false);
    m_engine->setOnError(nullptr);
    m_engine->setOnStateChanged([playing](PlaybackState st) {
        if (st == PlaybackState::Playing) {
            playing->store(true);
        }
    });

    QVERIFY(m_engine->loadMedia(m_validVideoPath.toStdString()));
    QTRY_VERIFY_WITH_TIMEOUT(playing->load() || m_engine->getState() == PlaybackState::Playing, 5000);
    m_engine->play();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);

    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);
    m_engine->setOnStateChanged(nullptr);
    QTest::qWait(100);
}

void TestCorruptedMedia::testZeroByteFile() {
    QString zeroByteFile = m_fuzzedDir + "/zero_byte.mp4";
    QVERIFY(QFile::exists(zeroByteFile));

    std::atomic<bool> errorEmitted{false};
    PlaybackError capturedError = PlaybackError::None;
    m_engine->setOnError([&](PlaybackError err, const std::string&) {
        capturedError = err;
        errorEmitted.store(true);
    });

    m_engine->loadMedia(zeroByteFile.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 4000);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testOneByteFile() {
    QString oneByteFile = m_fuzzedDir + "/one_byte.mp4";
    QVERIFY(QFile::exists(oneByteFile));

    std::atomic<bool> errorEmitted{false};
    m_engine->setOnError([&](PlaybackError, const std::string&) {
        errorEmitted.store(true);
    });

    m_engine->loadMedia(oneByteFile.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 4000);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testAllZeros1MbFile() {
    QString zerosFile = m_fuzzedDir + "/all_zeros_1mb.mp4";
    QVERIFY(QFile::exists(zerosFile));

    std::atomic<bool> errorEmitted{false};
    m_engine->setOnError([&](PlaybackError, const std::string&) {
        errorEmitted.store(true);
    });

    m_engine->loadMedia(zerosFile.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 4000);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testTruncatedMp4Files() {
    QStringList truncatedFiles = {
        m_fuzzedDir + "/truncated_5pct.mp4",
        m_fuzzedDir + "/truncated_25pct.mp4",
        m_fuzzedDir + "/truncated_50pct.mp4",
        m_fuzzedDir + "/truncated_90pct.mp4"
    };

    for (const QString& file : truncatedFiles) {
        QVERIFY(QFile::exists(file));
        auto finishedOrStopped = std::make_shared<std::atomic<bool>>(false);

        m_engine->setOnStateChanged([finishedOrStopped](PlaybackState st) {
            if (st == PlaybackState::Stopped) {
                finishedOrStopped->store(true);
            }
        });

        m_engine->loadMedia(file.toStdString());
        QTest::qWait(800);

        // Regardless of whether mpv demuxes or fails immediately, engine must remain stable
        m_engine->stop();
        QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);
        m_engine->setOnStateChanged(nullptr);

        verifyRecovery();
    }
}

void TestCorruptedMedia::testTruncatedMkvAndAvi() {
    QStringList truncatedFiles = {
        m_fuzzedDir + "/truncated_50pct.mkv",
        m_fuzzedDir + "/truncated_50pct.avi"
    };

    for (const QString& file : truncatedFiles) {
        if (!QFile::exists(file)) continue;

        m_engine->loadMedia(file.toStdString());
        QTest::qWait(800);

        m_engine->stop();
        QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);
        QTest::qWait(200);

        verifyRecovery();
    }
}

void TestCorruptedMedia::testDamagedFtypAndMoov() {
    QStringList damagedHeaders = {
        m_fuzzedDir + "/damaged_ftyp.mp4",
        m_fuzzedDir + "/damaged_moov.mp4"
    };

    for (const QString& file : damagedHeaders) {
        QVERIFY(QFile::exists(file));
        std::atomic<bool> errorEmitted{false};

        m_engine->setOnError([&](PlaybackError, const std::string&) {
            errorEmitted.store(true);
        });

        m_engine->loadMedia(file.toStdString());
        QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 4000);
        QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

        verifyRecovery();
    }
}

void TestCorruptedMedia::testDamagedEbmlAndRiff() {
    QStringList damagedHeaders = {
        m_fuzzedDir + "/damaged_ebml.mkv",
        m_fuzzedDir + "/damaged_riff.avi"
    };

    for (const QString& file : damagedHeaders) {
        if (!QFile::exists(file)) continue;

        std::atomic<bool> errorEmitted{false};
        m_engine->setOnError([&](PlaybackError, const std::string&) {
            errorEmitted.store(true);
        });

        m_engine->loadMedia(file.toStdString());
        QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 4000);
        QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

        verifyRecovery();
    }
}

void TestCorruptedMedia::testCorruptedH264Bitstream() {
    QString corruptedNal = m_fuzzedDir + "/corrupted_nal_h264.mp4";
    QVERIFY(QFile::exists(corruptedNal));

    // Feeding corrupt NAL bitstream must not crash the process or hang the decoder
    m_engine->loadMedia(corruptedNal.toStdString());
    QTest::qWait(1000);

    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);

    verifyRecovery();
}

void TestCorruptedMedia::testCorruptedHevcBitstream() {
    QString corruptedHevc = m_fuzzedDir + "/corrupted_hevc.mp4";
    if (!QFile::exists(corruptedHevc)) return;

    m_engine->loadMedia(corruptedHevc.toStdString());
    QTest::qWait(1000);

    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);

    verifyRecovery();
}

void TestCorruptedMedia::testUnsupportedCodecFourcc() {
    QString unsupportedAvi = m_fuzzedDir + "/unsupported_fourcc.avi";
    if (!QFile::exists(unsupportedAvi)) return;

    std::atomic<bool> errorEmitted{false};
    m_engine->setOnError([&](PlaybackError, const std::string&) {
        errorEmitted.store(true);
    });

    m_engine->loadMedia(unsupportedAvi.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 5000);
    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);

    verifyRecovery();
}

void TestCorruptedMedia::testVanishingAndInaccessibleFile() {
    QString tempPath = QDir::temp().absoluteFilePath("jonaki_vanishing_test.mp4");
    QFile::copy(m_validVideoPath, tempPath);
    QVERIFY(QFile::exists(tempPath));

    // Remove file immediately to simulate disappearing media
    QFile::remove(tempPath);
    QVERIFY(!QFile::exists(tempPath));

    std::atomic<bool> errorEmitted{false};
    PlaybackError capturedError = PlaybackError::None;
    m_engine->setOnError([&](PlaybackError err, const std::string&) {
        capturedError = err;
        errorEmitted.store(true);
    });

    m_engine->loadMedia(tempPath.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load(), 3000);
    QCOMPARE(capturedError, PlaybackError::FileNotFound);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testMalformedSubtitlesResilience() {
    QVERIFY(m_engine->loadMedia(m_validVideoPath.toStdString()));
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);

    QString badUtf8 = m_fuzzedDir + "/corrupted_utf8.srt";
    QString badAss = m_fuzzedDir + "/truncated_styles.ass";
    QString badTime = m_fuzzedDir + "/invalid_timestamps.srt";

    // Load each malformed subtitle file into live playback
    m_engine->loadExternalSubtitle(badUtf8.toStdString());
    QTest::qWait(200);

    m_engine->loadExternalSubtitle(badAss.toStdString());
    QTest::qWait(200);

    m_engine->loadExternalSubtitle(badTime.toStdString());
    QTest::qWait(200);

    // Engine must remain playing and fully functional
    QCOMPARE(m_engine->getState(), PlaybackState::Playing);

    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);
}

void TestCorruptedMedia::testNetworkHttp404() {
    QString url = m_faultServer->getUrl("/404.mp4");
    std::atomic<bool> errorEmitted{false};
    PlaybackError capturedError = PlaybackError::None;

    m_engine->setOnError([&](PlaybackError err, const std::string&) {
        capturedError = err;
        errorEmitted.store(true);
    });

    m_engine->loadMedia(url.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load(), 5000);
    QCOMPARE(capturedError, PlaybackError::NetworkError);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testNetworkHttp500() {
    QString url = m_faultServer->getUrl("/500.mp4");
    std::atomic<bool> errorEmitted{false};
    PlaybackError capturedError = PlaybackError::None;

    m_engine->setOnError([&](PlaybackError err, const std::string&) {
        capturedError = err;
        errorEmitted.store(true);
    });

    m_engine->loadMedia(url.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load(), 5000);
    QCOMPARE(capturedError, PlaybackError::NetworkError);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testNetworkInterruptedStream() {
    QString url = m_faultServer->getUrl("/drop_stream.mp4");
    m_engine->loadMedia(url.toStdString());

    // Wait for the drop to be processed by mpv demuxer
    QTest::qWait(1500);

    // Engine must handle abrupt socket disconnect cleanly
    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);

    verifyRecovery();
}

void TestCorruptedMedia::testInvalidTlsCertificate() {
    // Attempt HTTPS connection to HTTP fault server (handshake protocol mismatch)
    QString url = QString("https://127.0.0.1:%1/test_video_aac.mp4").arg(m_faultServer->serverPort());
    std::atomic<bool> errorEmitted{false};

    m_engine->setOnError([&](PlaybackError, const std::string&) {
        errorEmitted.store(true);
    });

    m_engine->loadMedia(url.toStdString());
    QTRY_VERIFY_WITH_TIMEOUT(errorEmitted.load() || m_engine->getState() == PlaybackState::Stopped, 5000);
    QCOMPARE(m_engine->getState(), PlaybackState::Stopped);

    verifyRecovery();
}

void TestCorruptedMedia::testHwdecExplicitSoftware() {
    // Test Case 1: Explicit Software Decoding
    m_engine->setHwdecProfile("no");
    QVERIFY(m_engine->loadMedia(m_validVideoPath.toStdString()));
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);

    QCOMPARE(m_engine->getRequestedHwdecProfile(), std::string("no"));
    QCOMPARE(m_engine->getActiveHwdecDecoder(), std::string("no"));

    m_engine->stop();
}

void TestCorruptedMedia::testHwdecAutoSafeH264() {
    // Test Case 2: Successful Hardware Decoder Initialization on H.264
    m_engine->setHwdecProfile("auto-safe");
    QVERIFY(m_engine->loadMedia(m_validVideoPath.toStdString()));
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);

    // Active decoder must be queried without crash (e.g. "d3d11va", "d3d11va-copy", "dxva2", or "no")
    std::string active = m_engine->getActiveHwdecDecoder();
    QVERIFY(!active.empty());

    m_engine->stop();
}

void TestCorruptedMedia::testHwdecUnsupportedBackendFallback() {
    // Test Case 3: Unsupported / Unavailable Hardware Backend
#ifdef _WIN32
    m_engine->setHwdecProfile("vaapi");
#else
    m_engine->setHwdecProfile("d3d11va");
#endif
    QVERIFY(m_engine->loadMedia(m_validVideoPath.toStdString()));
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);

    // Must cleanly fall back to software decoding without crashing
    QCOMPARE(m_engine->getActiveHwdecDecoder(), std::string("no"));

    m_engine->stop();
}

void TestCorruptedMedia::testHwdecUnsupportedProfileSoftwareTakeover() {
    // Test Case 4: Hardware Decoder Init Failure on Unsupported Codec (HEVC on Haswell HD 4400)
    QString hevcFile = m_fuzzedDir + "/base_hevc.mp4";
    if (!QFile::exists(hevcFile)) return;

    m_engine->setHwdecProfile("auto-safe");
    QVERIFY(m_engine->loadMedia(hevcFile.toStdString()));
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);

    // On Intel HD Graphics 4400 (Haswell), HEVC hardware decode is absent in silicon.
    // hwdec-current must report "no", and software decoding must take over seamlessly.
    std::string active = m_engine->getActiveHwdecDecoder();
    QCOMPARE(active, std::string("no"));

    m_engine->stop();
}

void TestCorruptedMedia::testHwdecCorruptedBitstreamVsContext() {
    // Test Case 6: Corrupted Bitstream Handling vs Decoder Fallback
    QString corruptedNal = m_fuzzedDir + "/corrupted_nal_h264.mp4";
    QVERIFY(QFile::exists(corruptedNal));

    m_engine->setHwdecProfile("auto-safe");
    m_engine->loadMedia(corruptedNal.toStdString());
    QTest::qWait(1000);

    // Decoder handles bitstream error without hanging or crashing
    m_engine->stop();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 3000);

    verifyRecovery();
}

QTEST_MAIN(TestCorruptedMedia)
#include "test_corrupted_media.moc"
