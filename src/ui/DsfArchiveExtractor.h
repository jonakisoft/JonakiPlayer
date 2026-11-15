#pragma once

#include <QString>
#include <QStringList>
#include <QDir>
#include <QFileInfo>
#include <cstdint>

namespace Jonaki {

/**
 * @brief Result object returned by DsfArchiveExtractor.
 */
struct ExtractionResult {
    bool success{false};
    QString errorMessage;
    QString extractedDirectory;
    int fileCount{0};
    qint64 totalExtractedBytes{0};
    QStringList extractedFiles;
    QStringList warnings;
};

/**
 * @brief Secure clean-room extractor for Daum/Kakao PotPlayer .dsf / .zip skin archives.
 *
 * Implements strict defense against:
 * - Zip Slip path traversal (../, absolute paths, drive letters)
 * - Decompression bombs (max 50 MB total, max 20 MB per file, max 100:1 ratio)
 * - Archive resource exhaustion (max 150 files)
 * - Duplicate archive entries
 * - Symlink and directory traversal
 * - Corrupted or truncated archives
 *
 * Employs isolated temporary directory extraction with atomic promotion.
 */
class DsfArchiveExtractor {
public:
    static constexpr qint64 MaxTotalExtractedBytes = 50 * 1024 * 1024; // 50 MB
    static constexpr qint64 MaxSingleFileBytes    = 20 * 1024 * 1024; // 20 MB
    static constexpr int    MaxFileCount          = 150;
    static constexpr int    MaxDecompressionRatio = 100; // 100:1

    DsfArchiveExtractor() = default;

    /**
     * @brief Securely extracts an archive into destinationDir.
     * @param archivePath Path to .dsf or .zip archive file.
     * @param destinationDir Destination directory for extracted skin assets.
     * @return ExtractionResult with success flag and diagnostics.
     */
    static ExtractionResult extractArchive(const QString& archivePath, const QString& destinationDir);

    /**
     * @brief Validates an individual archive entry path against path traversal.
     * Rejects drive letters, absolute paths, and '..' / '.' segments.
     */
    static bool isPathSafe(const QString& entryName, QString* outSanitized = nullptr);
};

} // namespace Jonaki
