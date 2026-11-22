#pragma once

#include <QApplication>
#include <memory>
#include <QString>

class QTimer;

namespace Jonaki {

class MainWindow;

class JonakiApplication : public QApplication {
    Q_OBJECT

public:
    JonakiApplication(int& argc, char** argv);
    ~JonakiApplication() override;

    bool init();

private:
    void initTelemetryLogging();
    void recordTelemetrySample();

    std::unique_ptr<MainWindow> m_mainWindow;
    std::unique_ptr<QTimer> m_telemetryTimer;
    QString m_telemetryFilePath;
    int m_telemetryIntervalMs{250};
    bool m_loopMedia{false};
    qint64 m_benchmarkStartTimeMs{0};
    qint64 m_lastCpuTimeMs{0};
    qint64 m_lastWallTimeMs{0};
};

} // namespace Jonaki
