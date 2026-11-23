#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>

class QLocalServer;
class QLocalSocket;

namespace Jonaki {

/**
 * @brief Cross-platform single-instance guard and argument forwarding coordinator.
 *
 * Employs QLocalServer and QLocalSocket to ensure only one primary instance of
 * JonakiPlayer runs per desktop user session, forwarding launch arguments
 * (files, URLs) to the active window when subsequent instances are launched.
 */
class SingleInstanceGuard : public QObject {
    Q_OBJECT

public:
    explicit SingleInstanceGuard(const QString& customServerName = QString(), QObject* parent = nullptr);
    ~SingleInstanceGuard() override;

    /**
     * @brief Attempts to acquire the single-instance lock.
     * @param arguments Command-line arguments to forward if secondary.
     * @return true if this process is the primary instance and should proceed with UI,
     *         false if this process is a secondary instance and has forwarded arguments.
     */
    bool tryAcquire(const QStringList& arguments);

    /**
     * @brief Checks if single-instance lock should be bypassed (e.g., test/benchmark/headless).
     */
    static bool shouldBypass(const QStringList& args);

    /**
     * @brief Returns the active server name.
     */
    QString serverName() const { return m_serverName; }

    /**
     * @brief Closes and unregisters the server.
     */
    void release();

signals:
    /**
     * @brief Emitted in the primary instance when a secondary instance sends launch arguments.
     */
    void argumentsReceived(const QStringList& arguments);

private slots:
    void handleNewConnection();

private:
    QString m_serverName;
    std::unique_ptr<QLocalServer> m_server;
    bool m_isPrimary{false};
};

} // namespace Jonaki
