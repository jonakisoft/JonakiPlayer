#pragma once

#include <QDialog>
#include <QComboBox>
#include <QListWidget>
#include <QLabel>
#include <atomic>
#include <thread>
#include <vector>

namespace Jonaki {

class IPlaybackEngine;

/**
 * @brief Interactive PotPlayer-style Scene Browser thumbnail grid (Shift+Z / Alt+Z).
 */
class SceneBrowserDialog : public QDialog {
    Q_OBJECT

public:
    explicit SceneBrowserDialog(IPlaybackEngine* engine,
                                const QString& mediaPath,
                                const QString& subtitlePath,
                                int initialMode = 0,
                                QWidget* parent = nullptr,
                                double subDelaySec = 0.0,
                                int subStreamIndex = 0);
    ~SceneBrowserDialog() override;

private:
    void setupUi(int initialMode);
    void rebuildScenes();
    void stopWorker();

    IPlaybackEngine* m_engine = nullptr;
    QString m_mediaPath;
    QString m_subtitlePath;
    double m_subDelaySec = 0.0;
    int m_subStreamIndex = 0;

    QComboBox* m_cmbMode = nullptr;
    QComboBox* m_cmbInterval = nullptr;
    QListWidget* m_listScenes = nullptr;
    QLabel* m_lblStatus = nullptr;

    std::atomic<bool> m_cancel{false};
    std::atomic<uint64_t> m_generation{0};
    std::thread m_worker;
};

} // namespace Jonaki
