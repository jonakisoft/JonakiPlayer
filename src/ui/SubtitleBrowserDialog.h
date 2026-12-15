#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QTableWidget>
#include <QLabel>
#include <QTimer>
#include <QComboBox>
#include "SkinThemeModel.h"

namespace Jonaki {

class IPlaybackEngine;
class SubtitleManager;

struct SubtitleCue {
    double startSec = 0.0;
    double endSec = 0.0;
    QString text;
};

/**
 * @brief Clean-room Subtitle Browser / Sync Editor (Alt+E) displaying parsed cues
 * with live search, encoding selection, FPS timing scaling, append/merge,
 * embedded track extraction, inline editing, SRT export, and active-cue tracking.
 */
class SubtitleBrowserDialog : public QDialog {
    Q_OBJECT

public:
    explicit SubtitleBrowserDialog(IPlaybackEngine* engine,
                                   SubtitleManager* subtitles,
                                   const QString& subtitlePath,
                                   QWidget* parent = nullptr);

    static std::vector<SubtitleCue> parseSubtitleFile(const QString& path,
                                                      double fps = 23.976,
                                                      const QString& encoding = QStringLiteral("UTF-8"));
    static std::vector<SubtitleCue> parseEmbeddedSubtitles(const QString& mediaPath, int subStreamIndex = 0);
    static bool saveSubtitleQuick(IPlaybackEngine* engine, const QString& subtitlePath, bool asVideoName, QWidget* parent = nullptr, bool forceSaveAsDialog = false);
    static bool convertSubtitleFpsDialog(IPlaybackEngine* engine, const QString& subtitlePath, QWidget* parent = nullptr);

private:
    void setupUi();
    void populateTable(const QString& filter = QString());
    void scaleCueTimings(double factor);
    void appendSubtitleFile();
    bool writeSrtFile(const QString& outPath);
    void saveSrtInPlace();
    void saveAsVideoNameSrt();
    void exportSrt();
    void highlightCurrentCue();
    void applyTheme(const SkinThemeModel& model);

    IPlaybackEngine* m_engine = nullptr;
    SubtitleManager* m_subtitles = nullptr;
    QString m_subtitlePath;
    std::vector<SubtitleCue> m_cues;

    QLineEdit* m_txtSearch = nullptr;
    QComboBox* m_cmbEmbTrack = nullptr;
    QComboBox* m_cmbEncoding = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_lblSync = nullptr;
    QTimer* m_highlightTimer = nullptr;
    bool m_populating = false;
};

} // namespace Jonaki
