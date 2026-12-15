#include "BookmarkManager.h"
#include "../network/UrlValidator.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTextStream>
#include <algorithm>

namespace Jonaki {

QString BookmarkManager::pbfPathForMedia(const QString& mediaPath) {
    if (mediaPath.isEmpty() || UrlValidator::isValidMediaUrl(mediaPath)) {
        return {};
    }
    QFileInfo fi(mediaPath);
    return fi.dir().filePath(fi.completeBaseName() + ".pbf");
}

namespace {

struct PbfData {
    std::vector<MediaBookmark> bookmarks;
    std::vector<MediaRepeatSection> repeats;
};

PbfData parsePbfFile(const QString& pbfPath) {
    PbfData data;
    if (pbfPath.isEmpty() || !QFileInfo::exists(pbfPath)) return data;

    QFile file(pbfPath);
    if (!file.open(QIODevice::ReadOnly)) return data;
    QByteArray raw = file.readAll();
    file.close();

    QString content;
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
        content = QString::fromUtf16(reinterpret_cast<const char16_t*>(raw.constData() + 2), (raw.size() - 2) / 2);
    } else {
        content = QString::fromUtf8(raw);
    }

    enum class Section { None, Bookmark, Repeat };
    Section sec = Section::None;
    for (QString line : content.split('\n')) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(';')) continue;
        if (line.startsWith('[') && line.endsWith(']')) {
            if (line.compare("[Bookmark]", Qt::CaseInsensitive) == 0) sec = Section::Bookmark;
            else if (line.compare("[Repeat]", Qt::CaseInsensitive) == 0) sec = Section::Repeat;
            else sec = Section::None;
            continue;
        }
        int eq = line.indexOf('=');
        if (eq <= 0) continue;
        QString val = line.mid(eq + 1);
        if (sec == Section::Bookmark) {
            int star1 = val.indexOf('*');
            if (star1 <= 0) continue;
            bool ok = false;
            int64_t ms = val.left(star1).toLongLong(&ok);
            if (!ok || ms < 0) continue;
            int star2 = val.indexOf('*', star1 + 1);
            QString title = (star2 > star1) ? val.mid(star1 + 1, star2 - star1 - 1) : val.mid(star1 + 1);
            if (title.isEmpty()) {
                int s = static_cast<int>(ms / 1000);
                title = QString::asprintf("Bookmark %02d:%02d:%02d", s / 3600, (s % 3600) / 60, s % 60);
            }
            data.bookmarks.push_back({ms, title});
        } else if (sec == Section::Repeat) {
            // Format: startMs*endMs*title*loopCount*delayMs
            const QStringList parts = val.split('*');
            if (parts.size() < 2) continue;
            bool ok1 = false, ok2 = false;
            int64_t sMs = parts[0].toLongLong(&ok1);
            int64_t eMs = parts[1].toLongLong(&ok2);
            if (!ok1 || !ok2 || eMs <= sMs || sMs < 0) continue;
            MediaRepeatSection r;
            r.startMs = sMs;
            r.endMs = eMs;
            if (parts.size() >= 3) r.title = parts[2].trimmed();
            if (parts.size() >= 4) r.loopCount = std::max(0, parts[3].toInt());
            if (parts.size() >= 5) r.delayMs = std::max(0, parts[4].toInt());
            if (r.title.isEmpty()) {
                int s1 = static_cast<int>(sMs / 1000), s2 = static_cast<int>(eMs / 1000);
                r.title = QString::asprintf("Section %02d:%02d-%02d:%02d", s1 / 60, s1 % 60, s2 / 60, s2 % 60);
            }
            data.repeats.push_back(std::move(r));
        }
    }

    std::sort(data.bookmarks.begin(), data.bookmarks.end(), [](const MediaBookmark& a, const MediaBookmark& b) {
        return a.timeMs < b.timeMs;
    });
    std::sort(data.repeats.begin(), data.repeats.end(), [](const MediaRepeatSection& a, const MediaRepeatSection& b) {
        return a.startMs < b.startMs;
    });
    return data;
}

bool writePbfFile(const QString& pbfPath, const PbfData& data) {
    if (pbfPath.isEmpty()) return false;
    if (data.bookmarks.empty() && data.repeats.empty()) {
        if (QFileInfo::exists(pbfPath)) return QFile::remove(pbfPath);
        return true;
    }
    QFile file(pbfPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&file);
    if (!data.bookmarks.empty()) {
        out << "[Bookmark]\n";
        for (size_t i = 0; i < data.bookmarks.size(); ++i) {
            QString cleanTitle = data.bookmarks[i].title;
            cleanTitle.replace('*', ' ').replace('\n', ' ').replace('\r', ' ');
            out << i << "=" << data.bookmarks[i].timeMs << "*" << cleanTitle << "*\n";
        }
    }
    if (!data.repeats.empty()) {
        out << "[Repeat]\n";
        for (size_t i = 0; i < data.repeats.size(); ++i) {
            QString cleanTitle = data.repeats[i].title;
            cleanTitle.replace('*', ' ').replace('\n', ' ').replace('\r', ' ');
            out << i << "=" << data.repeats[i].startMs << "*" << data.repeats[i].endMs
                << "*" << cleanTitle << "*" << data.repeats[i].loopCount << "*" << data.repeats[i].delayMs << "\n";
        }
    }
    return true;
}

} // namespace

std::vector<MediaBookmark> BookmarkManager::loadBookmarks(const QString& mediaPath) {
    return parsePbfFile(pbfPathForMedia(mediaPath)).bookmarks;
}

bool BookmarkManager::saveBookmarks(const QString& mediaPath, const std::vector<MediaBookmark>& bookmarks) {
    QString pbf = pbfPathForMedia(mediaPath);
    if (pbf.isEmpty()) return false;
    PbfData data = parsePbfFile(pbf);
    data.bookmarks = bookmarks;
    std::sort(data.bookmarks.begin(), data.bookmarks.end(), [](const MediaBookmark& a, const MediaBookmark& b) {
        return a.timeMs < b.timeMs;
    });
    return writePbfFile(pbf, data);
}

bool BookmarkManager::addBookmark(const QString& mediaPath, int64_t timeMs, const QString& title) {
    if (timeMs < 0) timeMs = 0;
    auto list = loadBookmarks(mediaPath);
    QString lbl = title.trimmed();
    if (lbl.isEmpty()) {
        int sec = static_cast<int>(timeMs / 1000);
        lbl = QString::asprintf("Bookmark %02d:%02d:%02d", sec / 3600, (sec % 3600) / 60, sec % 60);
    }
    list.push_back({timeMs, lbl});
    return saveBookmarks(mediaPath, list);
}

bool BookmarkManager::removeBookmark(const QString& mediaPath, int index) {
    auto list = loadBookmarks(mediaPath);
    if (index < 0 || index >= static_cast<int>(list.size())) return false;
    list.erase(list.begin() + index);
    return saveBookmarks(mediaPath, list);
}

std::vector<MediaRepeatSection> BookmarkManager::loadRepeatSections(const QString& mediaPath) {
    return parsePbfFile(pbfPathForMedia(mediaPath)).repeats;
}

bool BookmarkManager::saveRepeatSections(const QString& mediaPath, const std::vector<MediaRepeatSection>& sections) {
    QString pbf = pbfPathForMedia(mediaPath);
    if (pbf.isEmpty()) return false;
    PbfData data = parsePbfFile(pbf);
    data.repeats = sections;
    std::sort(data.repeats.begin(), data.repeats.end(), [](const MediaRepeatSection& a, const MediaRepeatSection& b) {
        return a.startMs < b.startMs;
    });
    return writePbfFile(pbf, data);
}

bool BookmarkManager::addRepeatSection(const QString& mediaPath, const MediaRepeatSection& section) {
    if (section.endMs <= section.startMs) return false;
    auto list = loadRepeatSections(mediaPath);
    MediaRepeatSection s = section;
    if (s.title.trimmed().isEmpty()) {
        int s1 = static_cast<int>(s.startMs / 1000), s2 = static_cast<int>(s.endMs / 1000);
        s.title = QString::asprintf("Section %02d:%02d-%02d:%02d", s1 / 60, s1 % 60, s2 / 60, s2 % 60);
    }
    list.push_back(std::move(s));
    return saveRepeatSections(mediaPath, list);
}

bool BookmarkManager::removeRepeatSection(const QString& mediaPath, int index) {
    auto list = loadRepeatSections(mediaPath);
    if (index < 0 || index >= static_cast<int>(list.size())) return false;
    list.erase(list.begin() + index);
    return saveRepeatSections(mediaPath, list);
}

} // namespace Jonaki
