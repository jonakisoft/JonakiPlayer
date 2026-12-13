#pragma once

#include <QString>
#include <vector>
#include <cstdint>

namespace Jonaki {

struct MediaBookmark {
    int64_t timeMs = 0;
    QString title;
};

/**
 * @brief Clean-room reader/writer for PotPlayer-compatible .pbf bookmark files.
 */
class BookmarkManager {
public:
    static QString pbfPathForMedia(const QString& mediaPath);
    static std::vector<MediaBookmark> loadBookmarks(const QString& mediaPath);
    static bool saveBookmarks(const QString& mediaPath, const std::vector<MediaBookmark>& bookmarks);
    static bool addBookmark(const QString& mediaPath, int64_t timeMs, const QString& title = QString());
    static bool removeBookmark(const QString& mediaPath, int index);
};

} // namespace Jonaki
