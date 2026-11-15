#include "DsfArchiveExtractor.h"
#include "../core/Logger.h"

#include <QFile>
#include <QTemporaryDir>
#include <QSet>
#include <QDirIterator>
#include <QRegularExpression>
#include <zlib.h>
#include <vector>

namespace Jonaki {

static inline uint16_t readLE16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

static inline uint32_t readLE32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

bool DsfArchiveExtractor::isPathSafe(const QString& entryName, QString* outSanitized) {
    QString normalized = entryName.trimmed();
    normalized.replace('\\', '/');

    if (normalized.isEmpty()) {
        return false;
    }

    // Reject null bytes
    if (normalized.contains(QChar('\0'))) {
        return false;
    }

    // Reject Windows drive letters (e.g. C:, D:)
    static const QRegularExpression driveRegex("^[a-zA-Z]:");
    if (driveRegex.match(normalized).hasMatch() || normalized.contains(':')) {
        return false;
    }

    // Reject absolute paths
    if (normalized.startsWith('/') || normalized.startsWith("//")) {
        return false;
    }

    // Reject directory traversal segments and Windows reserved DOS device names
    static const QRegularExpression dosDeviceRegex(
        R"(^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(\..*)?$)",
        QRegularExpression::CaseInsensitiveOption);

    QStringList segments = normalized.split('/', Qt::SkipEmptyParts);
    for (const auto& seg : segments) {
        if (seg == ".." || seg == ".") {
            return false;
        }
        if (dosDeviceRegex.match(seg).hasMatch()) {
            return false;
        }
    }

    QString clean = QDir::cleanPath(normalized);
    if (clean.startsWith("../") || clean == ".." || clean.startsWith('/')) {
        return false;
    }

    if (outSanitized) {
        *outSanitized = clean;
    }
    return true;
}

ExtractionResult DsfArchiveExtractor::extractArchive(const QString& archivePath, const QString& destinationDir) {
    ExtractionResult result;

    QFile archiveFile(archivePath);
    if (!archiveFile.open(QIODevice::ReadOnly)) {
        result.errorMessage = QString("Cannot open archive file: %1").arg(archivePath);
        return result;
    }

    qint64 fileSize = archiveFile.size();
    if (fileSize < 22) { // 22 is minimum End of Central Directory size
        result.errorMessage = "Malformed archive: file too small or truncated";
        return result;
    }

    // 1. Locate End of Central Directory (EOCD) record
    // EOCD signature is 0x06054b50 (PK\x05\x06)
    qint64 searchLimit = std::min<qint64>(fileSize, 65557); // max comment length is 65535 + 22
    qint64 searchStart = fileSize - searchLimit;

    if (!archiveFile.seek(searchStart)) {
        result.errorMessage = "Failed to seek archive file during EOCD search";
        return result;
    }

    QByteArray tailData = archiveFile.read(searchLimit);
    qint64 eocdOffset = -1;
    for (qint64 i = tailData.size() - 22; i >= 0; --i) {
        if (readLE32(reinterpret_cast<const uint8_t*>(tailData.constData() + i)) == 0x06054b50) {
            eocdOffset = searchStart + i;
            break;
        }
    }

    if (eocdOffset < 0) {
        result.errorMessage = "Malformed archive: End of Central Directory record not found";
        return result;
    }

    // Read EOCD record
    if (!archiveFile.seek(eocdOffset)) {
        result.errorMessage = "Failed to seek to EOCD record";
        return result;
    }
    QByteArray eocdData = archiveFile.read(22);
    if (eocdData.size() < 22) {
        result.errorMessage = "Truncated EOCD record";
        return result;
    }

    const uint8_t* eocdPtr = reinterpret_cast<const uint8_t*>(eocdData.constData());
    uint16_t totalEntries = readLE16(eocdPtr + 10);
    uint32_t cdSize = readLE32(eocdPtr + 12);
    uint32_t cdOffset = readLE32(eocdPtr + 16);

    // Reject ZIP64 archive extensions
    if (totalEntries == 0xFFFF || cdSize == 0xFFFFFFFF || cdOffset == 0xFFFFFFFF) {
        result.errorMessage = "ZIP64 archives are not supported for skin files";
        return result;
    }

    if (eocdOffset >= 20) {
        if (archiveFile.seek(eocdOffset - 20)) {
            QByteArray locBytes = archiveFile.read(4);
            if (locBytes.size() == 4 && readLE32(reinterpret_cast<const uint8_t*>(locBytes.constData())) == 0x07064b50) {
                result.errorMessage = "ZIP64 archives are not supported for skin files";
                return result;
            }
        }
    }

    if (totalEntries > MaxFileCount) {
        result.errorMessage = QString("Archive entry count (%1) exceeds safety limit of %2")
                                  .arg(totalEntries).arg(MaxFileCount);
        return result;
    }

    if (static_cast<qint64>(cdOffset) + cdSize > fileSize) {
        result.errorMessage = "Malformed archive: central directory bounds exceed file size";
        return result;
    }

    // 2. Set up isolated temporary staging directory
    QTemporaryDir stagingDir;
    if (!stagingDir.isValid()) {
        result.errorMessage = "Failed to create secure temporary extraction directory";
        return result;
    }
    QString stagingPath = QDir::cleanPath(stagingDir.path());
    QString stagingCanonical = QDir(stagingPath).canonicalPath();
    if (stagingCanonical.isEmpty()) {
        stagingCanonical = stagingPath;
    }

    // 3. First Pass: Validate Central Directory entries
    struct EntryMeta {
        QString originalName;
        QString sanitizedName;
        uint16_t method{0};
        uint32_t crc{0};
        uint32_t compressedSize{0};
        uint32_t uncompressedSize{0};
        uint32_t localOffset{0};
        bool isDirectory{false};
    };

    std::vector<EntryMeta> entries;
    entries.reserve(totalEntries);

    if (!archiveFile.seek(cdOffset)) {
        result.errorMessage = "Failed to seek to Central Directory";
        return result;
    }

    QByteArray cdData = archiveFile.read(cdSize);
    if (cdData.size() < static_cast<int>(cdSize)) {
        result.errorMessage = "Truncated Central Directory";
        return result;
    }

    const uint8_t* cdPtr = reinterpret_cast<const uint8_t*>(cdData.constData());
    qint64 cdPos = 0;
    qint64 cumulativeBytes = 0;
    QSet<QString> seenNormalizedEntries;

    for (int i = 0; i < totalEntries; ++i) {
        if (cdPos + 46 > cdSize) {
            result.errorMessage = "Malformed archive: unexpected EOF in Central Directory header";
            return result;
        }

        const uint8_t* header = cdPtr + cdPos;
        if (readLE32(header) != 0x02014b50) {
            result.errorMessage = QString("Malformed central directory signature at entry %1").arg(i);
            return result;
        }

        uint16_t flags = readLE16(header + 8);
        uint16_t method = readLE16(header + 10);
        uint32_t crc = readLE32(header + 16);
        uint32_t compSize = readLE32(header + 20);
        uint32_t uncompSize = readLE32(header + 24);
        uint16_t fnLen = readLE16(header + 28);
        uint16_t extraLen = readLE16(header + 30);
        uint16_t commentLen = readLE16(header + 32);
        uint32_t extAttr = readLE32(header + 38);
        uint32_t localOffset = readLE32(header + 42);

        // Reject encrypted entries
        if (flags & 0x0001) {
            result.errorMessage = "Encrypted archives are not supported for skin files";
            return result;
        }

        // Reject ZIP64 entry fields
        if (compSize == 0xFFFFFFFF || uncompSize == 0xFFFFFFFF || localOffset == 0xFFFFFFFF) {
            result.errorMessage = "ZIP64 archives are not supported for skin files";
            return result;
        }

        // Reject symlinks and reparse points (POSIX S_IFLNK = 0120000 = 0xA000 in high 16 bits)
        if (((extAttr >> 16) & 0xF000) == 0xA000) {
            result.errorMessage = "Symbolic links and reparse points are not supported in skin archives";
            return result;
        }

        cdPos += 46;
        if (cdPos + fnLen > cdSize) {
            result.errorMessage = "Malformed entry: filename extends beyond Central Directory";
            return result;
        }

        QString entryName = QString::fromUtf8(reinterpret_cast<const char*>(cdPtr + cdPos), fnLen);
        cdPos += fnLen + extraLen + commentLen;

        // Path safety & Zip Slip validation
        QString sanitized;
        if (!isPathSafe(entryName, &sanitized)) {
            result.errorMessage = QString("Zip Slip / Path traversal attempt detected: %1").arg(entryName);
            return result;
        }

        // Canonical destination path verification
        QString candidateTarget = QDir::cleanPath(stagingPath + "/" + sanitized);
        if (!candidateTarget.startsWith(stagingCanonical + "/") && candidateTarget != stagingCanonical) {
            result.errorMessage = QString("Zip Slip: Entry resolves outside staging boundary: %1").arg(entryName);
            return result;
        }

        // Duplicate entry detection
        QString normKey = sanitized.toLower();
        if (seenNormalizedEntries.contains(normKey)) {
            result.errorMessage = QString("Duplicate archive entry detected: %1").arg(entryName);
            return result;
        }
        seenNormalizedEntries.insert(normKey);

        bool isDir = entryName.endsWith('/') || entryName.endsWith('\\');

        // Size & bomb validation
        if (!isDir) {
            if (uncompSize > MaxSingleFileBytes) {
                result.errorMessage = QString("File '%1' exceeds maximum single file limit (%2 MB)")
                                          .arg(entryName).arg(MaxSingleFileBytes / (1024 * 1024));
                return result;
            }

            cumulativeBytes += uncompSize;
            if (cumulativeBytes > MaxTotalExtractedBytes) {
                result.errorMessage = QString("Total archive extraction exceeds safety limit of %1 MB")
                                          .arg(MaxTotalExtractedBytes / (1024 * 1024));
                return result;
            }

            if (compSize > 0 && uncompSize > 65536) {
                qint64 ratio = static_cast<qint64>(uncompSize) / compSize;
                if (ratio > MaxDecompressionRatio) {
                    result.errorMessage = QString("Decompression bomb detected in '%1' (compression ratio %2:1 exceeds %3:1 limit)")
                                              .arg(entryName).arg(ratio).arg(MaxDecompressionRatio);
                    return result;
                }
            }
        }

        EntryMeta meta;
        meta.originalName = entryName;
        meta.sanitizedName = sanitized;
        meta.method = method;
        meta.crc = crc;
        meta.compressedSize = compSize;
        meta.uncompressedSize = uncompSize;
        meta.localOffset = localOffset;
        meta.isDirectory = isDir;
        entries.push_back(meta);
    }

    // 4. Second Pass: Extract entries into staging directory
    int extractedCount = 0;
    qint64 totalExtracted = 0;
    QStringList extractedFiles;

    for (const auto& entry : entries) {
        QString destFilePath = QDir::cleanPath(stagingPath + "/" + entry.sanitizedName);

        if (entry.isDirectory) {
            if (!QDir().mkpath(destFilePath)) {
                result.errorMessage = QString("Failed to create directory: %1").arg(entry.sanitizedName);
                return result;
            }
            continue;
        }

        // Ensure parent directory exists
        QFileInfo fi(destFilePath);
        if (!QDir().mkpath(fi.dir().absolutePath())) {
            result.errorMessage = QString("Failed to create parent directory for: %1").arg(entry.sanitizedName);
            return result;
        }

        // Seek to local header
        if (!archiveFile.seek(entry.localOffset)) {
            result.errorMessage = QString("Failed to seek to local header for: %1").arg(entry.sanitizedName);
            return result;
        }

        QByteArray localHdr = archiveFile.read(30);
        if (localHdr.size() < 30 || readLE32(reinterpret_cast<const uint8_t*>(localHdr.constData())) != 0x04034b50) {
            result.errorMessage = QString("Malformed local header signature for: %1").arg(entry.sanitizedName);
            return result;
        }

        const uint8_t* lptr = reinterpret_cast<const uint8_t*>(localHdr.constData());
        uint16_t localFnLen = readLE16(lptr + 26);
        uint16_t localExtraLen = readLE16(lptr + 28);
        qint64 dataOffset = static_cast<qint64>(entry.localOffset) + 30 + localFnLen + localExtraLen;

        if (!archiveFile.seek(dataOffset)) {
            result.errorMessage = QString("Failed to seek to data for: %1").arg(entry.sanitizedName);
            return result;
        }

        QByteArray compressedBytes = archiveFile.read(entry.compressedSize);
        if (compressedBytes.size() != static_cast<int>(entry.compressedSize)) {
            result.errorMessage = QString("Truncated compressed data for: %1").arg(entry.sanitizedName);
            return result;
        }

        QByteArray uncompressedBytes;
        if (entry.method == 0) { // Stored
            uncompressedBytes = compressedBytes;
        } else if (entry.method == 8) { // Deflated
            uncompressedBytes.resize(entry.uncompressedSize);

            z_stream strm{};
            strm.zalloc = Z_NULL;
            strm.zfree = Z_NULL;
            strm.opaque = Z_NULL;
            strm.avail_in = entry.compressedSize;
            strm.next_in = reinterpret_cast<Bytef*>(compressedBytes.data());
            strm.avail_out = entry.uncompressedSize;
            strm.next_out = reinterpret_cast<Bytef*>(uncompressedBytes.data());

            // -MAX_WBITS specifies raw deflate without zlib/gzip headers
            if (inflateInit2(&strm, -MAX_WBITS) != Z_OK) {
                result.errorMessage = QString("Failed to initialize zlib decompressor for: %1").arg(entry.sanitizedName);
                return result;
            }

            int ret = inflate(&strm, Z_FINISH);
            inflateEnd(&strm);

            if (ret != Z_STREAM_END && ret != Z_OK) {
                result.errorMessage = QString("Decompression failed for: %1 (zlib code %2)").arg(entry.sanitizedName).arg(ret);
                return result;
            }

            if (strm.total_out != entry.uncompressedSize) {
                result.errorMessage = QString("Decompressed size mismatch for: %1").arg(entry.sanitizedName);
                return result;
            }
        } else {
            result.errorMessage = QString("Unsupported compression method (%1) for: %2")
                                      .arg(entry.method).arg(entry.sanitizedName);
            return result;
        }

        // Verify CRC-32
        uLong computedCrc = crc32(0L, Z_NULL, 0);
        computedCrc = crc32(computedCrc, reinterpret_cast<const Bytef*>(uncompressedBytes.constData()), uncompressedBytes.size());
        if (computedCrc != entry.crc) {
            result.errorMessage = QString("CRC32 mismatch in extracted file: %1").arg(entry.sanitizedName);
            return result;
        }

        // Write extracted file
        QFile outFile(destFilePath);
        if (!outFile.open(QIODevice::WriteOnly)) {
            result.errorMessage = QString("Failed to write extracted file: %1").arg(destFilePath);
            return result;
        }
        if (outFile.write(uncompressedBytes) != uncompressedBytes.size()) {
            result.errorMessage = QString("Incomplete disk write for: %1").arg(destFilePath);
            return result;
        }
        outFile.close();

        extractedCount++;
        totalExtracted += uncompressedBytes.size();
        extractedFiles.append(entry.sanitizedName);
    }

    archiveFile.close();

    // 5. Atomic Promotion: copy/move staging directory to destinationDir
    QDir targetDir(destinationDir);
    bool targetExisted = targetDir.exists();
    if (!targetExisted) {
        if (!QDir().mkpath(destinationDir)) {
            result.errorMessage = QString("Failed to create final destination directory: %1").arg(destinationDir);
            return result;
        }
    }

    // Copy extracted tree from staging to destination
    QDirIterator it(stagingPath, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString srcPath = it.next();
        QString relativePath = QDir(stagingPath).relativeFilePath(srcPath);
        QString finalPath = QDir::cleanPath(destinationDir + "/" + relativePath);

        QFileInfo srcFi(srcPath);
        if (srcFi.isDir()) {
            QDir().mkpath(finalPath);
        } else {
            QDir().mkpath(QFileInfo(finalPath).dir().absolutePath());
            if (QFile::exists(finalPath)) {
                QFile::remove(finalPath);
            }
            if (!QFile::copy(srcPath, finalPath)) {
                result.errorMessage = QString("Atomic promotion failed copying '%1' to '%2'")
                                          .arg(srcPath).arg(finalPath);
                if (!targetExisted) {
                    QDir(destinationDir).removeRecursively();
                }
                return result;
            }
        }
    }

    result.success = true;
    result.extractedDirectory = destinationDir;
    result.fileCount = extractedCount;
    result.totalExtractedBytes = totalExtracted;
    result.extractedFiles = extractedFiles;
    return result;
}

} // namespace Jonaki
