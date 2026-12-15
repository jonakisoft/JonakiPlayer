#include "FrameCaptureHelper.h"
#include "../settings/SettingsManager.h"
#include "../core/Logger.h"

#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QUuid>
#include <QImage>
#include <QGuiApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QFileDialog>
#include <QTimer>
#include <QPointer>
#include <QDialog>
#include <QFormLayout>
#include <QSpinBox>
#include <QComboBox>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QRegularExpression>
#include <QUrl>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <chrono>

namespace Jonaki {

static std::atomic<int> s_activeCapturesCount{0};
static std::atomic<bool> s_cancellationRequested{false};
static std::mutex s_activeMutex;
static std::condition_variable s_activeCv;
static QPointer<QTimer> s_seqCaptureTimer;
static int s_seqFramesRemaining = 0;
static QString s_lastSavedPath;
static std::mutex s_lastSavedMutex;

int FrameCaptureHelper::activeCapturesCount() {
    return s_activeCapturesCount.load();
}

void FrameCaptureHelper::cancelPendingOperations() {
    s_cancellationRequested.store(true);
    if (s_seqCaptureTimer) {
        s_seqCaptureTimer->stop();
        s_seqCaptureTimer->deleteLater();
        s_seqCaptureTimer = nullptr;
    }
}

bool FrameCaptureHelper::waitForPendingOperations(int timeoutMs) {
    std::unique_lock<std::mutex> lock(s_activeMutex);
    if (s_activeCapturesCount.load() == 0) return true;
    return s_activeCv.wait_for(lock, std::chrono::milliseconds(timeoutMs), []() {
        return s_activeCapturesCount.load() == 0;
    });
}

QString FrameCaptureHelper::defaultCaptureDirectory() {
    QString picDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (picDir.isEmpty()) {
        picDir = QDir::homePath() + "/Pictures";
    }
    return picDir + "/JonakiPlayer";
}

QString FrameCaptureHelper::getCaptureDirectory(IPlaybackEngine* engine) {
    if (SettingsManager::instance().getBool("Capture", "StoreInMediaFolder", false) && engine) {
        QString mediaPath = QString::fromStdString(engine->getDetailedMediaInfo().filePath);
        QFileInfo mi(mediaPath);
        if (!mediaPath.isEmpty() && mi.exists() && mi.isFile()) {
            return mi.absolutePath();
        }
    }
    std::string custom = SettingsManager::instance().getString("Capture", "Directory", "");
    if (!custom.empty()) {
        return QString::fromStdString(custom);
    }
    return defaultCaptureDirectory();
}

void FrameCaptureHelper::setCaptureDirectory(const QString& dir) {
    SettingsManager::instance().setString("Capture", "Directory", dir.toStdString());
}

void FrameCaptureHelper::chooseCaptureDirectory(QWidget* parent) {
    QString dir = QFileDialog::getExistingDirectory(parent, "Select Image Storage Folder", getCaptureDirectory());
    if (!dir.isEmpty()) {
        setCaptureDirectory(dir);
    }
}

QString FrameCaptureHelper::getCaptureFormat() {
    QString fmt = QString::fromStdString(SettingsManager::instance().getString("Capture", "Format", "png")).toLower();
    if (fmt != "png" && fmt != "jpg" && fmt != "bmp") fmt = "png";
    return fmt;
}

void FrameCaptureHelper::setCaptureFormat(const QString& fmt) {
    QString clean = fmt.toLower();
    if (clean != "png" && clean != "jpg" && clean != "bmp") clean = "png";
    SettingsManager::instance().setString("Capture", "Format", clean.toStdString());
}

int FrameCaptureHelper::getCaptureQuality() {
    return std::clamp(SettingsManager::instance().getInt("Capture", "Quality", 92), 10, 100);
}

void FrameCaptureHelper::setCaptureQuality(int quality) {
    SettingsManager::instance().setInt("Capture", "Quality", std::clamp(quality, 10, 100));
}

QString FrameCaptureHelper::getFilenameTemplate() {
    QString tmpl = QString::fromStdString(
        SettingsManager::instance().getString("Capture", "FilenameTemplate", "%title%_%date%_%time%")).trimmed();
    return tmpl.isEmpty() ? QStringLiteral("%title%_%date%_%time%") : tmpl;
}

void FrameCaptureHelper::setFilenameTemplate(const QString& tmpl) {
    QString clean = tmpl.trimmed();
    if (clean.isEmpty()) clean = QStringLiteral("%title%_%date%_%time%");
    SettingsManager::instance().setString("Capture", "FilenameTemplate", clean.toStdString());
}

void FrameCaptureHelper::configureFilenameTemplate(QWidget* parent) {
    bool ok = false;
    QString next = QInputDialog::getText(
        parent,
        "Capture Filename Template",
        "Tokens: %title%, %date%, %time%, %pos%",
        QLineEdit::Normal,
        getFilenameTemplate(),
        &ok).trimmed();
    if (ok && !next.isEmpty()) {
        setFilenameTemplate(next);
    }
}

QString FrameCaptureHelper::generateTemplatedFilePath(IPlaybackEngine* engine, const QString& dirPath, const QString& ext) {
    ensureDirectoryExists(dirPath);
    QString effectiveExt = ext.isEmpty() ? getCaptureFormat() : ext.toLower();
    QString tmpl = getFilenameTemplate();
    QString title = QStringLiteral("Jonaki");
    QString posStr = QStringLiteral("00-00-00");
    if (engine) {
        const auto info = engine->getDetailedMediaInfo();
        QString rawTitle = QString::fromStdString(!info.mediaTitle.empty() ? info.mediaTitle : info.filePath);
        QString base = QFileInfo(rawTitle).completeBaseName();
        if (!base.isEmpty()) title = base;
        int sec = std::max(0, static_cast<int>(engine->getCurrentTime()));
        posStr = QString::asprintf("%02d-%02d-%02d", sec / 3600, (sec % 3600) / 60, sec % 60);
    }
    title.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    const QDateTime now = QDateTime::currentDateTime();
    QString baseName = tmpl;
    baseName.replace("%title%", title, Qt::CaseInsensitive);
    baseName.replace("%date%", now.toString("yyyyMMdd"), Qt::CaseInsensitive);
    baseName.replace("%time%", now.toString("hhmmss_zzz"), Qt::CaseInsensitive);
    baseName.replace("%pos%", posStr, Qt::CaseInsensitive);
    baseName.replace(QRegularExpression(R"([\\/:*?"<>|])"), "_");
    baseName = baseName.trimmed();
    if (baseName.isEmpty()) {
        return generateUniqueFilePath(dirPath, "Jonaki", effectiveExt);
    }
    QString candidate = QString("%1/%2.%3").arg(dirPath, baseName, effectiveExt);
    int counter = 1;
    while (QFileInfo::exists(candidate)) {
        candidate = QString("%1/%2_%3.%4").arg(dirPath, baseName, QString::number(counter).rightJustified(2, '0'), effectiveExt);
        counter++;
    }
    return QDir::toNativeSeparators(candidate);
}

bool FrameCaptureHelper::ensureDirectoryExists(const QString& dirPath) {
    QDir d(dirPath);
    if (!d.exists()) {
        if (!d.mkpath(".")) {
            Logger::error("Failed to create capture directory: " + dirPath.toStdString());
            return false;
        }
    }
    QFileInfo info(dirPath);
    return info.isDir() && info.isWritable();
}

QString FrameCaptureHelper::generateUniqueFilePath(const QString& dirPath, const QString& prefix, const QString& ext) {
    ensureDirectoryExists(dirPath);

    QString effectiveExt = ext.isEmpty() ? getCaptureFormat() : ext.toLower();
    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss_zzz");
    QString baseName = QString("%1_%2").arg(prefix, timestamp);
    QString candidate = QString("%1/%2.%3").arg(dirPath, baseName, effectiveExt);

    // Collision invariant: Never overwrite existing files
    int counter = 1;
    while (QFileInfo::exists(candidate)) {
        candidate = QString("%1/%2_%3.%4").arg(dirPath, baseName, QString::number(counter).rightJustified(2, '0'), effectiveExt);
        counter++;
    }

    return QDir::toNativeSeparators(candidate);
}

static QImage applyAspectCorrectionIfNeeded(IPlaybackEngine* engine, CaptureMode mode, const QImage& src) {
    if (!engine || mode != CaptureMode::Video || src.isNull()) return src;
    const bool correctAr = SettingsManager::instance().getBool("Video", "CorrectAspectOnCapture", true);
    int targetW = 0, targetH = 0;
    const bool ok = correctAr ? engine->getVideoDisplayDimensions(targetW, targetH)
                              : engine->getVideoDimensions(targetW, targetH);
    if (ok && targetW > 0 && targetH > 0 && (src.width() != targetW || src.height() != targetH)) {
        return src.scaled(targetW, targetH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    return src;
}

static bool captureToResolvedPath(IPlaybackEngine* engine, CaptureMode mode, const QString& finalPath, const QString& fmtExt, int quality) {
    const bool needsTranscode = (fmtExt != "png");
    const bool mayRescale = (mode == CaptureMode::Video);
    const QString captureTarget = (needsTranscode || mayRescale)
                                      ? QDir::toNativeSeparators(QDir::tempPath() + "/" +
                                            QString("jonaki_cap_%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
                                      : finalPath;

    s_cancellationRequested.store(false);
    {
        std::lock_guard<std::mutex> lock(s_activeMutex);
        s_activeCapturesCount++;
    }

    bool dispatched = engine->captureFrameAsync(
        captureTarget.toStdString(), mode,
        [captureTarget, finalPath, fmtExt, quality, needsTranscode, mayRescale, mode, engine](bool ok, const std::string& err) {
            {
                std::lock_guard<std::mutex> lock(s_activeMutex);
                s_activeCapturesCount--;
            }
            s_activeCv.notify_all();

            if (s_cancellationRequested.load()) {
                if (QFileInfo::exists(captureTarget)) QFile::remove(captureTarget);
                return;
            }

            bool savedOk = ok && QFileInfo::exists(captureTarget) && QFileInfo(captureTarget).size() > 0;
            if (savedOk && (needsTranscode || mayRescale)) {
                QImage img(captureTarget);
                if (captureTarget != finalPath) {
                    QFile::remove(captureTarget);
                }
                img = applyAspectCorrectionIfNeeded(engine, mode, img);
                const char* qtFmt = (fmtExt == "jpg") ? "JPEG" : ((fmtExt == "bmp") ? "BMP" : "PNG");
                savedOk = !img.isNull() && img.save(finalPath, qtFmt, (fmtExt == "jpg") ? quality : -1);
            }

            if (savedOk && QFileInfo::exists(finalPath) && QFileInfo(finalPath).size() > 0) {
                {
                    std::lock_guard<std::mutex> lastLock(s_lastSavedMutex);
                    s_lastSavedPath = finalPath;
                }
                QString name = QFileInfo(finalPath).fileName();
                if (engine) engine->showOsdMessage("Saved frame: " + name.toStdString(), 2000);
            } else {
                if (engine) engine->showOsdMessage("Frame capture failed: " + err, 2000);
                if (QFileInfo::exists(captureTarget) && QFileInfo(captureTarget).size() == 0) {
                    QFile::remove(captureTarget);
                }
            }
        });

    if (!dispatched) {
        std::lock_guard<std::mutex> lock(s_activeMutex);
        s_activeCapturesCount--;
        s_activeCv.notify_all();
    }
    return dispatched;
}

bool FrameCaptureHelper::captureToFile(IPlaybackEngine* engine, CaptureMode mode, QWidget* parent) {
    (void)parent;
    if (!engine || !engine->isInitialized() || engine->getState() == PlaybackState::Stopped) {
        if (engine) engine->showOsdMessage("Cannot capture frame: No active playback");
        return false;
    }

    QString dir = getCaptureDirectory(engine);
    if (!ensureDirectoryExists(dir)) {
        engine->showOsdMessage("Capture failed: Cannot access destination folder");
        return false;
    }

    QString fmt = getCaptureFormat();
    QString filePath = generateTemplatedFilePath(engine, dir, fmt);
    return captureToResolvedPath(engine, mode, filePath, fmt, getCaptureQuality());
}

bool FrameCaptureHelper::saveFrameAs(IPlaybackEngine* engine, CaptureMode mode, QWidget* parent) {
    if (!engine || !engine->isInitialized() || engine->getState() == PlaybackState::Stopped) {
        if (engine) engine->showOsdMessage("Cannot capture frame: No active playback");
        return false;
    }
    QString defPath = generateTemplatedFilePath(engine, getCaptureDirectory(engine), getCaptureFormat());
    QString file = QFileDialog::getSaveFileName(
        parent, "Save Frame As", defPath,
        "PNG Image (*.png);;JPEG Image (*.jpg);;Bitmap Image (*.bmp)");
    if (file.isEmpty()) return false;
    QString ext = QFileInfo(file).suffix().toLower();
    if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "bmp") {
        ext = "png";
        file += ".png";
    }
    if (ext == "jpeg") ext = "jpg";
    return captureToResolvedPath(engine, mode, file, ext, getCaptureQuality());
}

bool FrameCaptureHelper::deleteLastSavedFrame(IPlaybackEngine* engine) {
    QString targetPath;
    {
        std::lock_guard<std::mutex> lastLock(s_lastSavedMutex);
        targetPath = s_lastSavedPath;
    }
    if (targetPath.isEmpty() || !QFileInfo::exists(targetPath)) {
        if (engine) engine->showOsdMessage("No last captured frame to delete");
        return false;
    }
    QString name = QFileInfo(targetPath).fileName();
    bool ok = QFile::remove(targetPath);
    if (ok) {
        std::lock_guard<std::mutex> lastLock(s_lastSavedMutex);
        if (s_lastSavedPath == targetPath) s_lastSavedPath.clear();
    }
    if (engine) engine->showOsdMessage(ok ? ("Deleted frame: " + name.toStdString()) : "Failed to delete frame");
    return ok;
}

bool FrameCaptureHelper::captureToClipboard(IPlaybackEngine* engine, CaptureMode mode, QWidget* parent) {
    (void)parent;
    if (!engine || !engine->isInitialized() || engine->getState() == PlaybackState::Stopped) {
        if (engine) engine->showOsdMessage("Cannot copy frame: No active playback");
        return false;
    }

    QString tempDir = QDir::tempPath();
    QString tempFileName = QString("jonaki_clip_%1.png").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QString tempPath = QDir::toNativeSeparators(tempDir + "/" + tempFileName);

    s_cancellationRequested.store(false);
    {
        std::lock_guard<std::mutex> lock(s_activeMutex);
        s_activeCapturesCount++;
    }

    bool dispatched = engine->captureFrameAsync(tempPath.toStdString(), mode, [tempPath, engine, mode](bool ok, const std::string& err) {
        {
            std::lock_guard<std::mutex> lock(s_activeMutex);
            s_activeCapturesCount--;
        }
        s_activeCv.notify_all();

        // RAII cleanup guard to guarantee temporary file removal
        struct TempFileGuard {
            QString p;
            ~TempFileGuard() {
                if (QFileInfo::exists(p)) QFile::remove(p);
            }
        } guard{tempPath};

        if (s_cancellationRequested.load() || !ok) {
            if (engine && !s_cancellationRequested.load()) {
                engine->showOsdMessage("Failed to capture frame for clipboard: " + err);
            }
            return;
        }

        if (!QFileInfo::exists(tempPath) || QFileInfo(tempPath).size() == 0) {
            if (engine) engine->showOsdMessage("Failed to capture frame: empty snapshot");
            return;
        }

        QImage img(tempPath);
        if (img.isNull()) {
            if (engine) engine->showOsdMessage("Failed to decode captured frame for clipboard");
            return;
        }
        img = applyAspectCorrectionIfNeeded(engine, mode, img);

        // QClipboard operations must occur on the main GUI thread
        QMetaObject::invokeMethod(qApp, [img, engine, mode]() {
            QGuiApplication::clipboard()->setImage(img);
            QString modeLabel = (mode == CaptureMode::Video) ? "Source frame" : "Screen frame";
            QString osdMsg = QString("%1 copied to clipboard (%2x%3)").arg(modeLabel).arg(img.width()).arg(img.height());
            if (engine) engine->showOsdMessage(osdMsg.toStdString(), 2000);
        }, Qt::QueuedConnection);
    });

    if (!dispatched) {
        std::lock_guard<std::mutex> lock(s_activeMutex);
        s_activeCapturesCount--;
        s_activeCv.notify_all();
    }
    return dispatched;
}

void FrameCaptureHelper::toggleSequentialCapture(IPlaybackEngine* engine, QWidget* parent, int intervalMs) {
    if (s_seqCaptureTimer && s_seqCaptureTimer->isActive()) {
        s_seqCaptureTimer->stop();
        s_seqFramesRemaining = 0;
        if (engine) engine->showOsdMessage("Sequential Capture: Stopped");
        return;
    }
    if (!engine || !engine->isInitialized() || engine->getState() == PlaybackState::Stopped) {
        if (engine) engine->showOsdMessage("Sequential Capture failed: No active playback");
        return;
    }
    auto& sm = SettingsManager::instance();
    const int effectiveInterval = std::max(250, (intervalMs > 0) ? intervalMs : sm.getInt("Capture", "SeqIntervalMs", 1000));
    const int maxFrames = std::max(0, sm.getInt("Capture", "SeqMaxFrames", 0));
    const CaptureMode seqMode = (sm.getString("Capture", "SeqMode", "Subtitles") == "Video")
                                    ? CaptureMode::Video
                                    : CaptureMode::Subtitles;
    s_seqFramesRemaining = maxFrames;

    if (!s_seqCaptureTimer) {
        s_seqCaptureTimer = new QTimer(parent);
    }
    QObject::disconnect(s_seqCaptureTimer, nullptr, nullptr, nullptr);
    QObject::connect(s_seqCaptureTimer, &QTimer::timeout, parent ? static_cast<QObject*>(parent) : static_cast<QObject*>(qApp), [engine, parent, seqMode]() {
        if (!engine || engine->getState() == PlaybackState::Stopped) {
            if (s_seqCaptureTimer) s_seqCaptureTimer->stop();
            return;
        }
        captureToFile(engine, seqMode, parent);
        if (s_seqFramesRemaining > 0 && --s_seqFramesRemaining == 0) {
            if (s_seqCaptureTimer) s_seqCaptureTimer->stop();
            engine->showOsdMessage("Sequential Capture: Completed frame batch");
        }
    });
    s_seqCaptureTimer->start(effectiveInterval);
    double fps = 1000.0 / static_cast<double>(effectiveInterval);
    engine->showOsdMessage(QString::asprintf("Sequential Capture: Started (%.2f fps%s)",
        fps, maxFrames > 0 ? QString(", max %1").arg(maxFrames).toUtf8().constData() : "").toStdString());
}

void FrameCaptureHelper::configureSequentialCapture(IPlaybackEngine* engine, QWidget* parent) {
    QDialog dlg(parent);
    dlg.setWindowTitle("Consecutive Image Capture Setup");
    dlg.setFixedWidth(360);
    auto* form = new QFormLayout(&dlg);
    auto& sm = SettingsManager::instance();

    auto* spnInterval = new QSpinBox(&dlg);
    spnInterval->setRange(250, 60000);
    spnInterval->setSingleStep(250);
    spnInterval->setSuffix(" ms");
    spnInterval->setValue(std::clamp(sm.getInt("Capture", "SeqIntervalMs", 1000), 250, 60000));

    auto* spnMaxFrames = new QSpinBox(&dlg);
    spnMaxFrames->setRange(0, 5000);
    spnMaxFrames->setSpecialValueText("Unlimited (0)");
    spnMaxFrames->setValue(std::clamp(sm.getInt("Capture", "SeqMaxFrames", 0), 0, 5000));

    auto* cmbMode = new QComboBox(&dlg);
    cmbMode->addItems({"Subtitles (What You See)", "Video (Original Source)"});
    cmbMode->setCurrentIndex(sm.getString("Capture", "SeqMode", "Subtitles") == "Video" ? 1 : 0);

    auto* cmbFmt = new QComboBox(&dlg);
    cmbFmt->addItems({"png", "jpg", "bmp"});
    cmbFmt->setCurrentText(getCaptureFormat());

    form->addRow("Capture Interval:", spnInterval);
    form->addRow("Frame Limit:", spnMaxFrames);
    form->addRow("Frame Source:", cmbMode);
    form->addRow("Image Format:", cmbFmt);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);

    if (dlg.exec() == QDialog::Accepted) {
        sm.setInt("Capture", "SeqIntervalMs", spnInterval->value());
        sm.setInt("Capture", "SeqMaxFrames", spnMaxFrames->value());
        sm.setString("Capture", "SeqMode", cmbMode->currentIndex() == 1 ? "Video" : "Subtitles");
        setCaptureFormat(cmbFmt->currentText());
        if (engine) engine->showOsdMessage("Sequential capture settings updated");
    }
}

bool FrameCaptureHelper::isSequentialCaptureActive() {
    return s_seqCaptureTimer && s_seqCaptureTimer->isActive();
}

void FrameCaptureHelper::toggleRecording(IPlaybackEngine* engine) {
    if (!engine) return;
    if (engine->isRecording()) {
        engine->stopRecording();
        engine->showOsdMessage("Recording: Stopped");
        return;
    }
    if (engine->getState() == PlaybackState::Stopped) {
        engine->showOsdMessage("Recording failed: No active playback");
        return;
    }
    QString dir = getCaptureDirectory(engine);
    if (!ensureDirectoryExists(dir)) {
        engine->showOsdMessage("Recording failed: Cannot access folder");
        return;
    }
    QString outPath = generateUniqueFilePath(dir, "JonakiRec", "mkv");
    if (engine->startRecording(outPath.toStdString())) {
        engine->showOsdMessage("Recording started: " + QFileInfo(outPath).fileName().toStdString(), 2500);
    } else {
        engine->showOsdMessage("Recording failed to start");
    }
}

void FrameCaptureHelper::toggleAudioRecording(IPlaybackEngine* engine) {
    if (!engine) return;
    if (engine->isRecording()) {
        engine->stopRecording();
        engine->showOsdMessage("Audio Recording: Stopped");
        return;
    }
    if (engine->getState() == PlaybackState::Stopped) {
        engine->showOsdMessage("Audio Recording failed: No active playback");
        return;
    }
    QString dir = getCaptureDirectory(engine);
    if (!ensureDirectoryExists(dir)) {
        engine->showOsdMessage("Audio Recording failed: Cannot access folder");
        return;
    }
    QString outPath = generateUniqueFilePath(dir, "JonakiAudio", "mka");
    if (engine->startAudioRecording(outPath.toStdString())) {
        engine->showOsdMessage("Audio Recording started: " + QFileInfo(outPath).fileName().toStdString(), 2500);
    } else {
        engine->showOsdMessage("Audio Recording failed to start");
    }
}

void FrameCaptureHelper::openCaptureFolder(QWidget* parent) {
    (void)parent;
    QString dir = getCaptureDirectory();
    ensureDirectoryExists(dir);
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

} // namespace Jonaki
