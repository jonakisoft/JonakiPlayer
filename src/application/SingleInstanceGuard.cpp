#include "SingleInstanceGuard.h"
#include "../core/Logger.h"

#include <QLocalServer>
#include <QLocalSocket>
#include <QDir>
#include <QByteArray>
#include <memory>

namespace Jonaki {

SingleInstanceGuard::SingleInstanceGuard(const QString& customServerName, QObject* parent)
    : QObject(parent) {
    if (!customServerName.isEmpty()) {
        m_serverName = customServerName;
    } else {
        QString userHash = QString::number(qHash(QDir::homePath()), 16);
        m_serverName = "JonakiPlayer_SingleInstance_v1_" + userHash;
    }
}

SingleInstanceGuard::~SingleInstanceGuard() {
    release();
}

void SingleInstanceGuard::release() {
    if (m_server) {
        m_server->close();
        m_server.reset();
    }
    if (m_isPrimary) {
        QLocalServer::removeServer(m_serverName);
        m_isPrimary = false;
    }
}

bool SingleInstanceGuard::shouldBypass(const QStringList& args) {
    if (qEnvironmentVariableIsSet("JONAKI_NO_SINGLE_INSTANCE")) {
        return true;
    }
    if (qgetenv("QT_QPA_PLATFORM") == "offscreen") {
        return true;
    }
    for (const QString& arg : args) {
        if (arg == "--new-instance" ||
            arg == "/new" ||
            arg == "--version" || arg == "-v" ||
            arg == "--help" || arg == "-h" ||
            arg == "--capture" ||
            arg == "--telemetry-file" ||
            arg == "--exit-after") {
            return true;
        }
    }
    return false;
}

bool SingleInstanceGuard::tryAcquire(const QStringList& arguments) {
    if (m_serverName.isEmpty()) return true;

    // 1. Attempt connection to existing primary instance
    QLocalSocket socket;
    socket.connectToServer(m_serverName);
    if (socket.waitForConnected(500)) {
        // Connected to primary instance! Forward arguments with an explicit end marker.
        QByteArray payload;
        for (const QString& arg : arguments) {
            payload.append(arg.toUtf8());
            payload.append('\n');
        }
        payload.append("__JONAKI_IPC_END__\n");
        socket.write(payload);
        socket.waitForBytesWritten(1000);
        // Wait for immediate server acknowledgment before disconnecting
        socket.waitForReadyRead(500);
        socket.disconnectFromServer();
        if (socket.state() == QLocalSocket::ConnectedState) {
            socket.waitForDisconnected(500);
        }
        Logger::info("SingleInstanceGuard: Forwarded arguments to primary instance. Exiting secondary process.");
        return false;
    }

    // 2. Failed to connect: we are the primary instance. Clean up any stale socket.
    QLocalServer::removeServer(m_serverName);

    m_server = std::make_unique<QLocalServer>(this);
    if (!m_server->listen(m_serverName)) {
        Logger::warning("SingleInstanceGuard: Failed to listen on " + m_serverName.toStdString() +
                        ": " + m_server->errorString().toStdString());
        // Return true anyway so application starts even if IPC socket cannot be bound
        return true;
    }

    m_isPrimary = true;
    connect(m_server.get(), &QLocalServer::newConnection, this, &SingleInstanceGuard::handleNewConnection);
    Logger::info("SingleInstanceGuard: Primary instance acquired lock on server: " + m_serverName.toStdString());
    return true;
}

void SingleInstanceGuard::handleNewConnection() {
    if (!m_server) return;
    QLocalSocket* socket = m_server->nextPendingConnection();
    if (!socket) return;

    auto buffer = std::make_shared<QByteArray>();
    auto handled = std::make_shared<bool>(false);
    auto processBuffer = [this, socket, buffer, handled](bool forceFlush) {
        if (*handled) return;
        const QByteArray endMarker = "__JONAKI_IPC_END__\n";
        int markerIdx = buffer->indexOf(endMarker);
        if (markerIdx < 0 && !forceFlush) {
            return;
        }

        *handled = true;
        QByteArray frame = (markerIdx >= 0) ? buffer->left(markerIdx) : *buffer;
        buffer->clear();

        QString payload = QString::fromUtf8(frame);
        QStringList args = payload.split('\n', Qt::KeepEmptyParts);
        if (!args.isEmpty() && args.last().isEmpty()) {
            args.removeLast();
        }
        if (markerIdx >= 0 || !args.isEmpty()) {
            emit argumentsReceived(args);
        }
        if (socket->state() == QLocalSocket::ConnectedState) {
            socket->write("ACK\n");
            socket->flush();
        }
    };

    if (socket->bytesAvailable() > 0) {
        buffer->append(socket->readAll());
        processBuffer(false);
    }

    connect(socket, &QLocalSocket::readyRead, this, [socket, buffer, processBuffer]() {
        buffer->append(socket->readAll());
        processBuffer(false);
    });

    connect(socket, &QLocalSocket::disconnected, this, [socket, processBuffer]() {
        processBuffer(true);
        socket->deleteLater();
    });

    if (socket->state() == QLocalSocket::UnconnectedState) {
        processBuffer(true);
        socket->deleteLater();
    }
}

} // namespace Jonaki
