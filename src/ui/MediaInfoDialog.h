#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QPlainTextEdit>
#include "SkinThemeModel.h"

namespace Jonaki {

class IPlaybackEngine;

class MediaInfoDialog : public QDialog {
    Q_OBJECT

public:
    explicit MediaInfoDialog(IPlaybackEngine* engine, QWidget* parent = nullptr);

    void refresh();

private:
    void setupUi();
    void applyTheme(const SkinThemeModel& model);

    IPlaybackEngine* m_engine = nullptr;
    QTabWidget* m_tabs = nullptr;
    QPlainTextEdit* m_txtOverview = nullptr;
    QPlainTextEdit* m_txtStreams = nullptr;
    QPlainTextEdit* m_txtMetadata = nullptr;
};

} // namespace Jonaki
