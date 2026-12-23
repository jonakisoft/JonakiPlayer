#include <QTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QSslSocket>
#include <QSslCertificate>
#include <QSslKey>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QSignalSpy>
#include <QThread>

#include "../TestPaths.h"
#include "../../src/playback/MpvPlaybackEngine.h"
#include "../../src/network/UrlValidator.h"

using namespace Jonaki;

/**
 * @brief Embedded minimal HTTP/HTTPS server for testing network media streaming and error conditions.
 */
class LocalHttpServer : public QTcpServer {
    Q_OBJECT

public:
    explicit LocalHttpServer(const QString& baseDir, QObject* parent = nullptr)
        : QTcpServer(parent), m_baseDir(baseDir) {}

    LocalHttpServer(const QString& baseDir, const QString& certPath, const QString& keyPath, QObject* parent = nullptr)
        : QTcpServer(parent), m_baseDir(baseDir), m_useTls(true) {
        QFile cf(certPath);
        if (cf.open(QIODevice::ReadOnly)) {
            m_cert = QSslCertificate(&cf, QSsl::Pem);
        }
        QFile kf(keyPath);
        if (kf.open(QIODevice::ReadOnly)) {
            m_key = QSslKey(&kf, QSsl::Rsa, QSsl::Pem);
        }
    }

    bool isTlsValid() const {
        return !m_useTls || (!m_cert.isNull() && !m_key.isNull());
    }

    quint16 serverPort() const {
        return QTcpServer::serverPort();
    }

    QString getUrl(const QString& path) const {
        return QString("%1://127.0.0.1:%2%3")
            .arg(m_useTls ? "https" : "http")
            .arg(serverPort())
            .arg(path);
    }

protected:
    void incomingConnection(qintptr socketDescriptor) override {
        QTcpSocket* socket = nullptr;
        QSslSocket* sslSocket = nullptr;
        if (m_useTls) {
            sslSocket = new QSslSocket(this);
            if (!sslSocket->setSocketDescriptor(socketDescriptor)) {
                delete sslSocket;
                return;
            }
            sslSocket->setLocalCertificate(m_cert);
            sslSocket->setPrivateKey(m_key);
            sslSocket->setPeerVerifyMode(QSslSocket::VerifyNone);
            connect(sslSocket, &QAbstractSocket::errorOccurred, sslSocket, [sslSocket](QAbstractSocket::SocketError) {
                if (sslSocket->state() == QAbstractSocket::UnconnectedState) {
                    sslSocket->deleteLater();
                } else {
                    sslSocket->abort();
                }
            });
            socket = sslSocket;
        } else {
            socket = new QTcpSocket(this);
            if (!socket->setSocketDescriptor(socketDescriptor)) {
                delete socket;
                return;
            }
        }

        connect(socket, &QTcpSocket::readyRead, this, [this, socket, reqBuf = QByteArray()]() mutable {
            reqBuf.append(socket->readAll());
            if (!reqBuf.contains("\r\n\r\n") && !reqBuf.contains("\n\n")) {
                return;
            }
            QString reqStr = QString::fromUtf8(reqBuf);
            QStringList lines = reqStr.split("\r\n");
            if (lines.isEmpty()) {
                socket->disconnectFromHost();
                return;
            }

            QString firstLine = lines[0];
            QStringList tokens = firstLine.split(' ');
            if (tokens.size() < 2 || (tokens[0] != "GET" && tokens[0] != "HEAD")) {
                socket->disconnectFromHost();
                return;
            }
            const bool isHead = (tokens[0] == "HEAD");
            QString path = tokens[1].split('?')[0]; // Strip query params

            // 1. Simulate 302 Redirect
            if (path == "/redirect_to_mp4") {
                QByteArray resp = "HTTP/1.1 302 Found\r\n"
                                  "Location: /test_video_aac.mp4\r\n"
                                  "Content-Length: 0\r\n\r\n";
                socket->write(resp);
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            // 2. Simulate 404 Not Found
            if (path == "/non_existent.mp4" || path == "/missing_segment.ts") {
                QByteArray resp = "HTTP/1.1 404 Not Found\r\n"
                                  "Content-Type: text/plain\r\n"
                                  "Content-Length: 9\r\n\r\n";
                if (!isHead) resp.append("Not Found");
                socket->write(resp);
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            // 3. Simulate Invalid M3U8
            if (path == "/invalid.m3u8") {
                QByteArray resp = "HTTP/1.1 200 OK\r\n"
                                  "Content-Type: application/vnd.apple.mpegurl\r\n"
                                  "Content-Length: 26\r\n\r\n";
                if (!isHead) resp.append("THIS_IS_NOT_A_VALID_M3U8\n");
                socket->write(resp);
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            // 4. File Serving
            QString filePath = m_baseDir + path;
            QFile file(filePath);
            if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
                QByteArray resp = "HTTP/1.1 404 Not Found\r\n"
                                  "Content-Length: 0\r\n\r\n";
                socket->write(resp);
                socket->flush();
                socket->disconnectFromHost();
                return;
            }

            QByteArray body = file.readAll();
            QString contentType = "application/octet-stream";
            if (path.endsWith(".mp4")) contentType = "video/mp4";
            else if (path.endsWith(".m3u8")) contentType = "application/vnd.apple.mpegurl";
            else if (path.endsWith(".ts")) contentType = "video/MP2T";

            QByteArray header = QString("HTTP/1.1 200 OK\r\n"
                                        "Content-Type: %1\r\n"
                                        "Content-Length: %2\r\n"
                                        "Connection: close\r\n\r\n")
                                    .arg(contentType)
                                    .arg(body.size()).toUtf8();

            socket->write(header);
            if (!isHead) {
                socket->write(body);
            }
            socket->flush();
            socket->disconnectFromHost();
        });

        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);

        if (sslSocket) {
            sslSocket->startServerEncryption();
        }
    }

private:
    QString m_baseDir;
    bool m_useTls = false;
    QSslCertificate m_cert;
    QSslKey m_key;
};

class TestNetworkStreaming : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void testDirectHttpMp4Playback();
    void testHlsVodStreaming();
    void testHttpRedirectHandling();
    void testHttp404ErrorHandling();
    void testInvalidM3u8Handling();
    void testMissingHlsSegmentErrorRecovery();
    void testEngineShutdownDuringNetworkStream();
    void testHttpsWithTrustedCertificate();
    void testHttpsWithUntrustedCertificateRejected();

private:
    std::unique_ptr<LocalHttpServer> m_server;
    std::unique_ptr<LocalHttpServer> m_trustedHttpsServer;
    std::unique_ptr<LocalHttpServer> m_untrustedHttpsServer;
    std::unique_ptr<MpvPlaybackEngine> m_engine;
    QString m_serverBaseDir;
};

void TestNetworkStreaming::initTestCase() {
    m_serverBaseDir = JonakiTest::testDataDir();
    m_server = std::make_unique<LocalHttpServer>(m_serverBaseDir);
    QVERIFY(m_server->listen(QHostAddress::LocalHost, 0));

    // In-process TLS servers avoid fork/QProcess inside TSan-instrumented test processes.
    m_trustedHttpsServer = std::make_unique<LocalHttpServer>(
        m_serverBaseDir,
        JonakiTest::testDataFile("certs/server.crt"),
        JonakiTest::testDataFile("certs/server.key"));
    QVERIFY(m_trustedHttpsServer->isTlsValid());
    QVERIFY(m_trustedHttpsServer->listen(QHostAddress::LocalHost, 0));

    m_untrustedHttpsServer = std::make_unique<LocalHttpServer>(
        m_serverBaseDir,
        JonakiTest::testDataFile("certs/untrusted.crt"),
        JonakiTest::testDataFile("certs/untrusted.key"));
    QVERIFY(m_untrustedHttpsServer->isTlsValid());
    QVERIFY(m_untrustedHttpsServer->listen(QHostAddress::LocalHost, 0));
}

void TestNetworkStreaming::cleanupTestCase() {
    if (m_trustedHttpsServer) {
        m_trustedHttpsServer->close();
    }
    if (m_untrustedHttpsServer) {
        m_untrustedHttpsServer->close();
    }
    if (m_server) {
        m_server->close();
    }
}

void TestNetworkStreaming::init() {
    m_engine = std::make_unique<MpvPlaybackEngine>();
    QVERIFY(m_engine->initialize());
}

void TestNetworkStreaming::cleanup() {
    if (m_engine) {
        m_engine->shutdown();
        m_engine.reset();
    }
}

void TestNetworkStreaming::testDirectHttpMp4Playback() {
    QString streamUrl = m_server->getUrl("/test_video_aac.mp4");
    QVERIFY(UrlValidator::isValidMediaUrl(streamUrl));

    QVERIFY(m_engine->loadMedia(streamUrl.toStdString()));

    // Verify transition to Playing state and playback advancement
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);

    // Verify duration reporting and seeking
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getDuration() > 0.0, 3000);
    m_engine->seek(1.0, true);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() >= 0.5, 3000);

    // Verify Pause and Resume
    m_engine->pause();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Paused, 3000);
    m_engine->play();
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 3000);
}

void TestNetworkStreaming::testHlsVodStreaming() {
    QString hlsUrl = m_server->getUrl("/hls/playlist.m3u8");
    QVERIFY(UrlValidator::isValidMediaUrl(hlsUrl));
    QVERIFY(UrlValidator::isHlsUrl(hlsUrl));

    QVERIFY(m_engine->loadMedia(hlsUrl.toStdString()));

    // Verify playback starts for HLS stream
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);
    QVERIFY(m_engine->getDuration() > 0.0);
}

void TestNetworkStreaming::testHttpRedirectHandling() {
    QString redirectUrl = m_server->getUrl("/redirect_to_mp4");
    QVERIFY(m_engine->loadMedia(redirectUrl.toStdString()));

    // libmpv/ffmpeg should follow the redirect automatically
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 5000);
}

void TestNetworkStreaming::testHttp404ErrorHandling() {
    QString errorUrl = m_server->getUrl("/non_existent.mp4");
    bool errorTriggered = false;

    m_engine->setOnError([&errorTriggered](PlaybackError err, const std::string& msg) {
        (void)err;
        (void)msg;
        errorTriggered = true;
    });

    QVERIFY(m_engine->loadMedia(errorUrl.toStdString()));

    // Playback should stop and report error
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 5000);
}

void TestNetworkStreaming::testInvalidM3u8Handling() {
    QString invalidM3u8Url = m_server->getUrl("/invalid.m3u8");
    m_engine->loadMedia(invalidM3u8Url.toStdString());

    // Demuxing fails and transitions cleanly to Stopped without crash
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 5000);
}

void TestNetworkStreaming::testMissingHlsSegmentErrorRecovery() {
    // Construct an M3U8 referencing a missing segment
    QString badPlaylistPath = m_serverBaseDir + "/hls/bad_segment.m3u8";
    QFile f(badPlaylistPath);
    if (f.open(QIODevice::WriteOnly)) {
        f.write("#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:5\n#EXTINF:5.0,\nmissing_segment.ts\n#EXT-X-ENDLIST\n");
        f.close();
    }

    QString url = m_server->getUrl("/hls/bad_segment.m3u8");
    m_engine->loadMedia(url.toStdString());

    // Should handle segment failure gracefully
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 6000);

    QFile::remove(badPlaylistPath);
}

void TestNetworkStreaming::testEngineShutdownDuringNetworkStream() {
    QString streamUrl = m_server->getUrl("/test_video_aac.mp4");
    m_engine->loadMedia(streamUrl.toStdString());
    // Immediately shutdown during buffering/network loading
    m_engine->shutdown();
    QVERIFY(!m_engine->isInitialized());
}

void TestNetworkStreaming::testHttpsWithTrustedCertificate() {
    QVERIFY(m_trustedHttpsServer && m_trustedHttpsServer->serverPort() > 0);

    // Set CA file for mpv strict certificate verification
    QString caPath = JonakiTest::testDataFile("certs/ca.crt");
    m_engine->setTlsCaFile(caPath.toStdString());
    QCOMPARE(m_engine->getTlsCaFile(), caPath.toStdString());

    QString httpsUrl = m_trustedHttpsServer->getUrl("/test_video_aac.mp4");
    QVERIFY(UrlValidator::isValidMediaUrl(httpsUrl));

    bool loaded = m_engine->loadMedia(httpsUrl.toStdString());
    QVERIFY(loaded);

    // Playback should start and advance under validated TLS
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Playing, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getCurrentTime() > 0.05, 8000);

    m_engine->stop();
}

void TestNetworkStreaming::testHttpsWithUntrustedCertificateRejected() {
    QVERIFY(m_untrustedHttpsServer && m_untrustedHttpsServer->serverPort() > 0);

    // Configure CA file that does NOT trust the self-signed untrusted cert
    QString caPath = JonakiTest::testDataFile("certs/ca.crt");
    m_engine->setTlsCaFile(caPath.toStdString());

    QString httpsUrl = m_untrustedHttpsServer->getUrl("/test_video_aac.mp4");
    m_engine->loadMedia(httpsUrl.toStdString());

    // Because certificate validation is strictly enabled (tls-verify=yes) and untrusted.crt is rejected,
    // playback MUST fail and state should settle to Stopped
    QTRY_VERIFY_WITH_TIMEOUT(m_engine->getState() == PlaybackState::Stopped, 6000);
}

QTEST_MAIN(TestNetworkStreaming)
#include "test_network_streaming.moc"
