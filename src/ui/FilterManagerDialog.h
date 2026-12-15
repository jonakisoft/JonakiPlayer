#pragma once

#include <QDialog>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QStringList>
#include "SkinThemeModel.h"

namespace Jonaki {

class IPlaybackEngine;

/**
 * @brief PotPlayer-style Active Filters / Stream Pipeline Dialog (Ctrl+F).
 *
 * Displays active demuxer, video/audio decoders, active FFmpeg audio/video filters,
 * and stacked GLSL shaders with instant toggle/clear controls.
 */
class FilterManagerDialog : public QDialog {
    Q_OBJECT

public:
    explicit FilterManagerDialog(IPlaybackEngine* engine,
                                 const QStringList& activeShaders,
                                 QWidget* parent = nullptr);

    void applyTheme(const SkinThemeModel& model);

signals:
    void clearShadersRequested();
    void clearAudioFiltersRequested();
    void clearVideoFiltersRequested();

private:
    void setupUi();
    void refreshState();

    IPlaybackEngine* m_engine = nullptr;
    QStringList m_activeShaders;
    QLabel* m_lblDemuxer = nullptr;
    QLabel* m_lblVideoDec = nullptr;
    QLabel* m_lblAudioDec = nullptr;
    QLabel* m_lblAudioFilters = nullptr;
    QLabel* m_lblVideoFilters = nullptr;
    QListWidget* m_shaderList = nullptr;
};

} // namespace Jonaki
