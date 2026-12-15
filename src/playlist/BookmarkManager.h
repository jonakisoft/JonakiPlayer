#pragma once

#include <QString>
#include <vector>
#include <cstdint>

namespace Jonaki {

struct MediaBookmark {
    int64_t timeMs = 0;
    QString title;
};

struct MediaRepeatSection {
    int64_t startMs = 0;
    int64_t endMs = 0;
    int loopCount = 0; // 0 = infinite
    int delayMs = 0;
    QString title;
};

/**
 * @brief Clean-room reader/writer for PotPlayer-compatible .pbf bookmark & repeat section files.
 */
class BookmarkManager {
public:
    static QString pbfPathForMedia(const QString& mediaPath);
    static std::vector<MediaBookmark> loadBookmarks(const QString& mediaPath);
    static bool saveBookmarks(const QString& mediaPath, const std::vector<MediaBookmark>& bookmarks);
    static bool addBookmark(const QString& mediaPath, int64_t timeMs, const QString& title = QString());
    static bool removeBookmark(const QString& mediaPath, int index);

    static std::vector<MediaRepeatSection> loadRepeatSections(const QString& mediaPath);
    static bool saveRepeatSections(const QString& mediaPath, const std::vector<MediaRepeatSection>& sections);
    static bool addRepeatSection(const QString& mediaPath, const MediaRepeatSection& section);
    static bool removeRepeatSection(const QString& mediaPath, int index);
};

} // namespace Jonaki
