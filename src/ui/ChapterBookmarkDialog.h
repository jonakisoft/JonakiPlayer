#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QTableWidget>
#include <QLabel>
#include "../playlist/BookmarkManager.h"

namespace Jonaki {

class IPlaybackEngine;
class ThumbnailExtractor;

/**
 * @brief PotPlayer-compatible Chapter & Bookmark Manager modal (H).
 */
class ChapterBookmarkDialog : public QDialog {
    Q_OBJECT

public:
    explicit ChapterBookmarkDialog(IPlaybackEngine* engine,
                                     const QString& mediaPath,
                                     QWidget* parent = nullptr);

signals:
    void bookmarksModified();
    void openUrlRequested(const QString& url);

private:
    void setupUi();
    void reloadTables();
    void updatePreviewForSeconds(double sec);

    IPlaybackEngine* m_engine = nullptr;
    QString m_mediaPath;
    std::vector<MediaBookmark> m_bookmarks;

    QTabWidget* m_tabs = nullptr;
    QTableWidget* m_tblBookmarks = nullptr;
    QTableWidget* m_tblChapters = nullptr;
    QTableWidget* m_tblUrls = nullptr;
    QLabel* m_lblPreview = nullptr;
    QLabel* m_lblPreviewTime = nullptr;
    ThumbnailExtractor* m_thumbExtractor = nullptr;
    bool m_populating = false;
};

} // namespace Jonaki
