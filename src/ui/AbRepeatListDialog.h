#pragma once

#include <QDialog>
#include <QSpinBox>
#include <QTableWidget>
#include <QLabel>
#include "../playlist/BookmarkManager.h"

namespace Jonaki {

class IPlaybackEngine;

/**
 * @brief PotPlayer-compatible A-B Repeat Finite Loop & Multi-Section Manager (Shift+\).
 */
class AbRepeatListDialog : public QDialog {
    Q_OBJECT

public:
    explicit AbRepeatListDialog(IPlaybackEngine* engine,
                                const QString& mediaPath,
                                QWidget* parent = nullptr);

signals:
    void sectionsModified();

private:
    void setupUi();
    void reloadSections();

    IPlaybackEngine* m_engine = nullptr;
    QString m_mediaPath;
    std::vector<MediaRepeatSection> m_sections;

    QLabel* m_lblActiveRange = nullptr;
    QSpinBox* m_spnLoopCount = nullptr;
    QSpinBox* m_spnEndDelayMs = nullptr;
    QTableWidget* m_table = nullptr;
};

} // namespace Jonaki
