#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QPlainTextEdit>
#include <QCheckBox>
#include <QTimer>
#include "SkinThemeModel.h"

namespace Jonaki {

class IPlaybackEngine;

class MediaInfoDialog : public QDialog {
    Q_OBJECT

public:
    explicit MediaInfoDialog(IPlaybackEngine* engine, QWidget* parent = nullptr);

    void refresh();

protected:
    void hideEvent(QHideEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void setupUi();
    void applyTheme(const SkinThemeModel& model);

    IPlaybackEngine* m_engine = nullptr;
    QTabWidget* m_tabs = nullptr;
    QPlainTextEdit* m_txtOverview = nullptr;
    QPlainTextEdit* m_txtStreams = nullptr;
    QPlainTextEdit* m_txtMetadata = nullptr;
    QCheckBox* m_chkAutoRefresh = nullptr;
    QTimer* m_refreshTimer = nullptr;
    QString m_lastOverview;
    QString m_lastStreams;
    QString m_lastMetadata;
};

} // namespace Jonaki
