#include "ContextMenuBuilder.h"
#include "MainWindow.h"
#include "BottomControlBar.h"
#include "FrameCaptureHelper.h"
#include "OpenUrlDialog.h"
#include "../playback/IPlaybackEngine.h"
#include "../audio/AudioPresets.h"
#include "../input/ActionManager.h"
#include "../playlist/PlaylistController.h"
#include "../playlist/BookmarkManager.h"
#include "../settings/SettingsManager.h"
#include "../theme/ThemeManager.h"
#include "../network/UrlValidator.h"
#include "core/Constants.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QInputDialog>
#include <QMessageBox>
#include <sstream>
#include <iomanip>

namespace Jonaki {

static QString fmtAct(PlayerAction act, const QString& label) {
    std::string hk = ActionManager::instance().effectiveHotkey(act);
    if (hk.empty()) return label;
    return label + "\t" + QString::fromStdString(hk);
}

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
    openMenu->addAction(fmtAct(PlayerAction::OpenFile, "Open File(s)..."), [parentWindow]() {
        parentWindow->openFileDialog();
    });
    openMenu->addAction(fmtAct(PlayerAction::OpenFolder, "Open Folder..."), [parentWindow]() {
        QString dir = QFileDialog::getExistingDirectory(parentWindow, "Open Media Folder");
        if (!dir.isEmpty() && parentWindow->playlistController()) {
            const int before = parentWindow->playlistController()->model()->rowCount();
            parentWindow->playlistController()->addPath(dir);
            const int after = parentWindow->playlistController()->model()->rowCount();
            if (after > before) {
                parentWindow->playlistController()->playIndex(before);
            }
        }
    });
    openMenu->addAction(fmtAct(PlayerAction::OpenUrl, "Open URL..."), [parentWindow]() {
        parentWindow->openUrlDialog();
    });
    openMenu->addAction(fmtAct(PlayerAction::FileNavigator, "File Navigator..."), [parentWindow]() {
        parentWindow->openFileNavigatorDialog();
    });
    openMenu->addAction(fmtAct(PlayerAction::ReopenLast, "Reopen Current / Last Item"), [parentWindow]() {
        parentWindow->reopenLastItem();
    });
    openMenu->addAction(fmtAct(PlayerAction::ClosePlayback, "Close Playback"), [parentWindow]() {
        parentWindow->closePlayback();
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
    auto* recentDirMenu = openMenu->addMenu("Recent Folders");
    {
        QStringList dirs = parentWindow->recentFolders();
        if (dirs.isEmpty()) {
            QAction* emptyDir = recentDirMenu->addAction("(No Recent Folders)");
            emptyDir->setEnabled(false);
        } else {
            for (const QString& dir : dirs) {
                QString lbl = QDir(dir).dirName();
                if (lbl.isEmpty()) lbl = dir;
                recentDirMenu->addAction(lbl, [parentWindow, dir]() {
                    parentWindow->openMediaPath(dir);
                });
            }
        }
    }
    if (!parentWindow->currentMediaPath().isEmpty()) {
        openMenu->addAction(fmtAct(PlayerAction::CopyMediaName, "Copy Current Item's Name"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::CopyMediaName);
        });
        openMenu->addAction(fmtAct(PlayerAction::CopyMediaPath, "Copy Current Media Path"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::CopyMediaPath);
        });
        openMenu->addAction(fmtAct(PlayerAction::CopyMediaPathAndName, "Copy Current Path && Name"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::CopyMediaPathAndName);
        });
    }
    {
        auto* openModeMenu = openMenu->addMenu("When Files Opened");
        const int curOpenMode = SettingsManager::instance().getBool("Playback", "AutoAddSimilarFiles", true)
                                    ? std::clamp(SettingsManager::instance().getInt("Playback", "FileOpenAddMode", 1), 1, 2)
                                    : 0;
        const char* modeLabels[3] = {
            "Add only selected files to playlist",
            "Add together similar files to playlist",
            "Add together all files to playlist"
        };
        for (int m = 0; m < 3; ++m) {
            QAction* om = openModeMenu->addAction(modeLabels[m], [m]() {
                SettingsManager::instance().setInt("Playback", "FileOpenAddMode", m);
                SettingsManager::instance().setBool("Playback", "AutoAddSimilarFiles", m != 0);
            });
            om->setCheckable(true);
            om->setChecked(curOpenMode == m);
        }
    }
    auto* favMenu = openMenu->addMenu("Album / Favorites");
    {
        favMenu->addAction(fmtAct(PlayerAction::AddToFavorites, "Add Current Item to Favorites"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::AddToFavorites);
        });
        favMenu->addAction(fmtAct(PlayerAction::AddFolderToFavorites, "Add Current Folder to Favorites"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::AddFolderToFavorites);
        });
        favMenu->addAction(fmtAct(PlayerAction::ManageFavorites, "Edit Favorites..."), [parentWindow]() {
            parentWindow->openEditFavoritesDialog();
        });
        favMenu->addSeparator();
        QStringList favs = parentWindow->favoriteItems();
        if (favs.isEmpty()) {
            QAction* emptyFav = favMenu->addAction("(No Favorites Saved)");
            emptyFav->setEnabled(false);
        } else {
            for (const QString& favPath : favs) {
                QFileInfo fi(favPath);
                QString lbl = UrlValidator::isValidMediaUrl(favPath)
                                  ? UrlValidator::sanitizeForLogging(favPath)
                                  : (fi.isDir() ? QString("[Folder] %1").arg(fi.fileName()) : fi.fileName());
                if (lbl.isEmpty()) lbl = favPath;
                favMenu->addAction(lbl, [parentWindow, favPath]() {
                    parentWindow->openMediaPath(favPath);
                });
            }
            favMenu->addSeparator();
            favMenu->addAction("Clear Favorites", [parentWindow]() {
                parentWindow->clearFavorites();
            });
        }
    }

    menu->addSeparator();

    // 2. Playback Submenu
    auto* playMenu = menu->addMenu("Playback");
    playMenu->addAction(fmtAct(PlayerAction::TogglePlayPause, "Play / Pause"), [parentWindow]() {
        parentWindow->togglePlayPauseWithOverlay();
    });
    playMenu->addAction(fmtAct(PlayerAction::Stop, "Stop"), [parentWindow]() {
        parentWindow->engine()->stop();
    });
    playMenu->addAction(fmtAct(PlayerAction::JumpToBeginning, "Jump to Beginning"), [parentWindow]() {
        parentWindow->engine()->seek(0.0, true);
        parentWindow->engine()->showOsdMessage("Jump to Beginning (00:00:00)");
    });
    playMenu->addAction(fmtAct(PlayerAction::JumpToTime, "Jump to Time..."), [parentWindow]() {
        parentWindow->openJumpToTimeDialog();
    });
    playMenu->addAction(fmtAct(PlayerAction::ShowPlaybackInfoOsd, "Show Playback Info"), [parentWindow]() {
        parentWindow->showPlaybackInfoOsd();
    });
    playMenu->addAction(fmtAct(PlayerAction::SceneBrowserTime, "Scene Browser (Time Interval)..."), [parentWindow]() {
        parentWindow->openSceneBrowserDialog(0);
    });
    playMenu->addAction(fmtAct(PlayerAction::SceneBrowserChapters, "Scene Browser (Chapters / Bookmarks)..."), [parentWindow]() {
        parentWindow->openSceneBrowserDialog(1);
    });
    auto* chapterMenu = playMenu->addMenu("Chapters");
    {
        chapterMenu->addAction(fmtAct(PlayerAction::ChapterPrevious, "Previous Chapter"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::ChapterPrevious);
        });
        chapterMenu->addAction(fmtAct(PlayerAction::ChapterNext, "Next Chapter"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::ChapterNext);
        });
        chapterMenu->addSeparator();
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
    playMenu->addAction(fmtAct(PlayerAction::StepFrameForward, "Frame Step Forward"), [parentWindow]() {
        parentWindow->engine()->stepFrame(1);
    });
    playMenu->addAction(fmtAct(PlayerAction::StepFrameBackward, "Frame Step Backward"), [parentWindow]() {
        parentWindow->engine()->stepFrame(-1);
    });
    playMenu->addAction(fmtAct(PlayerAction::SeekPreviousKeyframe, "Previous Keyframe"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SeekPreviousKeyframe);
    });
    playMenu->addAction(fmtAct(PlayerAction::SeekNextKeyframe, "Next Keyframe"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SeekNextKeyframe);
    });
    playMenu->addSeparator();
    playMenu->addAction(fmtAct(PlayerAction::SpeedReset, "Speed: 1.0x (Normal)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SpeedReset);
    });
    playMenu->addAction(fmtAct(PlayerAction::SpeedUp, "Speed: Faster (+0.1x)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SpeedUp);
    });
    playMenu->addAction(fmtAct(PlayerAction::SpeedDown, "Speed: Slower (-step)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SpeedDown);
    });
    auto* spdPresetMenu = playMenu->addMenu("Playback Speed Presets");
    {
        double curSpd = parentWindow->engine()->getSpeed();
        for (double s : {0.5, 0.75, 1.0, 1.25, 1.5, 2.0}) {
            QAction* sa = spdPresetMenu->addAction(QString("%1x").arg(s, 0, 'g', 3), [parentWindow, s]() {
                parentWindow->engine()->setSpeed(s);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage(QString::asprintf("Speed: %.2fx", s).toStdString());
            });
            sa->setCheckable(true);
            sa->setChecked(std::abs(curSpd - s) < 0.03);
        }
    }
    playMenu->addAction(fmtAct(PlayerAction::JumpMiddlePoint, "Jump to Middle (50%)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::JumpMiddlePoint);
    });
    playMenu->addAction(fmtAct(PlayerAction::Jump30sBeforeEnd, "Jump to 30s Before End"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::Jump30sBeforeEnd);
    });
    playMenu->addSeparator();
    auto* bmMenu = playMenu->addMenu("Chapters & Bookmarks");
    {
        bmMenu->addAction(fmtAct(PlayerAction::ChapterBookmarkManager, "Chapter / Bookmark Manager..."), [parentWindow]() {
            parentWindow->openChapterBookmarkDialog();
        });
        bmMenu->addAction(fmtAct(PlayerAction::AddBookmark, "Add Quick Bookmark at Current Position"), [parentWindow]() {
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
            bmMenu->addAction("Clear All Bookmarks", [parentWindow, curMedia]() {
                BookmarkManager::saveBookmarks(curMedia, {});
                parentWindow->refreshBookmarkMarkers();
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
    abMenu->addAction(fmtAct(PlayerAction::LoopSetA, "Set Start Point (A)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopSetA);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopSetB, "Set End Point (B)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopSetB);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopClearA, "Clear Point (A)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopClearA);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopClearB, "Clear Point (B)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopClearB);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopShiftABack01s, "Fine Shift A (-0.1s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopShiftABack01s);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopShiftAFwd01s, "Fine Shift A (+0.1s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopShiftAFwd01s);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopShiftBBack01s, "Fine Shift B (-0.1s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopShiftBBack01s);
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopShiftBFwd01s, "Fine Shift B (+0.1s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopShiftBFwd01s);
    });
    abMenu->addAction(fmtAct(PlayerAction::RepeatMarkedSection, "Repeat Current Marked Section"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::RepeatMarkedSection);
    });
    abMenu->addAction(fmtAct(PlayerAction::ShiftAbLoopLeft, "Shift A-B Range Earlier (-1s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::ShiftAbLoopLeft);
    });
    abMenu->addAction(fmtAct(PlayerAction::ShiftAbLoopRight, "Shift A-B Range Later (+1s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::ShiftAbLoopRight);
    });
    abMenu->addAction(fmtAct(PlayerAction::RepeatCurrentSubtitle, "Repeat Current Subtitle Cue"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::RepeatCurrentSubtitle);
    });
    abMenu->addAction(fmtAct(PlayerAction::AbRepeatList, "A-B Repeat Sections & Loop Count..."), [parentWindow]() {
        parentWindow->openAbRepeatListDialog();
    });
    abMenu->addAction(fmtAct(PlayerAction::LoopToggle, "Toggle / Clear A-B Loop"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoopToggle);
    });

    auto* skipMenu = playMenu->addMenu("Skip Intro / Outro");
    QAction* skipEnAct = skipMenu->addAction(fmtAct(PlayerAction::ToggleSkipIntroOutro, "Enable Auto-Skip Intro/Outro"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::ToggleSkipIntroOutro);
    });
    skipEnAct->setCheckable(true);
    skipEnAct->setChecked(SettingsManager::instance().getBool("Playback", "SkipEnabled", false));
    skipMenu->addAction(fmtAct(PlayerAction::SkipSetup, "Skip Intro/Outro Settings..."), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SkipSetup);
    });

    // 3. Audio Submenu
    auto* audioMenu = menu->addMenu("Audio");
    auto* audioTrackMenu = audioMenu->addMenu("Audio Track");
    audioTrackMenu->addAction(fmtAct(PlayerAction::CycleAudioTrack, "Cycle Audio Track"), [parentWindow]() {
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
                    parentWindow->syncControlBox();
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
    audioMenu->addAction(fmtAct(PlayerAction::VolumeUp, "Volume Up (+5%)"), [parentWindow]() {
        int vol = std::min(200, parentWindow->engine()->getVolume() + 5);
        parentWindow->engine()->setVolume(vol);
        if (parentWindow->controlBar()) parentWindow->controlBar()->setVolume(vol);
        parentWindow->syncControlBox();
    });
    audioMenu->addAction(fmtAct(PlayerAction::VolumeDown, "Volume Down (-5%)"), [parentWindow]() {
        int vol = std::max(0, parentWindow->engine()->getVolume() - 5);
        parentWindow->engine()->setVolume(vol);
        if (parentWindow->controlBar()) parentWindow->controlBar()->setVolume(vol);
        parentWindow->syncControlBox();
    });
    {
        QAction* muteAct = audioMenu->addAction(fmtAct(PlayerAction::ToggleMute, "Mute / Unmute"), [parentWindow]() {
            bool m = !parentWindow->engine()->isMute();
            parentWindow->engine()->setMute(m);
            if (parentWindow->controlBar()) parentWindow->controlBar()->setMuted(m);
            parentWindow->syncControlBox();
        });
        muteAct->setCheckable(true);
        muteAct->setChecked(parentWindow->engine()->isMute());
    }
    audioMenu->addSeparator();
    {
        QAction* eqAct = audioMenu->addAction(fmtAct(PlayerAction::ToggleEqualizer, "Use Equalizer"), [parentWindow]() {
            bool eq = !parentWindow->engine()->isEqualizerEnabled();
            parentWindow->engine()->setEqualizerEnabled(eq);
            parentWindow->syncControlBox();
            parentWindow->engine()->showOsdMessage(eq ? "Equalizer: Enabled" : "Equalizer: Disabled");
        });
        eqAct->setCheckable(true);
        eqAct->setChecked(parentWindow->engine()->isEqualizerEnabled());
    }
    auto* eqPresetMenu = audioMenu->addMenu("Equalizer Presets");
    for (const auto& pr : getAllEqPresets()) {
        eqPresetMenu->addAction(QString::fromStdString(pr.name), [parentWindow, pr]() {
            if (!parentWindow->engine()) return;
            std::string bandsStr;
            for (int b = 0; b < 10; ++b) {
                parentWindow->engine()->setEqualizerBand(b, pr.bands[b]);
                if (b > 0) bandsStr += ";";
                bandsStr += std::to_string(static_cast<int>(std::lround(pr.bands[b])));
            }
            SettingsManager::instance().setString("Audio", "EqualizerBands", bandsStr);
            if (pr.name != "Flat (Default)" && !parentWindow->engine()->isEqualizerEnabled()) {
                parentWindow->engine()->setEqualizerEnabled(true);
            }
            parentWindow->syncControlBox();
            parentWindow->engine()->showOsdMessage("EQ Preset: " + pr.name);
        });
    }
    {
        QAction* normAct = audioMenu->addAction(fmtAct(PlayerAction::ToggleNormalizer, "Normalizer (Auto Volume Control)"), [parentWindow]() {
            bool norm = !parentWindow->engine()->isAudioNormalizationEnabled();
            parentWindow->engine()->setAudioNormalization(norm);
            parentWindow->syncControlBox();
            parentWindow->engine()->showOsdMessage(norm ? "Normalizer: Enabled" : "Normalizer: Disabled");
        });
        normAct->setCheckable(true);
        normAct->setChecked(parentWindow->engine()->isAudioNormalizationEnabled());
    }
    auto* fxMenu = audioMenu->addMenu("Audio Effects");
    {
        AudioEffects curFx = parentWindow->engine()->getAudioEffects();
        auto addFxAct = [fxMenu, parentWindow, curFx](const QString& label, bool checked, auto mutator) {
            QAction* a = fxMenu->addAction(label, [parentWindow, curFx, mutator]() {
                AudioEffects next = curFx;
                mutator(next);
                parentWindow->engine()->setAudioEffects(next);
                parentWindow->syncControlBox();
            });
            a->setCheckable(true);
            a->setChecked(checked);
        };
        addFxAct(fmtAct(PlayerAction::AudioFxCrystal, "Crystal (Treble Clarity)"), curFx.crystal, [](AudioEffects& f) { f.crystal = !f.crystal; });
        addFxAct(fmtAct(PlayerAction::AudioFxDenoise, "Noise Reduction"), curFx.noiseReduction, [](AudioEffects& f) { f.noiseReduction = !f.noiseReduction; });
        addFxAct(fmtAct(PlayerAction::AudioFxEcho, "Echo / Reverb"), curFx.echo, [](AudioEffects& f) { f.echo = !f.echo; });
        addFxAct(fmtAct(PlayerAction::AudioFxVoiceRemoval, "Voice Removal (Karaoke)"), curFx.voiceRemoval, [](AudioEffects& f) { f.voiceRemoval = !f.voiceRemoval; });
        addFxAct(fmtAct(PlayerAction::AudioFxVoiceEmphasis, "Voice Emphasis"), curFx.voiceEmphasis, [](AudioEffects& f) { f.voiceEmphasis = !f.voiceEmphasis; });
        addFxAct(fmtAct(PlayerAction::AudioFxSwapStereo, "Swap Stereo Channels"), curFx.swapStereo, [](AudioEffects& f) { f.swapStereo = !f.swapStereo; });
        fxMenu->addSeparator();
        auto* chSub = fxMenu->addMenu("Channel Output");
        chSub->addAction(fmtAct(PlayerAction::CycleAudioChannelMode, "Cycle Channel Output"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::CycleAudioChannelMode);
        });
        chSub->addSeparator();
        const char* chNames[3] = {"Stereo (Both)", "Left Channel Only", "Right Channel Only"};
        for (int m = 0; m < 3; ++m) {
            QAction* ca = chSub->addAction(chNames[m], [parentWindow, curFx, m]() {
                AudioEffects next = curFx;
                next.channelMode = m;
                parentWindow->engine()->setAudioEffects(next);
                parentWindow->syncControlBox();
            });
            ca->setCheckable(true);
            ca->setChecked(curFx.channelMode == m);
        }
    }
    audioMenu->addSeparator();
    {
        auto* preampMenu = audioMenu->addMenu("PreAmp Gain");
        preampMenu->addAction(fmtAct(PlayerAction::PreAmpUp, "Increase PreAmp (+1 dB)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::PreAmpUp);
        });
        preampMenu->addAction(fmtAct(PlayerAction::PreAmpDown, "Decrease PreAmp (-1 dB)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::PreAmpDown);
        });
        preampMenu->addSeparator();
        double curPre = parentWindow->engine()->getAudioPreampDb();
        for (double db : {0.0, 3.0, 6.0, 9.0, 12.0}) {
            QString lbl = (db == 0.0) ? "0 dB (Off)" : QString("+%1 dB").arg(static_cast<int>(db));
            QAction* pa = preampMenu->addAction(lbl, [parentWindow, db, lbl]() {
                parentWindow->engine()->setAudioPreampDb(db);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage("Audio PreAmp: " + lbl.toStdString());
            });
            pa->setCheckable(true);
            pa->setChecked(std::abs(curPre - db) < 0.2);
        }
        auto* balMenu = preampMenu->addMenu("Stereo Balance");
        const double curBal = parentWindow->engine()->getAudioBalance();
        for (const auto& bp : std::vector<std::pair<QString, double>>{
                 {"Left Only (-100%)", -1.0}, {"Left 50%", -0.5}, {"Center (0%)", 0.0}, {"Right 50%", 0.5}, {"Right Only (+100%)", 1.0}}) {
            QAction* ba = balMenu->addAction(bp.first, [parentWindow, bp]() {
                SettingsManager::instance().setDouble("Audio", "Balance", bp.second);
                parentWindow->engine()->setAudioBalance(bp.second);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage("Audio Balance: " + bp.first.toStdString());
            });
            ba->setCheckable(true);
            ba->setChecked(std::abs(curBal - bp.second) < 0.12);
        }
        auto* srMenu = audioMenu->addMenu("Output Sample Rate / Resample");
        int curSr = parentWindow->engine()->getAudioOutputSampleRate();
        for (int sr : {0, 44100, 48000, 96000, 192000}) {
            QString lbl = (sr == 0) ? "Source / Auto" : QString("%1 Hz").arg(sr);
            QAction* sa = srMenu->addAction(lbl, [parentWindow, sr, lbl]() {
                parentWindow->engine()->setAudioOutputSampleRate(sr);
                parentWindow->engine()->showOsdMessage("Audio Resample: " + lbl.toStdString());
            });
            sa->setCheckable(true);
            sa->setChecked(curSr == sr);
        }
        QAction* pitchAct = audioMenu->addAction(fmtAct(PlayerAction::AudioStretchToggle, "Pitch Correction (Time Stretch)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::AudioStretchToggle);
        });
        pitchAct->setCheckable(true);
        pitchAct->setChecked(parentWindow->engine()->isAudioPitchCorrectionEnabled());
    }
    auto* audioSyncMenu = audioMenu->addMenu("Audio Sync");
    audioSyncMenu->addAction(fmtAct(PlayerAction::AudioDelaySlower, "Decrease Audio Sync (-0.05s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::AudioDelaySlower);
    });
    audioSyncMenu->addAction(fmtAct(PlayerAction::AudioDelayFaster, "Increase Audio Sync (+0.05s)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::AudioDelayFaster);
    });
    audioSyncMenu->addAction(fmtAct(PlayerAction::AudioDelayReset, "Default Audio Sync"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::AudioDelayReset);
    });

    auto* vizMenu = audioMenu->addMenu("Audio Visualization");
    int curViz = SettingsManager::instance().getInt("Audio", "VisualizationMode", 0);
    for (const auto& vp : std::vector<std::pair<QString, int>>{
             {"Off (Cover Art / Logo)", 0}, {"Spectrum Bars", 1}, {"Waveform", 2}, {"Floating Peak Bars", 3}}) {
        QAction* va = vizMenu->addAction(vp.first, [parentWindow, m = vp.second, lbl = vp.first]() {
            parentWindow->setAudioVisualizationMode(m);
            if (parentWindow->engine()) {
                parentWindow->engine()->showOsdMessage("Visualization: " + lbl.toStdString());
            }
        });
        va->setCheckable(true);
        va->setChecked(curViz == vp.second);
    }

    // 4. Video Submenu
    auto* videoMenu = menu->addMenu("Video");
    auto* arMenu = videoMenu->addMenu("Aspect Ratio");
    arMenu->addAction(fmtAct(PlayerAction::CycleAspectRatio, "Cycle Aspect Ratio"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::CycleAspectRatio);
    });
    arMenu->addSeparator();
    {
        std::string curAr = parentWindow->engine()->getAspectRatio();
        for (const auto& pair : std::vector<std::pair<QString, std::string>>{
                 {"Default (Source)", "default"}, {"16:9", "16:9"}, {"4:3", "4:3"},
                 {"16:10", "16:10"}, {"1:1", "1:1"}, {"1.85:1", "1.85:1"}, {"2.35:1", "2.35:1"}}) {
            QAction* ara = arMenu->addAction(pair.first, [parentWindow, pair]() {
                parentWindow->engine()->setAspectRatio(pair.second);
                SettingsManager::instance().setString("Video", "AspectRatio", pair.second == "default" ? "Default" : pair.second);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage("Aspect Ratio: " + pair.first.toStdString());
            });
            ara->setCheckable(true);
            ara->setChecked(curAr == pair.second);
        }
    }

    auto* deintMenu = videoMenu->addMenu("Deinterlacing");
    deintMenu->addAction(fmtAct(PlayerAction::CycleDeinterlacing, "Cycle Deinterlacing Mode"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::CycleDeinterlacing);
    });
    deintMenu->addSeparator();
    {
        std::string curDeint = parentWindow->engine()->getDeinterlacing();
        for (const auto& pair : std::vector<std::pair<QString, std::string>>{{"Off", "off"}, {"Auto", "auto"}, {"On", "on"}}) {
            QAction* da = deintMenu->addAction(pair.first, [parentWindow, pair]() {
                parentWindow->engine()->setDeinterlacing(pair.second);
                SettingsManager::instance().setString("Video", "DeinterlaceMode", pair.second);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage("Deinterlacing: " + pair.first.toStdString());
            });
            da->setCheckable(true);
            da->setChecked(curDeint == pair.second);
        }
    }
    deintMenu->addSeparator();
    {
        auto* algSub = deintMenu->addMenu("Algorithm");
        std::string curAlg = SettingsManager::instance().getString("Video", "DeinterlaceMethod", "Auto (Default)");
        for (const char* alg : {"Auto (Default)", "Yadif", "Bwdif", "Bob (2x)"}) {
            QAction* aa = algSub->addAction(alg, [parentWindow, alg]() {
                SettingsManager::instance().setString("Video", "DeinterlaceMethod", alg);
                parentWindow->engine()->setDeinterlaceMethod(alg);
                parentWindow->engine()->showOsdMessage(std::string("Deinterlace Method: ") + alg);
            });
            aa->setCheckable(true);
            aa->setChecked(curAlg == alg);
        }
    }

    auto* vfxMenu = videoMenu->addMenu("Video Effects (Filters)");
    {
        VideoEffects vfx = parentWindow->engine()->getVideoEffects();
        auto addVfx = [vfxMenu, parentWindow, vfx](const QString& label, bool checked, auto mutator) {
            QAction* a = vfxMenu->addAction(label, [parentWindow, vfx, mutator]() {
                VideoEffects next = vfx;
                mutator(next);
                parentWindow->engine()->setVideoEffects(next);
            });
            a->setCheckable(true);
            a->setChecked(checked);
        };
        addVfx(fmtAct(PlayerAction::VideoFxSharpen, "Sharpen (Unsharp)"), vfx.sharpen, [](VideoEffects& f) { f.sharpen = !f.sharpen; });
        addVfx(fmtAct(PlayerAction::VideoFxSoften, "Soften (Gaussian)"), vfx.soften, [](VideoEffects& f) { f.soften = !f.soften; });
        addVfx(fmtAct(PlayerAction::VideoFxDeblock, "Deblock"), vfx.deblock, [](VideoEffects& f) { f.deblock = !f.deblock; });
        addVfx(fmtAct(PlayerAction::VideoFxDenoise, "3D Denoise (hqdn3d)"), vfx.denoise3d, [](VideoEffects& f) { f.denoise3d = !f.denoise3d; });
        addVfx(fmtAct(PlayerAction::VideoFxGradualDenoise, "Gradual Denoise"), vfx.gradualDenoise, [](VideoEffects& f) { f.gradualDenoise = !f.gradualDenoise; });
        addVfx(fmtAct(PlayerAction::VideoFxDeband, "Deband (Gradient Smooth)"), vfx.deband, [](VideoEffects& f) { f.deband = !f.deband; });
        addVfx(fmtAct(PlayerAction::VideoFxMotionBlur, "Motion Blur (Frame Blend)"), vfx.motionBlur, [](VideoEffects& f) { f.motionBlur = !f.motionBlur; });
        addVfx(fmtAct(PlayerAction::VideoFxLevels, "Auto Levels / Contrast"), vfx.autoLevels, [](VideoEffects& f) { f.autoLevels = !f.autoLevels; });
    }

    auto* rotMenu = videoMenu->addMenu("Video Rotation");
    rotMenu->addAction(fmtAct(PlayerAction::CycleRotation, "Cycle Screen Rotation"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::CycleRotation);
    });
    rotMenu->addSeparator();
    int curRot = parentWindow->engine()->getVideoRotation();
    for (int deg : {0, 90, 180, 270}) {
        QString label = (deg == 0) ? "0° (Normal)" : QString("%1°").arg(deg);
        QAction* aa = rotMenu->addAction(label, [parentWindow, deg, label]() {
            parentWindow->engine()->setVideoRotation(deg);
            parentWindow->syncControlBox();
            parentWindow->engine()->showOsdMessage("Rotation: " + label.toStdString());
        });
        aa->setCheckable(true);
        aa->setChecked(curRot == deg);
    }
    rotMenu->addSeparator();
    const int curArRot = SettingsManager::instance().getInt("Video", "AutoRotateMode", 0);
    for (const auto& rm : std::vector<std::pair<QString, int>>{
             {"Auto Rotate: Off / Container Metadata", 0},
             {"Auto Rotate 0° / 90° by Aspect Ratio", 1},
             {"Auto Rotate 180° / 270° by Aspect Ratio", 2}}) {
        QAction* ra = rotMenu->addAction(rm.first, [parentWindow, rm]() {
            SettingsManager::instance().setInt("Video", "AutoRotateMode", rm.second);
            parentWindow->applyAutoRotateForMedia();
            parentWindow->syncControlBox();
        });
        ra->setCheckable(true);
        ra->setChecked(curArRot == rm.second);
    }

    auto* zoomMenu = videoMenu->addMenu("Pan & Scan / Zoom");
    zoomMenu->addAction(fmtAct(PlayerAction::ZoomIn, "Zoom In (+10%)"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::ZoomIn); });
    zoomMenu->addAction(fmtAct(PlayerAction::ZoomOut, "Zoom Out (-10%)"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::ZoomOut); });
    zoomMenu->addAction(fmtAct(PlayerAction::ZoomReset, "Reset Zoom & Pan"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::ZoomReset); });
    zoomMenu->addAction(fmtAct(PlayerAction::VideoPanReset, "Center / Reset Pan"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::VideoPanReset); });
    zoomMenu->addSeparator();
    {
        QAction* fillAct = zoomMenu->addAction(fmtAct(PlayerAction::ToggleFillMode, "Stretch / Fill Screen (Crop)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::ToggleFillMode);
        });
        fillAct->setCheckable(true);
        fillAct->setChecked(parentWindow->engine()->isVideoFillMode());
    }
    zoomMenu->addSeparator();
    zoomMenu->addAction(fmtAct(PlayerAction::WindowMinSize, "Window Size: Minimum"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowMinSize); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowScale05x, "Window Size: 0.5x"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowScale05x); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowScale10x, "Window Size: 1.0x (Original)"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowScale10x); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowScale15x, "Window Size: 1.5x"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowScale15x); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowScale20x, "Window Size: 2.0x"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowScale20x); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowMaxSize, "Window Size: Maximum Fit"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowMaxSize); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowDesktopMax, "Maximize to Desktop"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowDesktopMax); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowFitAspect, "Fit Window to Video AR"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowFitAspect); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowCenter, "Center Window on Screen"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowCenter); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowSizeGrow, "Increase Window Size (+10%)"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowSizeGrow); });
    zoomMenu->addAction(fmtAct(PlayerAction::WindowSizeShrink, "Decrease Window Size (-10%)"), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::WindowSizeShrink); });
    zoomMenu->addAction(fmtAct(PlayerAction::CustomWindowSize, "Custom Window Size..."), [parentWindow]() { parentWindow->triggerPlayerAction(PlayerAction::CustomWindowSize); });

    videoMenu->addSeparator();

    auto* shaderMenu = videoMenu->addMenu("Pixel Shaders (Stackable)");
    {
        QStringList activeList = parentWindow->activeShaders();
        shaderMenu->addAction(fmtAct(PlayerAction::ShaderPreResizeStack, "Configure Pre-Resize Stack..."), [parentWindow]() {
            parentWindow->openShaderStackDialog(0);
        });
        shaderMenu->addAction(fmtAct(PlayerAction::ShaderPostResizeStack, "Configure Post-Resize Stack..."), [parentWindow]() {
            parentWindow->openShaderStackDialog(1);
        });
        QAction* offAct = shaderMenu->addAction("Clear All Shaders", [parentWindow]() {
            parentWindow->clearPixelShaders();
        });
        offAct->setCheckable(true);
        offAct->setChecked(activeList.isEmpty());
        shaderMenu->addSeparator();
        for (const QString& sFile : parentWindow->availableShaders()) {
            QString nice = QFileInfo(sFile).completeBaseName();
            nice.replace('_', ' ');
            QAction* a = shaderMenu->addAction(nice, [parentWindow, sFile]() {
                parentWindow->togglePixelShader(sFile);
            });
            a->setCheckable(true);
            a->setChecked(activeList.contains(sFile));
        }
        shaderMenu->addSeparator();
        shaderMenu->addAction("Open Pixel Shader Folder", [parentWindow]() {
            QString d = parentWindow->shaderDirectoryPath();
            if (!d.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(d));
        });
    }

    auto* txMenu = videoMenu->addMenu("Video Transform");
    {
        bool fh = parentWindow->engine()->isVideoFlipHorizontal();
        bool fv = parentWindow->engine()->isVideoFlipVertical();
        QAction* actH = txMenu->addAction("Flip Horizontal", [parentWindow, fh, fv]() {
            parentWindow->engine()->setVideoFlip(!fh, fv);
            parentWindow->syncControlBox();
        });
        actH->setCheckable(true);
        actH->setChecked(fh);
        QAction* actV = txMenu->addAction("Flip Vertical", [parentWindow, fh, fv]() {
            parentWindow->engine()->setVideoFlip(fh, !fv);
            parentWindow->syncControlBox();
        });
        actV->setCheckable(true);
        actV->setChecked(fv);
        txMenu->addSeparator();
        txMenu->addAction(fmtAct(PlayerAction::VideoStretchHorizInc, "Stretch Horizontally (+10%)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::VideoStretchHorizInc);
        });
        txMenu->addAction(fmtAct(PlayerAction::VideoStretchHorizDec, "Compress Horizontally (-10%)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::VideoStretchHorizDec);
        });
        txMenu->addAction(fmtAct(PlayerAction::VideoStretchVertInc, "Stretch Vertically (+10%)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::VideoStretchVertInc);
        });
        txMenu->addAction(fmtAct(PlayerAction::VideoStretchVertDec, "Compress Vertically (-10%)"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::VideoStretchVertDec);
        });
        txMenu->addAction("Reset Transforms", [parentWindow]() {
            parentWindow->engine()->setVideoFlip(false, false);
            parentWindow->engine()->setVideoStretch(1.0, 1.0);
            parentWindow->syncControlBox();
        });
    }
    auto* extMenu = videoMenu->addMenu("Extend / Crop");
    {
        std::string curExt = parentWindow->engine()->getExtendCropPreset();
        extMenu->addAction(fmtAct(PlayerAction::CycleExtendCrop, "Cycle Extend / Crop Preset"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::CycleExtendCrop);
        });
        extMenu->addAction(fmtAct(PlayerAction::ExtendCropSettings, "Custom Pixel Margins..."), [parentWindow]() {
            parentWindow->openExtendCropDialog();
        });
        extMenu->addSeparator();
        for (const char* pName : {"Off", "4:3 Crop", "16:10 Crop", "16:9 Crop", "1.85:1 Crop", "2.35:1 Cinema Crop", "16:9 Expand", "16:10 Expand", "4:3 Expand", "1.85:1 Expand", "2.35:1 Expand"}) {
            QAction* ea = extMenu->addAction(pName, [parentWindow, pName]() {
                parentWindow->engine()->setExtendCropPreset(pName);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage(std::string("Extend / Crop: ") + pName);
            });
            ea->setCheckable(true);
            ea->setChecked(curExt == pName);
        }
    }
    {
        auto* vrMenu = videoMenu->addMenu("360° VR Projection");
        QAction* vrToggle = vrMenu->addAction(fmtAct(PlayerAction::ToggleVr360, "Enable 360° Equirectangular View"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::ToggleVr360);
        });
        vrToggle->setCheckable(true);
        vrToggle->setChecked(parentWindow->engine()->isVr360Enabled());
        vrMenu->addAction("Reset 360° Camera View", [parentWindow]() {
            parentWindow->engine()->setVr360View(0.0, 0.0, 90.0);
        });
    }
    auto* mode3dMenu = videoMenu->addMenu("3D Video Mode");
    {
        std::string cur3d = parentWindow->engine()->getStereo3DMode();
        mode3dMenu->addAction(fmtAct(PlayerAction::Cycle3DMode, "Cycle 3D Mode"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::Cycle3DMode);
        });
        mode3dMenu->addSeparator();
        for (const char* mName : {"Off", "SBS -> 2D Left", "TAB -> 2D Top", "SBS -> Anaglyph", "TAB -> Anaglyph"}) {
            QAction* mAct = mode3dMenu->addAction(mName, [parentWindow, mName]() {
                parentWindow->engine()->setStereo3DMode(mName);
                parentWindow->syncControlBox();
                parentWindow->engine()->showOsdMessage(std::string("3D Mode: ") + mName);
            });
            mAct->setCheckable(true);
            mAct->setChecked(cur3d == mName);
        }
        mode3dMenu->addSeparator();
        QAction* swap3d = mode3dMenu->addAction("Swap Left / Right Images", [parentWindow](bool checked) {
            SettingsManager::instance().setBool("Video", "Swap3DLeftRight", checked);
            parentWindow->engine()->setStereo3DSwapLeftRight(checked);
            parentWindow->engine()->showOsdMessage(checked ? "3D Swap L/R: On" : "3D Swap L/R: Off");
        });
        swap3d->setCheckable(true);
        swap3d->setChecked(parentWindow->engine()->isStereo3DSwapLeftRight());
        QAction* auto3d = mode3dMenu->addAction("Auto Detect 3D Input Format", [](bool checked) {
            SettingsManager::instance().setBool("Video", "AutoDetect3D", checked);
        });
        auto3d->setCheckable(true);
        auto3d->setChecked(SettingsManager::instance().getBool("Video", "AutoDetect3D", true));
    }

    auto* capMenu = videoMenu->addMenu("Video Capture");
    const CaptureMode srcCapMode = SettingsManager::instance().getBool("Capture", "IncludeSubtitles", false)
                                       ? CaptureMode::Subtitles
                                       : CaptureMode::Video;
    capMenu->addAction(fmtAct(PlayerAction::CaptureSourceFrame, "Save Current Source Frame"), [parentWindow, srcCapMode]() {
        FrameCaptureHelper::captureToFile(parentWindow->engine(), srcCapMode, parentWindow);
    });
    capMenu->addAction(fmtAct(PlayerAction::CaptureScreenFrame, "Save Current Screen Frame"), [parentWindow]() {
        FrameCaptureHelper::captureToFile(parentWindow->engine(), CaptureMode::Subtitles, parentWindow);
    });
    capMenu->addAction("Save Frame As...", [parentWindow]() {
        FrameCaptureHelper::saveFrameAs(parentWindow->engine(), CaptureMode::Subtitles, parentWindow);
    });
    capMenu->addAction(fmtAct(PlayerAction::CreateThumbnailSheet, "Create Thumbnail Contact Sheet..."), [parentWindow]() {
        parentWindow->createThumbnailSheet();
    });
    capMenu->addSeparator();
    capMenu->addAction(fmtAct(PlayerAction::CopySourceFrame, "Copy Current Source Frame"), [parentWindow, srcCapMode]() {
        FrameCaptureHelper::captureToClipboard(parentWindow->engine(), srcCapMode, parentWindow);
    });
    capMenu->addAction(fmtAct(PlayerAction::CopyScreenFrame, "Copy Current Screen Frame"), [parentWindow]() {
        FrameCaptureHelper::captureToClipboard(parentWindow->engine(), CaptureMode::Subtitles, parentWindow);
    });
    capMenu->addSeparator();
    {
        auto* fmtMenu = capMenu->addMenu("Capture Format");
        QString curFmt = FrameCaptureHelper::getCaptureFormat();
        for (const char* f : {"png", "jpg", "bmp"}) {
            QAction* fa = fmtMenu->addAction(QString(f).toUpper(), [f]() {
                FrameCaptureHelper::setCaptureFormat(f);
            });
            fa->setCheckable(true);
            fa->setChecked(curFmt == f);
        }

        QAction* storeMediaAct = capMenu->addAction("Store captured images into play folders", [](bool checked) {
            SettingsManager::instance().setBool("Capture", "StoreInMediaFolder", checked);
        });
        storeMediaAct->setCheckable(true);
        storeMediaAct->setChecked(SettingsManager::instance().getBool("Capture", "StoreInMediaFolder", false));

        QAction* includeSubAct = capMenu->addAction("Include message and subtitles in image", [](bool checked) {
            SettingsManager::instance().setBool("Capture", "IncludeSubtitles", checked);
        });
        includeSubAct->setCheckable(true);
        includeSubAct->setChecked(SettingsManager::instance().getBool("Capture", "IncludeSubtitles", false));

        QAction* seqAct = capMenu->addAction(fmtAct(PlayerAction::ToggleSequentialCapture, "Sequential Frame Capture"), [parentWindow]() {
            FrameCaptureHelper::toggleSequentialCapture(parentWindow->engine(), parentWindow);
        });
        seqAct->setCheckable(true);
        seqAct->setChecked(FrameCaptureHelper::isSequentialCaptureActive());
        capMenu->addAction("Sequential Frame Capture Settings...", [parentWindow]() {
            FrameCaptureHelper::configureSequentialCapture(parentWindow->engine(), parentWindow);
        });

        QAction* recAct = capMenu->addAction(fmtAct(PlayerAction::ToggleRecording, "Record Stream / Video"), [parentWindow]() {
            FrameCaptureHelper::toggleRecording(parentWindow->engine());
        });
        recAct->setCheckable(true);
        recAct->setChecked(parentWindow->engine()->isRecording() && !parentWindow->engine()->isAudioOnlyRecording());

        QAction* recAudioAct = capMenu->addAction(fmtAct(PlayerAction::RecordAudioOnly, "Record Audio Only..."), [parentWindow]() {
            FrameCaptureHelper::toggleAudioRecording(parentWindow->engine());
        });
        recAudioAct->setCheckable(true);
        recAudioAct->setChecked(parentWindow->engine()->isAudioOnlyRecording());
    }
    capMenu->addSeparator();
    capMenu->addAction("Set Image Storage Folder...", [parentWindow]() {
        FrameCaptureHelper::chooseCaptureDirectory(parentWindow);
    });
    capMenu->addAction("Capture Filename Template...", [parentWindow]() {
        FrameCaptureHelper::configureFilenameTemplate(parentWindow);
    });
    capMenu->addAction("Delete Last Saved Frame", [parentWindow]() {
        FrameCaptureHelper::deleteLastSavedFrame(parentWindow->engine());
    });
    capMenu->addAction("Open Image Storage Folder", [parentWindow]() {
        FrameCaptureHelper::openCaptureFolder(parentWindow);
    });

    // 5. Subtitles Submenu
    auto* subMenu = menu->addMenu("Subtitles");
    auto* subTrackMenu = subMenu->addMenu("Subtitle Track");
    subTrackMenu->addAction(fmtAct(PlayerAction::CycleSubtitleTrack, "Cycle Subtitle Track"), [parentWindow]() {
        parentWindow->cycleSubtitleTrack();
    });
    subTrackMenu->addAction("Disable Subtitles", [parentWindow]() {
        parentWindow->engine()->selectTrack("sub", -1);
        parentWindow->syncControlBox();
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
                    parentWindow->syncControlBox();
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
        secSubMenu->addAction(fmtAct(PlayerAction::CycleSecondarySubtitle, "Cycle Secondary Subtitle"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::CycleSecondarySubtitle);
        });
        secSubMenu->addSeparator();
        int secId = parentWindow->engine()->getSecondarySubtitleId();
        QAction* offAct = secSubMenu->addAction("Disable Secondary Subtitle", [parentWindow]() {
            parentWindow->engine()->selectSecondarySubtitle(-1);
            parentWindow->syncControlBox();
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
                    parentWindow->syncControlBox();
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
        secSubMenu->addSeparator();
        auto* secPosMenu = secSubMenu->addMenu("Secondary Subtitle Position");
        int curSecPos = SettingsManager::instance().getInt("Subtitles", "SecondaryPos", 0);
        for (const auto& sp : std::vector<std::pair<QString, int>>{
                 {"Top Margin (0%)", 0}, {"Upper Area (10%)", 10}, {"Lower Area (85%)", 85}, {"Bottom Margin (100%)", 100}}) {
            QAction* pa = secPosMenu->addAction(sp.first, [parentWindow, posVal = sp.second, lbl = sp.first]() {
                SettingsManager::instance().setInt("Subtitles", "SecondaryPos", posVal);
                parentWindow->engine()->setSecondarySubtitlePos(posVal);
                parentWindow->engine()->showOsdMessage("Secondary Sub Pos: " + lbl.toStdString());
            });
            pa->setCheckable(true);
            pa->setChecked(curSecPos == sp.second);
        }
    }
    subMenu->addAction(fmtAct(PlayerAction::LoadSubtitle, "Load Subtitle..."), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::LoadSubtitle);
    });
    subMenu->addAction(fmtAct(PlayerAction::AddSubtitle, "Add Subtitle (Keep Existing)..."), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::AddSubtitle);
    });
    subMenu->addAction(fmtAct(PlayerAction::ReloadSubtitles, "Reload Subtitles"), [parentWindow]() {
        parentWindow->engine()->reloadSubtitles();
        parentWindow->engine()->showOsdMessage("Subtitles: Reloaded");
    });
    subMenu->addAction(fmtAct(PlayerAction::SubtitleBrowser, "Browse / Sync Subtitles..."), [parentWindow]() {
        parentWindow->openSubtitleBrowser();
    });
    subMenu->addAction(fmtAct(PlayerAction::SubtitleSave, "Save Subtitle"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubtitleSave);
    });
    subMenu->addAction(fmtAct(PlayerAction::SubtitleSaveAsVideoName, "Save Subtitle As Video Name"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubtitleSaveAsVideoName);
    });
    subMenu->addAction(fmtAct(PlayerAction::SubtitleSaveAs, "Save Subtitle As..."), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubtitleSaveAs);
    });
    subMenu->addAction(fmtAct(PlayerAction::SubtitleConvertFps, "Convert Subtitle FPS..."), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubtitleConvertFps);
    });
    subMenu->addAction(fmtAct(PlayerAction::CopyCurrentSubtitle, "Copy Current Subtitle"), [parentWindow]() {
        parentWindow->copyCurrentSubtitle();
    });
    {
        QAction* visAct = subMenu->addAction(fmtAct(PlayerAction::ToggleSubtitles, "Show/Hide Subtitles"), [parentWindow]() {
            bool vis = !parentWindow->engine()->isSubtitleVisible();
            parentWindow->engine()->setSubtitleVisibility(vis);
            parentWindow->syncControlBox();
            parentWindow->engine()->showOsdMessage(vis ? "Subtitles: Show" : "Subtitles: Hide");
        });
        visAct->setCheckable(true);
        visAct->setChecked(parentWindow->engine()->isSubtitleVisible());
    }
    subMenu->addSeparator();
    const double subStep = SettingsManager::instance().getDouble("Subtitles", "DelayStep", 0.5);
    subMenu->addAction(fmtAct(PlayerAction::SubDelaySlower, QString("Subtitle Sync: Slower (-%1s)").arg(subStep, 0, 'g', 3)), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubDelaySlower);
    });
    subMenu->addAction(fmtAct(PlayerAction::SubDelayFaster, QString("Subtitle Sync: Faster (+%1s)").arg(subStep, 0, 'g', 3)), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubDelayFaster);
    });
    subMenu->addAction(fmtAct(PlayerAction::SubDelayReset, "Subtitle Sync: Reset"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubDelayReset);
    });
    subMenu->addAction(fmtAct(PlayerAction::AdjustSubtitleSync, "Adjust Subtitle Sync (ms)..."), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::AdjustSubtitleSync);
    });
    subMenu->addSeparator();
    auto* subStyleMenu = subMenu->addMenu("Subtitle Style & Placement");
    subStyleMenu->addAction(fmtAct(PlayerAction::SubPosUp, "Move Subtitles Up"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubPosUp);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubPosDown, "Move Subtitles Down"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubPosDown);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubPosReset, "Reset Vertical Position"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubPosReset);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubPosLeft, "Align Subtitle Left"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubPosLeft);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubPosCenter, "Align Subtitle Center"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubPosCenter);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubPosRight, "Align Subtitle Right"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubPosRight);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubSpacingHInc, "Increase Horizontal Spacing"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubSpacingHInc);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubSpacingHDec, "Decrease Horizontal Spacing"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubSpacingHDec);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubSpacingVInc, "Increase Vertical Offset"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubSpacingVInc);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubSpacingVDec, "Decrease Vertical Offset"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubSpacingVDec);
    });
    {
        QAction* fadeAct = subStyleMenu->addAction("Use Fade Effect", [](bool checked) {
            SettingsManager::instance().setBool("Subtitles", "FadeEffect", checked);
        });
        fadeAct->setCheckable(true);
        fadeAct->setChecked(SettingsManager::instance().getBool("Subtitles", "FadeEffect", false));
    }
    auto* cueNavMenu = subMenu->addMenu("Subtitle Cue Navigation");
    cueNavMenu->addAction(fmtAct(PlayerAction::SubJumpPrevCue, "Previous Subtitle Cue"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubJumpPrevCue);
    });
    cueNavMenu->addAction(fmtAct(PlayerAction::SubJumpCurrentCue, "Replay Current Subtitle Cue"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubJumpCurrentCue);
    });
    cueNavMenu->addAction(fmtAct(PlayerAction::SubJumpNextCue, "Next Subtitle Cue"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubJumpNextCue);
    });
    subStyleMenu->addSeparator();
    subStyleMenu->addAction(fmtAct(PlayerAction::SubFontSizeUp, "Increase Font Size (+2 pt)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubFontSizeUp);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubFontSizeDown, "Decrease Font Size (-2 pt)"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubFontSizeDown);
    });
    subStyleMenu->addAction(fmtAct(PlayerAction::SubBoldToggle, "Toggle Bold Text"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::SubBoldToggle);
    });
    {
        auto* marginMenu = subStyleMenu->addMenu("Subtitle Bottom Margin");
        marginMenu->addAction(fmtAct(PlayerAction::ToggleSubBottomMargin, "Cycle Bottom Margin"), [parentWindow]() {
            parentWindow->triggerPlayerAction(PlayerAction::ToggleSubBottomMargin);
        });
        marginMenu->addSeparator();
        double curRatio = parentWindow->engine()->getSubtitleBottomMarginRatio();
        for (int pct : {0, 5, 10, 15, 20, 25, 30}) {
            QAction* ma = marginMenu->addAction(pct == 0 ? "0% (Off)" : QString("%1%").arg(pct), [parentWindow, pct]() {
                SettingsManager::instance().setDouble("Subtitles", "BottomMarginRatio", pct / 100.0);
                parentWindow->applyEffectiveSubBottomMargin();
                parentWindow->syncControlBox();
            });
            ma->setCheckable(true);
            ma->setChecked(std::abs(curRatio - pct / 100.0) < 0.025);
        }
        marginMenu->addSeparator();
        QAction* onlySub = marginMenu->addAction("Operate only when subtitles exist", [parentWindow](bool checked) {
            SettingsManager::instance().setBool("Subtitles", "MarginOnlyWhenSubExists", checked);
            parentWindow->applyEffectiveSubBottomMargin();
        });
        onlySub->setCheckable(true);
        onlySub->setChecked(SettingsManager::instance().getBool("Subtitles", "MarginOnlyWhenSubExists", false));
    }
    auto* codepageMenu = subMenu->addMenu("Subtitle Character Encoding");
    {
        std::string curCp = SettingsManager::instance().getString("Subtitles", "Codepage", "auto");
        for (const auto& cp : std::vector<std::pair<const char*, const char*>>{
                 {"Auto Detect (auto)", "auto"}, {"UTF-8", "utf-8"}, {"Western European (cp1252)", "cp1252"},
                 {"Korean (cp949)", "cp949"}, {"Japanese (cp932)", "cp932"}, {"Simplified Chinese (gbk)", "gbk"},
                 {"Traditional Chinese (big5)", "big5"}, {"Cyrillic (cp1251)", "cp1251"}, {"Arabic (cp1256)", "cp1256"}}) {
            QAction* ca = codepageMenu->addAction(cp.first, [parentWindow, cp]() {
                SettingsManager::instance().setString("Subtitles", "Codepage", cp.second);
                parentWindow->engine()->setSubtitleCodepage(cp.second);
                parentWindow->engine()->reloadSubtitles();
                parentWindow->engine()->showOsdMessage(std::string("Subtitle Encoding: ") + cp.first);
            });
            ca->setCheckable(true);
            ca->setChecked(curCp == cp.second);
        }
    }
    auto* assMenu = subMenu->addMenu("ASS/SSA Style Handling");
    {
        std::string curAss = SettingsManager::instance().getString("Subtitles", "AssOverride", "no");
        for (const auto& am : std::vector<std::pair<const char*, const char*>>{
                 {"Preserve Script Styling (no)", "no"},
                 {"Override Position Only (yes)", "yes"},
                 {"Scale Font & Margins (scale)", "scale"},
                 {"Force Override All Styling (force)", "force"}}) {
            QAction* aa = assMenu->addAction(am.first, [parentWindow, am]() {
                SettingsManager::instance().setString("Subtitles", "AssOverride", am.second);
                parentWindow->engine()->setSubtitleAssOverride(am.second);
                parentWindow->engine()->showOsdMessage(std::string("ASS Override: ") + am.second);
            });
            aa->setCheckable(true);
            aa->setChecked(curAss == am.second);
        }
    }

    menu->addSeparator();

    // 6. Window & Tools
    menu->addAction(fmtAct(PlayerAction::TogglePlaylist, "Playlist Drawer"), [parentWindow]() {
        parentWindow->togglePlaylist();
    });
    menu->addAction(fmtAct(PlayerAction::ToggleControlBox, "Control Box..."), [parentWindow]() {
        parentWindow->openControlBox();
    });
    menu->addAction(fmtAct(PlayerAction::ToggleFullscreen, "Toggle Fullscreen"), [parentWindow]() {
        if (parentWindow->isFullScreen()) parentWindow->showNormal();
        else parentWindow->showFullScreen();
    });
    menu->addAction(fmtAct(PlayerAction::ToggleDesktopMode, "Desktop Wallpaper Mode"), [parentWindow]() {
        parentWindow->toggleDesktopMode();
    });
    {
        QAction* compactAct = menu->addAction(fmtAct(PlayerAction::CompactAudioMode, "Compact Audio Mini-Mode"), [parentWindow]() {
            parentWindow->toggleCompactAudioMode();
        });
        compactAct->setCheckable(true);
        compactAct->setChecked(parentWindow->isCompactAudioMode());
    }
    {
        auto* finMenu = menu->addMenu("When Playback Finished");
        int curFin = SettingsManager::instance().getInt("Playback", "FinishAction", 0);
        for (const auto& fp : std::vector<std::pair<QString, int>>{
                 {"Do Nothing", 0}, {"Close Playback", 1}, {"Exit JonakiPlayer", 2}}) {
            QAction* fa = finMenu->addAction(fp.first, [parentWindow, actVal = fp.second]() {
                parentWindow->setFinishAction(actVal);
            });
            fa->setCheckable(true);
            fa->setChecked(curFin == fp.second);
        }
        finMenu->addSeparator();
        finMenu->addAction(fmtAct(PlayerAction::PlaybackFinishedSettings, "Sleep Timer & Finish Settings..."), [parentWindow]() {
            parentWindow->openPlaybackFinishedDialog();
        });
    }
    menu->addAction(fmtAct(PlayerAction::BossKey, "Boss Key (Hide & Mute)"), [parentWindow]() {
        parentWindow->triggerBossKey();
    });
    menu->addAction("Minimize to System Tray", [parentWindow]() {
        parentWindow->minimizeToTray();
    });
    auto* opacityMenu = menu->addMenu("Window Opacity");
    const int curOp = SettingsManager::instance().getInt("Window", "Opacity", 100);
    for (int pct : {100, 90, 75, 50}) {
        QAction* oa = opacityMenu->addAction(QString("%1%").arg(pct), [parentWindow, pct]() {
            parentWindow->setWindowOpacityPercent(pct);
        });
        oa->setCheckable(true);
        oa->setChecked(curOp == pct);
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
        skinsMenu->addSeparator();
        QAction* touchAct = skinsMenu->addAction("Touchscreen Enlarged Toolbar", [parentWindow](bool checked) {
            parentWindow->setTouchMode(checked);
        });
        touchAct->setCheckable(true);
        touchAct->setChecked(parentWindow->isTouchMode());
    }
    {
        auto* onTopMenu = menu->addMenu("Always on Top");
        const int curMode = parentWindow->onTopMode();
        const QStringList modeNames = {
            "Never",
            "Always",
            "While Playing",
            "While Playing in Fullscreen"
        };
        for (int m = 0; m < modeNames.size(); ++m) {
            QAction* ma = onTopMenu->addAction(modeNames[m], [parentWindow, m]() {
                parentWindow->setOnTopMode(m);
            });
            ma->setCheckable(true);
            ma->setChecked(curMode == m);
        }
        onTopMenu->addSeparator();
        onTopMenu->addAction(fmtAct(PlayerAction::ToggleAlwaysOnTop, "Toggle Always on Top"), [parentWindow]() {
            parentWindow->toggleAlwaysOnTop();
        });
    }

    menu->addSeparator();

    // 6. Preferences & About
    {
        QAction* disHk = menu->addAction("Disable Default Hotkeys", [](bool checked) {
            SettingsManager::instance().setBool("Keyboard", "DisableDefaultHotkeys", checked);
        });
        disHk->setCheckable(true);
        disHk->setChecked(SettingsManager::instance().getBool("Keyboard", "DisableDefaultHotkeys", false));
    }
    menu->addAction(fmtAct(PlayerAction::OpenPreferences, "Preferences..."), [parentWindow]() {
        parentWindow->openPreferencesDialog();
    });
    menu->addAction(fmtAct(PlayerAction::ManageFilters, "Manage Active Filters..."), [parentWindow]() {
        parentWindow->openFilterManagerDialog();
    });
    menu->addAction(fmtAct(PlayerAction::OpenMediaInfo, "Playback / System Info..."), [parentWindow]() {
        parentWindow->openMediaInfoDialog();
    });
    menu->addAction(fmtAct(PlayerAction::ShowShortInfoOsd, "Show Short Playback Info OSD"), [parentWindow]() {
        parentWindow->triggerPlayerAction(PlayerAction::ShowShortInfoOsd);
    });
    menu->addAction(fmtAct(PlayerAction::ShowAbout, "About JonakiPlayer..."), [parentWindow]() {
        QMessageBox::about(parentWindow, "About JonakiPlayer",
                           QString("JonakiPlayer v%1\nClean-Room PotPlayer Reimplementation\nC++20, Qt 6, libmpv")
                               .arg(QString::fromUtf8(APP_VERSION.data())));
    });

    menu->addSeparator();
    menu->addAction(fmtAct(PlayerAction::ExitApplication, "Exit"), [parentWindow]() {
        parentWindow->requestExplicitExit();
    });

    return menu;
}

} // namespace Jonaki
