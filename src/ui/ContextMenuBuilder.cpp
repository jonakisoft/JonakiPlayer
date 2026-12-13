#include "ContextMenuBuilder.h"
#include "MainWindow.h"
#include "BottomControlBar.h"
#include "FrameCaptureHelper.h"
#include "OpenUrlDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../playlist/PlaylistController.h"
#include "../playlist/BookmarkManager.h"
#include "../theme/ThemeManager.h"
#include "../network/UrlValidator.h"
#include "core/Constants.h"
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <sstream>
#include <iomanip>

namespace Jonaki {

std::unique_ptr<QMenu> ContextMenuBuilder::buildMenu(MainWindow* parentWindow) {
    auto menu = std::make_unique<QMenu>(parentWindow);

    auto model = ThemeManager::instance().activeModel();
    QColor bg = model ? model->palette.windowBackground : QColor(32, 32, 36);
    QColor fg = model ? model->palette.primaryText : QColor(220, 220, 220);
    QColor border = model ? model->palette.borderColor : QColor(60, 60, 64);
    QColor hoverBg = model ? ((model->palette.buttonHoverBackground.isValid() && model->palette.buttonHoverBackground != Qt::transparent) ? model->palette.buttonHoverBackground : model->palette.windowBackground.lighter(130)) : QColor(53, 53, 58);
    QColor hoverFg = model ? model->palette.buttonHoverText : Qt::white;
    QColor sep = model ? model->palette.borderColor : QColor(56, 56, 60);

    menu->setStyleSheet(QString(
        "QMenu { background: %1; color: %2; border: 1px solid %3; font-family: 'Segoe UI', sans-serif; font-size: 9pt; padding: 4px 2px; } "
        "QMenu::item { padding: 5px 24px 5px 20px; border-radius: 2px; margin: 0 3px; } "
        "QMenu::item:selected { background: %4; color: %5; } "
        "QMenu::separator { height: 1px; background: %6; margin: 4px 8px; }"
    ).arg(bg.name(), fg.name(), border.name(), hoverBg.name(), hoverFg.name(), sep.name()));

    // 1. Open Submenu
    auto* openMenu = menu->addMenu("Open");
    openMenu->addAction("Open File(s)...\tCtrl+O", [parentWindow]() {
        parentWindow->openFileDialog();
    });
    openMenu->addAction("Open Folder...\tF2", [parentWindow]() {
        QString dir = QFileDialog::getExistingDirectory(parentWindow, "Open Media Folder");
        if (!dir.isEmpty() && parentWindow->playlistController()) {
            parentWindow->playlistController()->addPath(dir);
            if (parentWindow->playlistController()->model()->rowCount() > 0) {
                parentWindow->playlistController()->playIndex(0);
            }
        }
    });
    openMenu->addAction("Open URL...\tCtrl+U", [parentWindow]() {
        parentWindow->openUrlDialog();
    });
    openMenu->addAction("Load External Audio...", [parentWindow]() {
        QString file = QFileDialog::getOpenFileName(
            parentWindow, "Open External Audio", "",
            "Audio Files (*.mp3 *.flac *.wav *.aac *.ogg *.m4a *.opus *.ac3 *.dts);;All Files (*.*)");
        if (!file.isEmpty() && parentWindow->engine()) {
            parentWindow->engine()->loadExternalAudio(file.toStdString());
            parentWindow->engine()->showOsdMessage("Audio loaded: " + QFileInfo(file).fileName().toStdString());
        }
    });
    openMenu->addSeparator();
    auto* recentMenu = openMenu->addMenu("Recent Files");
    {
        QStringList recents = parentWindow->recentFiles();
        if (recents.isEmpty()) {
            QAction* emptyAct = recentMenu->addAction("(No Recent Files)");
            emptyAct->setEnabled(false);
        } else {
            for (const QString& path : recents) {
                QString label = UrlValidator::isValidMediaUrl(path)
                                    ? UrlValidator::sanitizeForLogging(path)
                                    : QFileInfo(path).fileName();
                if (label.isEmpty()) label = path;
                recentMenu->addAction(label, [parentWindow, path]() {
                    parentWindow->openMediaPath(path);
                });
            }
            recentMenu->addSeparator();
            recentMenu->addAction("Clear Recent History", [parentWindow]() {
                parentWindow->clearRecentFiles();
            });
        }
    }

    menu->addSeparator();

    // 2. Playback Submenu
    auto* playMenu = menu->addMenu("Playback");
    playMenu->addAction("Play / Pause\tSpace", [parentWindow]() {
        parentWindow->engine()->togglePlayPause();
    });
    playMenu->addAction("Stop\tCtrl+Space", [parentWindow]() {
        parentWindow->engine()->stop();
    });
    playMenu->addAction("Jump to Beginning\tBackspace", [parentWindow]() {
        parentWindow->engine()->seek(0.0, true);
        parentWindow->engine()->showOsdMessage("Jump to Beginning (00:00:00)");
    });
    playMenu->addAction("Jump to Time...\tG", [parentWindow]() {
        parentWindow->openJumpToTimeDialog();
    });
    playMenu->addAction("Show Playback Info\tTab", [parentWindow]() {
        parentWindow->showPlaybackInfoOsd();
    });
    auto* chapterMenu = playMenu->addMenu("Chapters");
    {
        auto chapters = parentWindow->engine()->getChapters();
        int curCh = parentWindow->engine()->getCurrentChapter();
        if (chapters.empty()) {
            QAction* none = chapterMenu->addAction("(No Chapters)");
            none->setEnabled(false);
        } else {
            for (const auto& ch : chapters) {
                int t = static_cast<int>(std::max(0.0, ch.timeSec));
                QString label = QString("%1. %2 [%3:%4:%5]")
                                    .arg(ch.index + 1)
                                    .arg(QString::fromStdString(ch.title))
                                    .arg(t / 3600, 2, 10, QChar('0'))
                                    .arg((t % 3600) / 60, 2, 10, QChar('0'))
                                    .arg(t % 60, 2, 10, QChar('0'));
                QAction* a = chapterMenu->addAction(label, [parentWindow, idx = ch.index]() {
                    parentWindow->engine()->jumpToChapter(idx);
                });
                a->setCheckable(true);
                a->setChecked(curCh == ch.index);
            }
        }
    }
    playMenu->addSeparator();
    playMenu->addAction("Frame Step Forward\tF", [parentWindow]() {
        parentWindow->engine()->stepFrame(1);
    });
    playMenu->addAction("Frame Step Backward\tD", [parentWindow]() {
        parentWindow->engine()->stepFrame(-1);
    });
    playMenu->addSeparator();
    playMenu->addAction("Speed: 1.0x (Normal)\tZ", [parentWindow]() {
        parentWindow->engine()->setSpeed(1.0);
        parentWindow->engine()->showOsdMessage("Speed: 1.0x");
    });
    playMenu->addAction("Speed: Faster (+0.1x)\tC", [parentWindow]() {
        double s = std::min(3.0, parentWindow->engine()->getSpeed() + 0.1);
        parentWindow->engine()->setSpeed(s);
    });
    playMenu->addAction("Speed: Slower (-0.1x)\tX", [parentWindow]() {
        double s = std::max(0.2, parentWindow->engine()->getSpeed() - 0.1);
        parentWindow->engine()->setSpeed(s);
    });
    playMenu->addSeparator();
    auto* bmMenu = playMenu->addMenu("Bookmarks");
    {
        bmMenu->addAction("Add Bookmark at Current Position\tH", [parentWindow]() {
            parentWindow->addBookmarkAtCurrentPos();
        });
        QString curMedia = parentWindow->currentMediaPath();
        auto bookmarks = BookmarkManager::loadBookmarks(curMedia);
        if (!bookmarks.empty()) {
            bmMenu->addSeparator();
            for (const auto& bm : bookmarks) {
                double sec = bm.timeMs / 1000.0;
                bmMenu->addAction(bm.title, [parentWindow, sec]() {
                    parentWindow->engine()->seek(sec, true);
                });
            }
            bmMenu->addSeparator();
            bmMenu->addAction("Clear All Bookmarks", [curMedia]() {
                BookmarkManager::saveBookmarks(curMedia, {});
            });
        }
    }
    playMenu->addSeparator();
    auto* orderMenu = playMenu->addMenu("Repeat / Playback Order");
    if (parentWindow->playlistController()) {
        PlaybackOrder curOrder = parentWindow->playlistController()->playbackOrder();
        auto addOrderAct = [orderMenu, parentWindow, curOrder](const QString& label, PlaybackOrder ord) {
            QAction* act = orderMenu->addAction(label, [parentWindow, ord]() {
                if (parentWindow->playlistController()) {
                    parentWindow->playlistController()->setPlaybackOrder(ord);
                }
            });
            act->setCheckable(true);
            act->setChecked(curOrder == ord);
        };
        addOrderAct("Sequential (Stop at End)", PlaybackOrder::Sequential);
        addOrderAct("Repeat Current Track", PlaybackOrder::RepeatOne);
        addOrderAct("Repeat All", PlaybackOrder::RepeatAll);
        addOrderAct("Shuffle", PlaybackOrder::Shuffle);
    }
    playMenu->addSeparator();
    auto* abMenu = playMenu->addMenu("A-B Repeat");
    abMenu->addAction("Set Start Point (A)\t[", [parentWindow]() {
        parentWindow->engine()->setLoopPointA(parentWindow->engine()->getCurrentTime());
        if (parentWindow->controlBar()) {
            parentWindow->controlBar()->setLoopPoints(
                parentWindow->engine()->getLoopPointA(),
                parentWindow->engine()->getLoopPointB(),
                parentWindow->engine()->getDuration());
        }
    });
    abMenu->addAction("Set End Point (B)\t]", [parentWindow]() {
        parentWindow->engine()->setLoopPointB(parentWindow->engine()->getCurrentTime());
        if (parentWindow->controlBar()) {
            parentWindow->controlBar()->setLoopPoints(
                parentWindow->engine()->getLoopPointA(),
                parentWindow->engine()->getLoopPointB(),
                parentWindow->engine()->getDuration());
        }
    });
    abMenu->addAction("Toggle / Clear A-B Loop\t\\", [parentWindow]() {
        parentWindow->engine()->toggleLoop();
        if (parentWindow->controlBar()) {
            parentWindow->controlBar()->setLoopPoints(
                parentWindow->engine()->getLoopPointA(),
                parentWindow->engine()->getLoopPointB(),
                parentWindow->engine()->getDuration());
        }
    });

    // 3. Audio Submenu
    auto* audioMenu = menu->addMenu("Audio");
    auto* audioTrackMenu = audioMenu->addMenu("Audio Track");
    audioTrackMenu->addAction("Cycle Audio Track\tAlt+A", [parentWindow]() {
        parentWindow->cycleAudioTrack();
    });
    audioTrackMenu->addSeparator();
    {
        auto tracks = parentWindow->engine()->getTracks();
        bool anyAudio = false;
        for (const auto& t : tracks) {
            if (t.type == "audio") {
                anyAudio = true;
                QString name = QString::fromStdString(!t.title.empty() ? t.title : "Audio");
                if (!t.language.empty()) name += QString(" [%1]").arg(QString::fromStdString(t.language));
                if (!t.codec.empty()) name += QString(" (%1)").arg(QString::fromStdString(t.codec));
                QAction* a = audioTrackMenu->addAction(name, [parentWindow, id = t.id, name]() {
                    parentWindow->engine()->selectTrack("audio", id);
                    parentWindow->engine()->showOsdMessage("Audio Track: " + name.toStdString());
                });
                a->setCheckable(true);
                a->setChecked(t.selected);
            }
        }
        if (!anyAudio) {
            QAction* none = audioTrackMenu->addAction("(No Audio Tracks)");
            none->setEnabled(false);
        }
    }
    audioMenu->addAction("Load External Audio...", [parentWindow]() {
        QString file = QFileDialog::getOpenFileName(
            parentWindow, "Open External Audio", "",
            "Audio Files (*.mp3 *.flac *.wav *.aac *.ogg *.m4a *.opus *.ac3 *.dts);;All Files (*.*)");
        if (!file.isEmpty() && parentWindow->engine()) {
            parentWindow->engine()->loadExternalAudio(file.toStdString());
            parentWindow->engine()->showOsdMessage("Audio loaded: " + QFileInfo(file).fileName().toStdString());
        }
    });
    auto* audioDevMenu = audioMenu->addMenu("Audio Output Device");
    {
        std::string curDev = parentWindow->engine()->getAudioDevice();
        auto devs = parentWindow->engine()->getAudioDevices();
        if (devs.empty()) {
            QAction* autoAct = audioDevMenu->addAction("Default (Auto)");
            autoAct->setCheckable(true);
            autoAct->setChecked(true);
        } else {
            for (const auto& d : devs) {
                QString lbl = d.description.empty() ? QString::fromStdString(d.name)
                                                    : QString::fromStdString(d.description);
                QAction* a = audioDevMenu->addAction(lbl, [parentWindow, name = d.name, lbl]() {
                    parentWindow->engine()->setAudioDevice(name);
                    parentWindow->engine()->showOsdMessage("Audio Device: " + lbl.toStdString());
                });
                a->setCheckable(true);
                a->setChecked(curDev == d.name);
            }
        }
    }
    audioMenu->addSeparator();
    audioMenu->addAction("Volume Up (+5%)\tUp", [parentWindow]() {
        int vol = std::min(200, parentWindow->engine()->getVolume() + 5);
        parentWindow->engine()->setVolume(vol);
        if (parentWindow->controlBar()) parentWindow->controlBar()->setVolume(vol);
    });
    audioMenu->addAction("Volume Down (-5%)\tDown", [parentWindow]() {
        int vol = std::max(0, parentWindow->engine()->getVolume() - 5);
        parentWindow->engine()->setVolume(vol);
        if (parentWindow->controlBar()) parentWindow->controlBar()->setVolume(vol);
    });
    audioMenu->addAction("Mute / Unmute\tM", [parentWindow]() {
        bool m = !parentWindow->engine()->isMute();
        parentWindow->engine()->setMute(m);
        if (parentWindow->controlBar()) parentWindow->controlBar()->setMuted(m);
    });
    audioMenu->addSeparator();
    audioMenu->addAction("Use Equalizer\tShift+E", [parentWindow]() {
        bool eq = !parentWindow->engine()->isEqualizerEnabled();
        parentWindow->engine()->setEqualizerEnabled(eq);
        parentWindow->engine()->showOsdMessage(eq ? "Equalizer: Enabled" : "Equalizer: Disabled");
    });
    audioMenu->addAction("Normalizer (Auto Volume Control)\tShift+N", [parentWindow]() {
        bool norm = !parentWindow->engine()->isAudioNormalizationEnabled();
        parentWindow->engine()->setAudioNormalization(norm);
        parentWindow->engine()->showOsdMessage(norm ? "Normalizer: Enabled" : "Normalizer: Disabled");
    });
    audioMenu->addSeparator();
    auto* audioSyncMenu = audioMenu->addMenu("Audio Sync");
    audioSyncMenu->addAction("Decrease Audio Sync (-0.05s)\tShift+<", [parentWindow]() {
        double d = parentWindow->engine()->getAudioDelay() - 0.05;
        parentWindow->engine()->setAudioDelay(d);
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
        parentWindow->engine()->showOsdMessage(ss.str());
    });
    audioSyncMenu->addAction("Increase Audio Sync (+0.05s)\tShift+>", [parentWindow]() {
        double d = parentWindow->engine()->getAudioDelay() + 0.05;
        parentWindow->engine()->setAudioDelay(d);
        std::ostringstream ss;
        ss << std::fixed << std::setprecision(2);
        ss << "Audio Sync: " << (d >= 0 ? "+" : "") << d << " s";
        parentWindow->engine()->showOsdMessage(ss.str());
    });
    audioSyncMenu->addAction("Default Audio Sync\tShift+?", [parentWindow]() {
        parentWindow->engine()->setAudioDelay(0.0);
        parentWindow->engine()->showOsdMessage("Audio Sync: 0.00 s (Default)");
    });

    // 4. Video Submenu
    auto* videoMenu = menu->addMenu("Video");
    auto* arMenu = videoMenu->addMenu("Aspect Ratio");
    arMenu->addAction("Cycle Aspect Ratio\tCtrl+F6", [parentWindow]() {
        static const std::vector<std::pair<std::string, std::string>> ratios = {
            {"default", "Default (Source)"},
            {"16:9", "16:9"},
            {"4:3", "4:3"},
            {"16:10", "16:10"},
            {"1:1", "1:1"}
        };
        std::string cur = parentWindow->engine()->getAspectRatio();
        int nextIdx = 0;
        for (size_t i = 0; i < ratios.size(); ++i) {
            if (ratios[i].first == cur) {
                nextIdx = (i + 1) % ratios.size();
                break;
            }
        }
        parentWindow->engine()->setAspectRatio(ratios[nextIdx].first);
        parentWindow->engine()->showOsdMessage("Aspect Ratio: " + ratios[nextIdx].second);
    });
    arMenu->addSeparator();
    arMenu->addAction("Default (Source)", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("default");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: Default (Source)");
    });
    arMenu->addAction("16:9", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("16:9");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: 16:9");
    });
    arMenu->addAction("4:3", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("4:3");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: 4:3");
    });
    arMenu->addAction("16:10", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("16:10");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: 16:10");
    });
    arMenu->addAction("1:1", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("1:1");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: 1:1");
    });
    arMenu->addAction("1.85:1", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("1.85:1");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: 1.85:1");
    });
    arMenu->addAction("2.35:1", [parentWindow]() {
        parentWindow->engine()->setAspectRatio("2.35:1");
        parentWindow->engine()->showOsdMessage("Aspect Ratio: 2.35:1");
    });

    auto* deintMenu = videoMenu->addMenu("Deinterlacing");
    deintMenu->addAction("Cycle Deinterlacing Mode\tCtrl+I", [parentWindow]() {
        std::string cur = parentWindow->engine()->getDeinterlacing();
        std::string next = (cur == "off" || cur.empty()) ? "auto" : (cur == "auto" ? "on" : "off");
        parentWindow->engine()->setDeinterlacing(next);
        std::string label = (next == "off" ? "Off" : (next == "auto" ? "Auto" : "On"));
        parentWindow->engine()->showOsdMessage("Deinterlacing: " + label);
    });
    deintMenu->addSeparator();
    deintMenu->addAction("Off", [parentWindow]() {
        parentWindow->engine()->setDeinterlacing("off");
        parentWindow->engine()->showOsdMessage("Deinterlacing: Off");
    });
    deintMenu->addAction("Auto", [parentWindow]() {
        parentWindow->engine()->setDeinterlacing("auto");
        parentWindow->engine()->showOsdMessage("Deinterlacing: Auto");
    });
    deintMenu->addAction("On", [parentWindow]() {
        parentWindow->engine()->setDeinterlacing("on");
        parentWindow->engine()->showOsdMessage("Deinterlacing: On");
    });

    auto* rotMenu = videoMenu->addMenu("Video Rotation");
    int curRot = parentWindow->engine()->getVideoRotation();
    for (int deg : {0, 90, 180, 270}) {
        QString label = (deg == 0) ? "0° (Normal)" : QString("%1°").arg(deg);
        QAction* act = rotMenu->addAction(label, [parentWindow, deg, label]() {
            parentWindow->engine()->setVideoRotation(deg);
            parentWindow->engine()->showOsdMessage("Rotation: " + label.toStdString());
        });
        act->setCheckable(true);
        act->setChecked(curRot == deg);
    }

    auto* zoomMenu = videoMenu->addMenu("Pan & Scan / Zoom");
    zoomMenu->addAction("Zoom In (+10%)\tNumpad +", [parentWindow]() { parentWindow->adjustZoom(0.1); });
    zoomMenu->addAction("Zoom Out (-10%)\tNumpad -", [parentWindow]() { parentWindow->adjustZoom(-0.1); });
    zoomMenu->addAction("Reset Zoom & Pan\tNumpad 5", [parentWindow]() { parentWindow->resetZoomAndPan(); });
    zoomMenu->addSeparator();
    {
        QAction* fillAct = zoomMenu->addAction("Stretch / Fill Screen (Crop)\tCtrl+Enter", [parentWindow]() {
            bool nextFill = !parentWindow->engine()->isVideoFillMode();
            parentWindow->engine()->setVideoFillMode(nextFill);
            parentWindow->engine()->showOsdMessage(nextFill ? "Aspect Mode: Stretch / Fill" : "Aspect Mode: Fit Inside");
        });
        fillAct->setCheckable(true);
        fillAct->setChecked(parentWindow->engine()->isVideoFillMode());
    }
    zoomMenu->addSeparator();
    zoomMenu->addAction("Window Size: 0.5x\t1", [parentWindow]() { parentWindow->snapWindowToScale(0.5); });
    zoomMenu->addAction("Window Size: 1.0x (Original)\t2", [parentWindow]() { parentWindow->snapWindowToScale(1.0); });
    zoomMenu->addAction("Window Size: 1.5x\t3", [parentWindow]() { parentWindow->snapWindowToScale(1.5); });
    zoomMenu->addAction("Window Size: 2.0x\t4", [parentWindow]() { parentWindow->snapWindowToScale(2.0); });

    videoMenu->addSeparator();

    auto* shaderMenu = videoMenu->addMenu("Pixel Shaders");
    {
        QString active = parentWindow->activeShader();
        QAction* offAct = shaderMenu->addAction("Off (No Shader)", [parentWindow]() {
            parentWindow->applyPixelShader("");
        });
        offAct->setCheckable(true);
        offAct->setChecked(active.isEmpty());
        shaderMenu->addSeparator();
        struct ShaderItem { const char* label; const char* file; };
        const ShaderItem list[] = {
            {"Sharpen (3x3)", "sharpen.glsl"},
            {"Spatial Denoise", "denoise.glsl"},
            {"Grayscale (Rec.709)", "grayscale.glsl"},
            {"Invert Colors", "invert.glsl"},
            {"Night Vision", "night_vision.glsl"},
            {"Levels (16-235 -> 0-255)", "levels_16_235.glsl"}
        };
        for (const auto& s : list) {
            QAction* a = shaderMenu->addAction(s.label, [parentWindow, f = QString(s.file)]() {
                parentWindow->applyPixelShader(f);
            });
            a->setCheckable(true);
            a->setChecked(active == s.file);
        }
    }

    auto* txMenu = videoMenu->addMenu("Video Transform");
    {
        bool fh = parentWindow->engine()->isVideoFlipHorizontal();
        bool fv = parentWindow->engine()->isVideoFlipVertical();
        QAction* actH = txMenu->addAction("Flip Horizontal", [parentWindow, fh, fv]() {
            parentWindow->engine()->setVideoFlip(!fh, fv);
        });
        actH->setCheckable(true);
        actH->setChecked(fh);
        QAction* actV = txMenu->addAction("Flip Vertical", [parentWindow, fh, fv]() {
            parentWindow->engine()->setVideoFlip(fh, !fv);
        });
        actV->setCheckable(true);
        actV->setChecked(fv);
        txMenu->addSeparator();
        txMenu->addAction("Stretch Horizontally (+10%)", [parentWindow]() {
            parentWindow->engine()->setVideoStretch(parentWindow->engine()->getVideoScaleX() + 0.1,
                                                    parentWindow->engine()->getVideoScaleY());
        });
        txMenu->addAction("Stretch Vertically (+10%)", [parentWindow]() {
            parentWindow->engine()->setVideoStretch(parentWindow->engine()->getVideoScaleX(),
                                                    parentWindow->engine()->getVideoScaleY() + 0.1);
        });
        txMenu->addAction("Reset Transforms", [parentWindow]() {
            parentWindow->engine()->setVideoFlip(false, false);
            parentWindow->engine()->setVideoStretch(1.0, 1.0);
        });
    }

    auto* capMenu = videoMenu->addMenu("Video Capture");
    capMenu->addAction("Save Current Source Frame\tCtrl+E", [parentWindow]() {
        FrameCaptureHelper::captureToFile(parentWindow->engine(), CaptureMode::Video, parentWindow);
    });
    capMenu->addAction("Save Current Screen Frame\tCtrl+Alt+E", [parentWindow]() {
        FrameCaptureHelper::captureToFile(parentWindow->engine(), CaptureMode::Subtitles, parentWindow);
    });
    capMenu->addSeparator();
    capMenu->addAction("Copy Current Source Frame\tCtrl+C", [parentWindow]() {
        FrameCaptureHelper::captureToClipboard(parentWindow->engine(), CaptureMode::Video, parentWindow);
    });
    capMenu->addAction("Copy Current Screen Frame\tCtrl+Alt+C", [parentWindow]() {
        FrameCaptureHelper::captureToClipboard(parentWindow->engine(), CaptureMode::Subtitles, parentWindow);
    });
    capMenu->addSeparator();
    {
        QAction* seqAct = capMenu->addAction("Sequential Frame Capture (1 fps)\tCtrl+G", [parentWindow]() {
            FrameCaptureHelper::toggleSequentialCapture(parentWindow->engine(), parentWindow);
        });
        seqAct->setCheckable(true);
        seqAct->setChecked(FrameCaptureHelper::isSequentialCaptureActive());

        QAction* recAct = capMenu->addAction("Record Stream / Video\tCtrl+A", [parentWindow]() {
            FrameCaptureHelper::toggleRecording(parentWindow->engine());
        });
        recAct->setCheckable(true);
        recAct->setChecked(parentWindow->engine()->isRecording());
    }
    capMenu->addSeparator();
    capMenu->addAction("Open Image Storage Folder", [parentWindow]() {
        FrameCaptureHelper::openCaptureFolder(parentWindow);
    });

    // 5. Subtitles Submenu
    auto* subMenu = menu->addMenu("Subtitles");
    auto* subTrackMenu = subMenu->addMenu("Subtitle Track");
    subTrackMenu->addAction("Cycle Subtitle Track\tAlt+L", [parentWindow]() {
        parentWindow->cycleSubtitleTrack();
    });
    subTrackMenu->addAction("Disable Subtitles", [parentWindow]() {
        parentWindow->engine()->selectTrack("sub", -1);
        parentWindow->engine()->showOsdMessage("Subtitles: Disabled");
    });
    subTrackMenu->addSeparator();
    {
        auto tracks = parentWindow->engine()->getTracks();
        bool anySub = false;
        for (const auto& t : tracks) {
            if (t.type == "sub") {
                anySub = true;
                QString name = QString::fromStdString(!t.title.empty() ? t.title : "Subtitle");
                if (!t.language.empty()) name += QString(" [%1]").arg(QString::fromStdString(t.language));
                if (!t.codec.empty()) name += QString(" (%1)").arg(QString::fromStdString(t.codec));
                QAction* a = subTrackMenu->addAction(name, [parentWindow, id = t.id, name]() {
                    parentWindow->engine()->selectTrack("sub", id);
                    parentWindow->engine()->showOsdMessage("Subtitle Track: " + name.toStdString());
                });
                a->setCheckable(true);
                a->setChecked(t.selected);
            }
        }
        if (!anySub) {
            QAction* none = subTrackMenu->addAction("(No Subtitle Tracks)");
            none->setEnabled(false);
        }
    }
    subMenu->addSeparator();
    auto* secSubMenu = subMenu->addMenu("Secondary Subtitle");
    {
        int secId = parentWindow->engine()->getSecondarySubtitleId();
        QAction* offAct = secSubMenu->addAction("Disable Secondary Subtitle", [parentWindow]() {
            parentWindow->engine()->selectSecondarySubtitle(-1);
            parentWindow->engine()->showOsdMessage("Secondary Subtitle: Disabled");
        });
        offAct->setCheckable(true);
        offAct->setChecked(secId <= 0);
        secSubMenu->addSeparator();
        auto tracks = parentWindow->engine()->getTracks();
        bool anySec = false;
        for (const auto& t : tracks) {
            if (t.type == "sub") {
                anySec = true;
                QString name = QString::fromStdString(!t.title.empty() ? t.title : "Subtitle");
                if (!t.language.empty()) name += QString(" [%1]").arg(QString::fromStdString(t.language));
                QAction* a = secSubMenu->addAction(name, [parentWindow, id = t.id, name]() {
                    parentWindow->engine()->selectSecondarySubtitle(id);
                    parentWindow->engine()->showOsdMessage("Secondary Subtitle: " + name.toStdString());
                });
                a->setCheckable(true);
                a->setChecked(secId == t.id);
            }
        }
        if (!anySec) {
            QAction* none = secSubMenu->addAction("(No Subtitle Tracks)");
            none->setEnabled(false);
        }
    }
    subMenu->addAction("Load Subtitle...\tAlt+O", [parentWindow]() {
        QString file = QFileDialog::getOpenFileName(parentWindow, "Open Subtitle File", "", "Subtitles (*.srt *.ass *.ssa *.vtt *.sub *.smi)");
        if (!file.isEmpty()) {
            parentWindow->engine()->loadExternalSubtitle(file.toStdString());
            parentWindow->engine()->showOsdMessage("Subtitle loaded: " + QFileInfo(file).fileName().toStdString());
        }
    });
    subMenu->addAction("Reload Subtitles\tCtrl+Alt+Y", [parentWindow]() {
        parentWindow->engine()->reloadSubtitles();
        parentWindow->engine()->showOsdMessage("Subtitles: Reloaded");
    });
    subMenu->addAction("Browse / Sync Subtitles...\tAlt+E", [parentWindow]() {
        parentWindow->openSubtitleBrowser();
    });
    subMenu->addAction("Show/Hide Subtitles\tAlt+H", [parentWindow]() {
        bool vis = !parentWindow->engine()->isSubtitleVisible();
        parentWindow->engine()->setSubtitleVisibility(vis);
        parentWindow->engine()->showOsdMessage(vis ? "Subtitles: Show" : "Subtitles: Hide");
    });
    subMenu->addSeparator();
    subMenu->addAction("Subtitle Sync: Slower (-0.5s)\t<", [parentWindow]() {
        double d = parentWindow->engine()->getSubtitleDelay() - 0.5;
        parentWindow->engine()->setSubtitleDelay(d);
        parentWindow->engine()->showOsdMessage("Subtitle Sync: " + std::to_string(d) + " s");
    });
    subMenu->addAction("Subtitle Sync: Faster (+0.5s)\t>", [parentWindow]() {
        double d = parentWindow->engine()->getSubtitleDelay() + 0.5;
        parentWindow->engine()->setSubtitleDelay(d);
        parentWindow->engine()->showOsdMessage("Subtitle Sync: " + std::to_string(d) + " s");
    });
    subMenu->addAction("Subtitle Sync: Reset\t/", [parentWindow]() {
        parentWindow->engine()->setSubtitleDelay(0.0);
        parentWindow->engine()->showOsdMessage("Subtitle Sync: 0.0 s (Default)");
    });

    menu->addSeparator();

    // 6. Window & Tools
    menu->addAction("Playlist Drawer\tF8", [parentWindow]() {
        parentWindow->togglePlaylist();
    });
    menu->addAction("Control Box...\tF7", [parentWindow]() {
        parentWindow->openControlBox();
    });
    menu->addAction("Toggle Fullscreen\tEnter", [parentWindow]() {
        if (parentWindow->isFullScreen()) parentWindow->showNormal();
        else parentWindow->showFullScreen();
    });
    menu->addAction("Desktop Wallpaper Mode\tShift+Enter", [parentWindow]() {
        parentWindow->toggleDesktopMode();
    });
    menu->addAction("Minimize to System Tray", [parentWindow]() {
        parentWindow->minimizeToTray();
    });
    auto* opacityMenu = menu->addMenu("Window Opacity");
    for (int pct : {100, 90, 75, 50}) {
        opacityMenu->addAction(QString("%1%").arg(pct), [parentWindow, pct]() {
            parentWindow->setWindowOpacityPercent(pct);
        });
    }
    auto* skinsMenu = menu->addMenu("Skins / Themes");
    {
        QString activeId = ThemeManager::instance().activeThemeId();
        for (const auto& tm : ThemeManager::instance().availableThemes()) {
            QAction* ta = skinsMenu->addAction(tm.name, [id = tm.id]() {
                ThemeManager::instance().applyTheme(id);
            });
            ta->setCheckable(true);
            ta->setChecked(tm.id == activeId);
        }
    }
    {
        QAction* onTopAct = menu->addAction("Always on Top\tCtrl+T", [parentWindow]() {
            parentWindow->toggleAlwaysOnTop();
        });
        onTopAct->setCheckable(true);
        onTopAct->setChecked(parentWindow->isAlwaysOnTop());
    }

    menu->addSeparator();

    // 6. Preferences & About
    menu->addAction("Preferences...\tF5", [parentWindow]() {
        parentWindow->openPreferencesDialog();
    });
    menu->addAction("Playback / System Info...\tCtrl+F1", [parentWindow]() {
        parentWindow->openMediaInfoDialog();
    });
    menu->addAction("About JonakiPlayer...\tF1", [parentWindow]() {
        QMessageBox::about(parentWindow, "About JonakiPlayer",
                           QString("JonakiPlayer v%1\nClean-Room PotPlayer Reimplementation\nC++20, Qt 6, libmpv")
                               .arg(QString::fromUtf8(APP_VERSION.data())));
    });

    menu->addSeparator();
    menu->addAction("Exit\tAlt+F4", [parentWindow]() {
        parentWindow->close();
    });

    return menu;
}

} // namespace Jonaki
