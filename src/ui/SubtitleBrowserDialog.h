#pragma once

#include <QDialog>
#include <QLineEdit>
#include <QTableWidget>
#include <QLabel>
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
 * with live search, double-click seek, and sync controls.
 */
class SubtitleBrowserDialog : public QDialog {
    Q_OBJECT

public:
    explicit SubtitleBrowserDialog(IPlaybackEngine* engine,
                                   SubtitleManager* subtitles,
                                   const QString& subtitlePath,
                                   QWidget* parent = nullptr);

    static std::vector<SubtitleCue> parseSubtitleFile(const QString& path);

private:
    void setupUi();
    void populateTable(const QString& filter = QString());
    void applyTheme(const SkinThemeModel& model);

    IPlaybackEngine* m_engine = nullptr;
    SubtitleManager* m_subtitles = nullptr;
    QString m_subtitlePath;
    std::vector<SubtitleCue> m_cues;

    QLineEdit* m_txtSearch = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_lblSync = nullptr;
};

} // namespace Jonaki
