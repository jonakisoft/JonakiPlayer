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

std::vector<MediaBookmark> BookmarkManager::loadBookmarks(const QString& mediaPath) {
    std::vector<MediaBookmark> list;
    QString pbf = pbfPathForMedia(mediaPath);
    if (pbf.isEmpty() || !QFileInfo::exists(pbf)) return list;

    QFile file(pbf);
    if (!file.open(QIODevice::ReadOnly)) return list;
    QByteArray raw = file.readAll();
    file.close();

    QString content;
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
        content = QString::fromUtf16(reinterpret_cast<const char16_t*>(raw.constData() + 2), (raw.size() - 2) / 2);
    } else {
        content = QString::fromUtf8(raw);
    }

    bool inBookmark = false;
    const QStringList lines = content.split('\n');
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(';')) continue;
        if (line.startsWith('[') && line.endsWith(']')) {
            inBookmark = (line.compare("[Bookmark]", Qt::CaseInsensitive) == 0);
            continue;
        }
        if (!inBookmark) continue;
        int eq = line.indexOf('=');
        if (eq <= 0) continue;
        QString val = line.mid(eq + 1);
        int star1 = val.indexOf('*');
        if (star1 <= 0) continue;
        bool ok = false;
        int64_t ms = val.left(star1).toLongLong(&ok);
        if (!ok || ms < 0) continue;
        int star2 = val.indexOf('*', star1 + 1);
        QString title = (star2 > star1) ? val.mid(star1 + 1, star2 - star1 - 1) : val.mid(star1 + 1);
        if (title.isEmpty()) {
            int sec = static_cast<int>(ms / 1000);
            title = QString::asprintf("Bookmark %02d:%02d:%02d", sec / 3600, (sec % 3600) / 60, sec % 60);
        }
        list.push_back({ms, title});
    }

    std::sort(list.begin(), list.end(), [](const MediaBookmark& a, const MediaBookmark& b) {
        return a.timeMs < b.timeMs;
    });
    return list;
}

bool BookmarkManager::saveBookmarks(const QString& mediaPath, const std::vector<MediaBookmark>& bookmarks) {
    QString pbf = pbfPathForMedia(mediaPath);
    if (pbf.isEmpty()) return false;

    if (bookmarks.empty()) {
        if (QFileInfo::exists(pbf)) return QFile::remove(pbf);
        return true;
    }

    QFile file(pbf);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&file);
    out << "[Bookmark]\n";
    for (size_t i = 0; i < bookmarks.size(); ++i) {
        QString cleanTitle = bookmarks[i].title;
        cleanTitle.replace('*', ' ').replace('\n', ' ').replace('\r', ' ');
        out << i << "=" << bookmarks[i].timeMs << "*" << cleanTitle << "*\n";
    }
    return true;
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
    std::sort(list.begin(), list.end(), [](const MediaBookmark& a, const MediaBookmark& b) {
        return a.timeMs < b.timeMs;
    });
    return saveBookmarks(mediaPath, list);
}

bool BookmarkManager::removeBookmark(const QString& mediaPath, int index) {
    auto list = loadBookmarks(mediaPath);
    if (index < 0 || index >= static_cast<int>(list.size())) return false;
    list.erase(list.begin() + index);
    return saveBookmarks(mediaPath, list);
}

} // namespace Jonaki
