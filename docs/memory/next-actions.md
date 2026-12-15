# Next Actions Register

This file maintains the immediate, ordered implementation tasks for active sessions.

---

## Active Milestone: M10 — Packaging & Cross-Platform Release Engineering

### Completed Waves:
1. [x] **Wave 10.1 — Application Release Readiness (Cross-Platform Core) (Completed & Verified):**
   - Single-source versioning (`0.1.0`): CMake `project(VERSION)` driving `Version.h.in`, `jonaki.rc.in`, `setApplicationVersion`, and `--version` / `-v` CLI handler.
   - Centralized path resolution & portable mode (`AppPaths`): 3-tier routing (`portable.flag` -> `data/`, local INI -> appDir, or `AppDataLocation`), pure testable helpers, refactored `JonakiApplication`, `MainWindow`, and `ThemeManager`.
   - Eliminated hardcoded developer path `"F:/Projects/JonakiPlayer/resources/themes"` from `ThemeManager.cpp`; verified zero occurrences of `F:/Projects` in `src/`.
   - Windows Application Manifest (`jonaki.manifest`): Common Controls v6, `asInvoker`, Windows 10/11 compatibility (`{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}`), `PerMonitorV2` DPI awareness, `longPathAware`. Verified embedded in PE executable.
   - Cross-Platform Single-Instance IPC (`SingleInstanceGuard`): User-scoped `QLocalServer`/`QLocalSocket` argument forwarding, window activation/raising, stale socket recovery, and automated test/headless bypass.
   - Automated unit test target `ReleaseReadinessTest` (#23 in CTest) passing 12/12 test scenarios in 0.71s.
   - Full regression pass: 23/23 CTest targets passing 100% in 163.75s.

2. [x] **Wave 10.2 — Windows Portable Refinement & Installer Engineering (Completed & Verified):**
   - Third-party licensing & notices: authored root `LICENSE` (GPL-3.0) and `packaging/THIRD_PARTY_NOTICES.txt` documenting Qt 6, libmpv, FFmpeg/MSYS2 codecs, SQLite, zlib, OpenSSL, MinGW runtime exception, upstream MSYS2 source offer terms, and TDR-011 clean-room disclaimer.
   - Canonical staging architecture (`dist/stage-windows-x64/`): refactored `tools/package_windows_release.py` (`--mode [stage|portable|installer|all]`), dynamic CMake versioning, `windeployqt`, `qoffscreen.dll`, single `themes/` location, and 147 transitive runtime DLLs resolved via `objdump -p` from MSYS2 UCRT64.
   - True portable ZIP distribution: `dist/JonakiPlayer-0.1.0-windows-x64-portable.zip` (95.79 MB) containing standalone runtime and root `portable.flag` marker.
   - Inno Setup 6 installer: authored `packaging/windows/jonaki.iss` and compiled `dist/JonakiPlayer-0.1.0-windows-x64-setup.exe` (69.85 MB) via Inno Setup 6.7.3. 64-bit Windows 10+, per-user default `PrivilegesRequired=lowest`, opt-in file associations, desktop icon task, and data-preserving uninstaller.
   - Generated `dist/SHA256SUMS.txt` documenting cryptographic hashes.
   - Standalone verification suite (`tools/verify_standalone_package.py`): verified checksums, portable execution on sanitized PATH with zero `%APPDATA%` writes, silent installer lifecycle (`/VERYSILENT /CURRENTUSER`), in-place upgrade sentinel data preservation, and clean uninstallation.
   - Wave 10.2b Hotfix (Commit `cb3f954`): switched portable ZIP compression to standard Deflate (`-mm=Deflate -mx=9`) and verified extraction via native Windows PowerShell `Expand-Archive`.
   - Full regression pass: 23/23 CTest targets passing 100% in 166.18s.

3. [x] **Wave 10.3 — Linux Desktop Integration, CMake Install Rules, CPack DEB & AppImage Recipe (Completed & Statically Validated):**
   - Canonical desktop identity `org.jonakiplayer.JonakiPlayer`: wired `setDesktopFileName` in `JonakiApplication.cpp`.
   - Freedesktop Hicolor Icons: generated 7 standard multi-size PNG icons (`16x16` through `512x512`) from high-res source artwork.
   - Freedesktop `.desktop` launcher and AppStream 1.0 `.metainfo.xml` metadata synchronized with `${PROJECT_VERSION}`.
   - CMake `GNUInstallDirs`, Linux RPATH hygiene (`CMAKE_SKIP_BUILD_RPATH FALSE`, etc.), clean install rules with strict `TDR-011` clean-room asset exclusions.
   - CPack DEB configuration with `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON` without hardcoded library versions.
   - AppImage packaging recipe (`packaging/linux/build_appimage.sh`) and verification script (`packaging/linux/verify_linux_package.sh`) with pure LF line endings.
   - Verified 100% pass across static XML/desktop/icon assertions and all 23 CTest regression targets.

4. [x] **Wave 10.4 — Cross-Platform CI, Automated Release Pipeline & Remote CI Verification (Completed & CI Configured):**
   - Windows script CI runner hardening: dynamic MSYS2 discovery in `tools/package_windows_release.py` and temporary screenshot isolation in `tools/verify_standalone_package.py`.
   - Created `.github/workflows/windows-ci.yml`: MSYS2 UCRT64 setup, Ninja Release build, 23/23 CTest, packaging, and standalone verification.
   - Extended `.github/workflows/linux-ci.yml`: added `package-deb-debian12` in Debian 12 Bookworm container and `package-appimage-ubuntu2204` using `linuxdeploy`.
   - Created `.github/workflows/release.yml`: parallel multi-platform build, consolidated `SHA256SUMS.txt`, and draft GitHub Release publication.
   - Validated all 3 workflow YAMLs via `tools/validate_workflows.py`.
   - Re-verified Windows packaging & verification suite locally with zero tracked tree modifications.

5. [x] **Wave 10.5 — Release Documentation, Final Local Verification & M10 Closure (Completed & Verified):**
   - Standardized all repository URLs to canonical `https://github.com/jonakisoft/JonakiPlayer` across `CMakeLists.txt`, `org.jonakiplayer.JonakiPlayer.metainfo.xml.in`, `packaging/windows/jonaki.iss`, and `packaging/THIRD_PARTY_NOTICES.txt`.
   - Authored root `CHANGELOG.md` adhering to Keep-a-Changelog format documenting version `0.1.0` (2026-11-23) capabilities across M0–M10 and explicit Known Limitations.
   - Authored user guide `docs/user-guide/installation-and-usage.md` covering Windows installer, portable ZIP, SmartScreen verification, Linux installation (.deb & AppImage), CLI flags, and shortcuts.
   - Authored GitHub Release notes draft `docs/releases/v0.1.0-release-notes.md` covering all 4 release binaries, checksums, and clean-room disclosures.
   - Refreshed root `README.md` with v0.1.0 badges, installation links, 23/23 CTest pass status, and completed roadmap.
   - Clean rebuild with Ninja embedding Git commit SHA `7f186af` into `build/generated/core/Version.h`; verified `JonakiPlayer.exe --version`.
   - Executed full verification suite: 23/23 CTest targets passing (100%), `validate_linux_assets.py` (pass), `validate_workflows.py` (pass), `package_windows_release.py` (pass), `verify_standalone_package.py` (100% pass on isolated PATH), and `git fsck --full` (clean repository integrity).
   - Authored Milestone M10 completion report `docs/milestones/milestone-reports/milestone_M10_completion_report.md`.

---

## Post-M10 Parity Remediation & External Release Gates

1. [x] **PotPlayer Gap Audit & Phases A–D Remediation (v0.1.2 — Completed & Verified Locally):**
   - Documented full gap audit & improvement plan in `docs/feature-parity/potplayer-gap-audit-and-improvement-plan.md`.
   - Wired preference controls & state sync (Phase A), core playback/seekbar/subtitle/audio routing (Phase B), multi-tab playlist/editable hotkeys/CLI switches (Phase C), and GLSL shaders/transforms/capture/recording/.pbf bookmarks/Subtitle Browser/tray & opacity modes (Phase D).
   - Verified `23/23` CTest targets passing (100%), `validate_linux_assets.py` (pass), and `validate_workflows.py` (pass).
2. [x] **Round-2 PotPlayer Gap Audit & Closure Waves 1–4 (v0.1.3 — Completed & Verified Locally):**
   - Documented empirical audit & closure plan in `docs/feature-parity/potplayer-gap-audit-round2.md`.
   - Executed Waves 1–4: closed unwired preferences/defaults & Control Box sync, unified `ActionManager` dispatch + keypad/cleared-hotkey handling + Custom Window Size (`0`) / Close (`F4`) / Reopen (`Ctrl+Y`), implemented Custom EQ presets + Audio Effects (`af`) + 10-band Control Box EQ, stackable GLSL shaders (12 total) + `FilterManagerDialog` (`Ctrl+F`), capture format/Save As/4x4 Thumbnail Sheet (`Alt+N`), Playback Queue (`Alt+Q`) + Playlist sorting/actions, embedded Subtitle Browser + `.sub`/`.smi` + `.srt` export + `Copy Current Subtitle` (`Ctrl+Shift+C`), Finish/Sleep Timer (`Ctrl+Alt+A`), audio-only cover art + Compact Audio Mode (`Alt+M`), and `src/platform/` (`PlatformScreensaver` & `PlatformWindowHelper`).
   - Verified `23/23` CTest targets passing (100% in 93.23s), `validate_linux_assets.py` (pass), and `validate_workflows.py` (pass).
3. [x] **Round-3 PotPlayer Gap Audit & Closure Waves 1–5 (`docs/feature-parity/potplayer-gap-audit-round3.md` — Completed & Verified Locally):**
   - Executed Waves 1–5 covering resume flush, numeric hotkey INI round-trip, `/seek=`/`/sub=`/`/aud=` queuing, Opacity & 4-mode Always-on-Top, decoder priority wiring, contact-sheet batch extraction, extended subtitle/video/audio controls, `.dsf` theme integration, `.pbf` seekbar markers, and `src/platform/` isolation (`PlatformSystemInfo`, `MprisController`).
4. [x] **Round-4 PotPlayer Gap Audit & Closure Waves 1–5 (`docs/feature-parity/potplayer-gap-audit-round4.md` — Completed & Verified Locally):**
   - Executed Waves 1–5: aspect normalization, `m_recording` lifecycle reset, `PlaylistController` model-mutation index/queue sync, `SettingsManager` UTF-8 I/O + `[General]` defaults + `SettingsTransaction` unification + `Import Settings...`, Audio Visualization modes, Auto-Skip Intro/Outro & Chapters (`Shift+'`, `'`), Sequential Capture config + Audio-Only Recording (`Shift+G`), `MultipleInstances` + TrayBehavior + `Seekbar/*` toggles + `OSD/HideDelayMs` + Wheel actions + Win32 `RegisterHotKey`, `OpenUrlDialog` HTTP headers + `ftp/ftps/dav/davs/udp/rtp/smb`, drag-drop/`Ctrl+V`, `.pls`/`.asx`/`.wpl` + multi-file Open, `PlaylistDrawer` Trash/Rename/Copy/Paste/New-Instance, complete `ControlBoxDialog` tabs, `MediaInfoDialog` HDR/filters/1s refresh/export, `SubtitleBrowserDialog` Save/`Save as Video Name`, `Alt+Shift+L` secondary sub cycle, `snapWindowToScale()` DAR fix, `Shift+Tab` Short OSD, and Window Center/Grow/Shrink.
   - Verified `23/23` CTest targets passing (100% in 92.76s), `validate_linux_assets.py` (pass), and `validate_workflows.py` (pass).
5. [x] **Round-5 PotPlayer Gap Audit & Closure Waves 1–5 (`docs/feature-parity/potplayer-gap-audit-round5.md` — Completed & Verified Locally):**
   - Executed Waves 1–5: fixed audio-only `vid="auto"` reset & `isAudioOnlyRecording()`, unconditional `closeEvent()` INI save + `Playback/FinishAction`, `ControlBoxDialog` Extend/Crop & 3D strings + `syncControlBox()` wiring, taskbar minimize tray handling, `Logo/ShowOnLoad` hook, HTTP header reset between streams, windowed `Esc` ActionManager pass-through, Audio Effects/PreAmp/Channel hotkeys, Deinterlace algorithm (`Yadif`/`Bwdif`/`Bob 2x`) + Output ColorSpace + Scaler + `VideoEffects` (`Ctrl+B/R/H/N/L`), 5 new GLSL shaders (`17` total), `SubtitleBrowserDialog` embedded track switcher + `.lrc`/`.rt` + cue jumps (`Home`/`End`/`Ctrl+Home`) + H-align + `SecondaryPos`, Chapter `Ctrl+PgUp/PgDn` + Middle/30s-end jumps + Speed presets/step, `.cue`/`.xspf` playlists, `Album / Favorites`, `BossKey`, dynamic Tray tooltip & menu, CLI `/cap` + `"url\title"`, seekbar chapter-title hover tooltip, custom sub color picker, and custom idle logo image.
   - Verified `23/23` CTest targets passing (100% in 93.11s), `validate_linux_assets.py` (pass), and `validate_workflows.py` (pass).
6. [x] **Round-6 PotPlayer Gap Audit & Closure Waves 1–5 (`docs/feature-parity/potplayer-gap-audit-round6.md` — Completed & Verified Locally):**
   - Executed Waves 1–5: fixed Linux `/` CLI paths, `/current` bypass of `MultipleInstances`, per-item `"url\title"`, playback-ready `/cap`, `UrlValidator` scheme-less relative paths, `loadCue` optional type token & track boundaries, `loadXspf` `%20` decode, deterministic folder sort, `OpenFolder` first-item start, `Favorites` INI save & `Edit Favorites...`, `SettingsManager`/`SettingsTransaction` `resetToDefaults()` completeness & `KeepAudioSync`/`KeepSubSync` save-on-exit, `Native MKV Demuxer` & `S/PDIF` conflict resolution, `:deint=1` auto deinterlacing, `ControlBoxDialog` sync, `TrayBehavior == 2` explicit Exit, `BossKey` fullscreen/max/ControlBox restore, `MediaInfoDialog` hide gating & scroll preservation, `SubtitleBrowserDialog` save/encoding/`.rt`/embedded-index fixes, `PlaylistDrawer` Auto-Hide, `AudioSkin.xml` dual-skin Compact Audio Mode, `Audio/NormMethod` + `AudioStretchToggle` (`Shift+K`), `ExtendCropDialog` (`Ctrl+Shift+Q`) + 11 presets, Pre/Post-Resize Shader Stacking (`Shift+P`/`Ctrl+Alt+P`) + 4 new upscaling/LCD shaders (`21` total), `360° VR` equirectangular pan/zoom, `ChapterBookmarkDialog` (`H`), `SceneBrowserDialog` (`Shift+Z`/`Alt+Z`), finite A-B repeat + `[Repeat]` preservation + `AbRepeatListDialog` (`Shift+\`), `FileNavigatorDialog` (`F12`), dynamic `ContextMenuBuilder` hotkeys/checkmarks, P2 window/keyframe hotkeys, `Subtitles/SecondaryPos` spinbox, and `astats` audio RMS visualizer feed.
   - Verified `23/23` CTest targets passing (100% in 89.08s), `validate_linux_assets.py` (pass), `validate_workflows.py` (pass), and platform macro isolation across `src/`.
7. [x] **Round-7 PotPlayer Gap Audit & Closure Waves 1–5 (`docs/feature-parity/potplayer-gap-audit-round7.md` — Completed & Verified Locally):**
   - Executed Waves 1–5: reassigned `VideoFxDeblock` (`Ctrl+Shift+D`) + `ActionManager::findHotkeyConflicts()`, fixed `AudioPreferencesPage` deferred `OutputDevice` preservation & `Startup/DefaultVolume` (`0..200%`), guarded `PlaylistDrawer::leaveEvent` + added `Ctrl+S` filter focus/`Ctrl+Z` undo/`✓` played badge, implemented `PREKERNEL`/`OUTPUT` stage-rewritten GLSL shader stacking while preserving `PreResizeShaders`, fixed finite A-B loop reset/reactivation + `AbRepeatListDialog` `delayMs` pause & sequential `[Repeat]` section advance, persisted `ExtendCropDialog` (`(Ctrl+Shift+Q)`) + Cancel/Revert + `ControlBoxDialog` `"Custom"` signal, fixed `FileNavigatorDialog` `autoDefault`/Backspace, unified `Audio/PitchCorrection`, isolated CUE `ResumeStore` & remaining last-track duration + stale `time-pos` guard, added `DeleteCurrentMedia` retry + `.pbf` cleanup, fixed `FullscreenKeepRatio`/`Stretch`/`NextMonitor`, synced active embedded subtitle index & delay across cue jumps/`SceneBrowserDialog` (120 items), added editable `ChapterBookmarkDialog` timestamps + URL bookmarks, parsed `AudioSkin` `WidthLimit`/`HeightLimit` + `TouchTop/TouchBottom` (`hasTouchSkin`), preserved compact audio tint on `themeChanged`, aligned `TrayBehavior == 3` minimize, wired `SubtitleSave` (`Alt+S`)/`SubtitleSaveAsVideoName` (`Ctrl+Shift+S`)/`SubtitleConvertFps`, `Capture/FilenameTemplate`, Preferences hotkey search/conflict banner, `Skin/TouchMode`, `Playback/RestoreLastPlaylist`, `Recent Folders` + `CopyMediaPath`, `Logo/RandomOnLoad` + `Logo/CustomBgColor`, `Ctrl/Alt+Drag` canvas gestures, and sibling-window magnetic snapping.
   - Verified `23/23` CTest targets passing (100% in 86.41s), `validate_linux_assets.py` (pass), `validate_workflows.py` (pass), and platform macro isolation across `src/`.
8. **Push Parity Remediation Commit(s) & Inspect Remote CI Workflow Runs:**
   Push `origin/main` and verify green builds on GitHub Actions (`windows-ci.yml`, `linux-ci.yml`).
8. **Complete Environment-Gated Phase E Validation:**
   Run native Linux Wayland/X11 desktop verification and 2-hour continuous soak test (`tools/run_soak_test.py`).
9. **Publish GitHub Release:**
   Review draft release and publish.

---

## Completed Milestones: M9 — Stability, Performance & Hardening

### Completed Waves:
1. [x] **Wave 9.1 — Thread Safety, Asynchronous Teardown & Callback Synchronization (Completed & Verified):**
   - Asynchronous libmpv teardown via `mpv_command_async("stop", CMD_REPLY_SHUTDOWN_STOP)` with reply tracking.
   - Callback lifetime execution gate (`RenderUpdateGate`) with atomic in-flight tracking, explicit deregistration, and drainage barrier.
   - Purged pending posted Qt update events using `QCoreApplication::removePostedEvents()`.
   - Cooperative timed worker-join protocol with condition variable wait, diagnostic collection on 500ms, and fail-fast termination on 3000ms.
   - Enforced `m_renderAllowed` guard in `VideoOpenGLWidget`.
   - Guaranteed `mpv_render_context` freed strictly before `mpv_terminate_destroy(m_mpv)`.
   - Frame capture abortion via `mpv_abort_async_command`.
   - Sanitizer configurations in `CMakeLists.txt` (`ENABLE_UBSAN`, `ENABLE_ASAN`, `ENABLE_TSAN`, `ENABLE_WIN32_HEAP_CHECK`).
   - Authored `TeardownLifecycleTest` (`tests/unit/test_teardown_lifecycle.cpp`) covering all 10 mandated scenarios (10/10 passed 100%).
   - Verified 19/19 CTest targets passing cleanly (100%). Commit `275a8d9`.

2. [x] **Wave 9.2 — Malformed Media Resilience & Hardware Decoder Fallback (Completed & Verified):**
   - Developed `tools/generate_fuzzed_media.py` producing clean-room synthetic test assets (zero-byte, one-byte, all-zeros, truncated MP4/MKV/AVI, damaged `ftyp`/`moov`/`EBML`/`RIFF` headers, corrupted H.264/HEVC bitstreams, unsupported FourCC, and malformed subtitles).
   - Extended `enum class PlaybackError` with `UnsupportedFormat`, `CorruptedMedia`, and `PrematureEof`.
   - Enhanced `MpvPlaybackEngine.cpp` with context-aware termination evaluator handling `MPV_END_FILE_REASON_REDIRECT (5)`, exact error code mapping (`-10`, `-13`, `-14`, `-15`, `-16`, `-17`, `-18`), local vs network URI classification, and premature EOF detection (`(duration - time-pos) > 1.0s`).
   - Verified hardware decoder fallback cases: explicit software decode (`hwdec=no`), hardware init (`hwdec=auto`), unsupported backend (`hwdec=vaapi` on Windows falls back cleanly to software `hwdec-current == "no"`), unsupported profile takeover (HEVC on Haswell HD 4400 falls back cleanly to software), and corrupted bitstream handling.
   - Authored `CorruptedMediaTest` (`tests/unit/test_corrupted_media.cpp`) with 23 test functions; verified immediate recovery to playing valid media after every failure scenario.
   - Verified all 20/20 CTest targets passing cleanly (100%). Commit `f0b8a7e`.

3. [x] **Wave 9.3 — Long-Duration Playback, Empirical Performance Baselines & A/V Synchronization (Completed & Verified):**
   - Implemented `struct PlaybackTelemetry` and `getTelemetry()` in `IPlaybackEngine`, `MpvPlaybackEngine`, and `MockPlaybackEngine`.
   - Implemented CLI telemetry flags in `JonakiApplication` (`--telemetry-file`, `--telemetry-interval-ms`, `--exit-after`, `--loop`, `--hwdec`, `--start-muted`) with Win32 `GetProcessMemoryInfo` (Working Set & Commit) and `GetProcessTimes` (CPU percentage).
   - Generated clean-room synthetic benchmark media assets in `tests/test_data/benchmarks/` via `tools/generate_benchmark_media.py`.
   - Developed statistical engine `tools/benchmark_stats.py` implementing Tier 1 discrete trial statistics ($N=5$; Median, Min, Max, Range; $p_{95}/p_{99}$ omitted for small $N$), Tier 2 continuous distributions ($N \gg 1000$; Mean, StdDev, Median, $p_{95}$, $p_{99}$, Peak), warm-up masking (5s), transient suppression (3s after seek/loop), and linear regression slope ($d(\text{RAM})/dt$ in MB/hr).
   - Created focused CTest target `TelemetryBenchmarkTest` (`tests/unit/test_telemetry_benchmark.cpp`, Target #21) passing 100% in 1.74s without inflating ordinary test runtimes.
   - Executed benchmark harness `tools/run_performance_benchmark.py` on Machine A (Intel Core i5-4200U / HD 4400) measuring Idle, 1080p H.264 (hardware `d3d11va`), 1080p HEVC (software `no`), and 4K HEVC software stress test (`no`). Gated Machine B as "Not Tested — Pending qualifying machine". Generated `docs/benchmarks/benchmark_report_machine_a.md` and calibrated engineering acceptance targets.
   - Authored decoupled soak test tool `tools/run_soak_test.py` with incremental logging, freeze detection, and graceful signal handling; verified via short test run.
   - Verified full 21/21 CTest targets passing 100% in 119.57s.

---

4. [x] **Wave 9.4 — Linux Build Validation & Cross-Platform CI (Completed & Verified):**
   - Authored automated GitHub Actions Linux CI workflow [`.github/workflows/linux-ci.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/linux-ci.yml) covering Ubuntu 22.04 LTS and 24.04 LTS across GCC and Clang.
   - Configured separate, isolated matrix jobs for UBSan (`-fsanitize=undefined`), ASan/LSan (`-fsanitize=address`), and TSan (`-fsanitize=thread`).
   - Authored zero-tolerance sanitizer suppression files in [`tests/sanitizers/`](file:///F:/Projects/JonakiPlayer/tests/sanitizers/) (`lsan.supp`, `tsan.supp`, `ubsan.supp`).
   - Lowered Qt 6 CMake minimum requirement to `find_package(Qt6 6.2 REQUIRED)` for immediate Ubuntu 22.04 LTS compatibility.
   - Unified standard threading (`find_package(Threads REQUIRED)`) and platform linking (`Threads::Threads GL` on Linux).
   - Implemented native Wayland window dragging in `TitleBarWidget::mousePressEvent` via `window()->windowHandle()->startSystemMove()`.
   - Added standard Linux installation paths (`/usr/share/jonaki/themes`) to `ThemeManager`.
   - Verified 21/21 CTest targets passing 100% on Windows reference test bench (172.04s).
   - Documented Level 2 native desktop capability gating in [`docs/linux/linux_platform_validation_report.md`](file:///F:/Projects/JonakiPlayer/docs/linux/linux_platform_validation_report.md); carried forward standard 2-hour soak test and Machine B 4K HEVC hardware decode.

---

5. [x] **Wave 9.5 — Subsystem Edge-Case Hardening & Final Stability Verification (Completed & Verified):**
   - Implemented batch insertion (`addItems`) and batch removal (`removeRows`) in `PlaylistModel` and batch operations in `PlaylistController`.
   - 10,000 synthetic items loaded in **5 ms** (target: < 1500 ms) with only **1.97 MB** memory footprint (budget: < 30 MB).
   - Verified $O(1)$ random access, zero-latency reordering, and bulk removal of 500 items.
   - Dispatched 50 rapid subtitle track/delay/visibility mutations in 218 ms without race conditions, leaks, or deadlocks.
   - Executed 30 live theme switches across `default_dark`, `classic_navy`, `clean_light`, and invalid fallback in 302 ms; verified 100% preservation of active playback (`Playing`), volume (85), speed (1.25), and model invariants.
   - Dispatched 50 rapid seek requests in 140 ms; verified final target stabilization without deadlocks or stalls.
   - Authored and verified unit test target `SubsystemHardeningTest` (Target #22) in CTest.
   - Verified 100% pass rate across entire 22/22 CTest regression suite (174.99s).
   - Published Milestone M9 completion report [`docs/milestones/milestone-reports/milestone_M9_completion_report.md`](file:///F:/Projects/JonakiPlayer/docs/milestones/milestone-reports/milestone_M9_completion_report.md).

---

## Milestone Status

**Milestone M9 is COMPLETED & CLOSED.**
Awaiting user review and authorization before proceeding to Milestone M10.
Do NOT begin Milestone M10 until authorized.
   - Extreme window resizing thrash (300x160 to 4K and fullscreen).
   - Final milestone regression audit and compilation of Milestone M9 Completion Report.

### Planning & Reconnaissance (Completed)
1. [x] **M7 Independent Audit Correction & Defect Remediation:**
   - Re-examined source code, tests, and runtime evidence across 7 areas.
   - Identified, remediated, and empirically verified all Priority 0 and Priority 1 findings.
   - Remediated FrameCapture detached threads using `mpv_command_async`, active operation registry, condition variable, and RAII cleanup guard.
   - Reset native mpv `ab-loop-a/b` properties on media load/stop/shutdown; verified actual B to A playback wrapping on real media.
   - Wired Process Subtitles checkbox to `SubtitleManager` and engine visibility.
   - Documented and implemented Store Only Entered URLs behavior for manual vs playlist/drag-and-drop.
   - Expanded URL query parameter redaction to handle AWS, Akamai, CloudFront, GCS, and Azure SAS keys with case-insensitive and percent-encoded handling.
   - Implemented local deterministic HTTPS test fixture (`scripts/test_https_server.py`) and verified strict certificate validation (trusted passes, untrusted rejected).
   - Published `docs/milestones/milestone-reports/milestone_M7_remediation_report.md` and updated `milestone_M7_completion_report.md` and `milestone_M7_audit_correction_report.md`.
   - Verified 13/13 CTest targets passing cleanly (100%).
2. [x] **Reference Skin Reverse-Engineering Validation (Part B):**
   - Conducted controlled tests on PotPlayer skins (`Default.dsf`, `WindowFrame.dsf`).
   - Discovered and verified 4-frame button stride, `ColorX`/`ColorY` palette sampling, `Alignment='5'` Win32 centering, `VisParentMinWidth`/`VisMinLeft` responsive hiding, `ImageReplace` scoping, and composite scrollbars.
   - Generated machine-readable inventory `docs/reverse-engineering/skin_directive_inventory.json` (1,714 records across 21 files) and summary `docs/reverse-engineering/skin_directive_inventory.md`.
   - Updated `docs/reverse-engineering/skin-compatibility-audit.md`.
3. [x] **Common Theme Intermediate Representation Architecture (Part C & D):**
   - Designed platform-neutral `SkinThemeModel` IR unifying PotPlayer DSF/XML and Native JSON.
   - Enforced single Qt `SkinRenderer` pipeline.
   - Established security specifications: Zip Slip protection, Zip Bomb limits, XXE-safe XML parsing, and malformed theme default fallback.
   - Audited reference assets; enforced strict exclusion from distribution packaging.
   - Published `docs/architecture/m8_skin_and_theme_architecture.md`.
4. [x] **Visual Regression Architecture & Plan Refinement (Part E & F):**
   - Distinguishes logical Qt bounds from physical screenshot pixels across 100%, 125%, 150% DPI.
   - Defined multi-resolution geometry assertions and tolerant component-level SSIM visual comparison.
   - Published `docs/milestones/milestone-reports/milestone_M8_implementation_plan.md` across Waves 8.1–8.4 with empirical acceptance criteria.

---

### Implementation Waves

1. [x] **Wave 8.1 — Parser Expansion & Palette Sampling (Completed & Verified):**
   - Secure DSF archive extractor (`DsfArchiveExtractor`) with Zip Slip and bomb guards (50MB/20MB/150 files/100:1 ratio, duplicate detection, atomic promotion).
   - Restrictive XML parser expansion (`SkinParser`) for `<ImageReplace>`, `<Image>`, `<SubImage>`, `<PlayPauseWidget>`, `AltCmdID`.
   - Content alignment mapping (`Alignment='5'` -> `Qt::AlignCenter`).
   - Dynamic palette sampler (`PaletteSampler`) with 64-bit coordinate caching and state offsets.
   - Responsive visibility rule evaluator (`VisParentMinWidth`, `VisMinLeft` in `isVisibleAt()`).
   - Unified compilation and command indexing in `PotPlayerSkinCompiler`.
   - Comprehensive test coverage in `SkinDirectiveTest` (19/19 passed) and full CTest suite (14/14 passed).

2. [x] **Wave 8.2 — Skin Rendering & Multi-State Frame Blitting (Completed & Verified):**
   - Pre-implementation audit and hardening of `DsfArchiveExtractor` (encrypted archive, ZIP64, reserved DOS device name rejection, atomic rollback).
   - Minimum viable `SkinThemeModel` IR data structures decoupling rendering from parser XML nodes.
   - Reusable `NinePatchRenderer` supporting 1-patch, 3-patch (H/V), 9-patch, tiled center, alpha preservation, and small destination proportional scaling.
   - 4-frame button state stride extraction (`[Normal, Hover, Pressed, Disabled]`) with graceful fallback.
   - Custom composite `ScrollBar` rendering (`ScrollBar.bmp` components).
   - Animated `PlayPauseOverlayWidget` (150ms in, 350ms hold, 250ms out) with smooth retriggering and shutdown safety.
   - Modernized `SkinRenderer` with independent offscreen preview harness.
   - Comprehensive test coverage in `SkinRenderingTest` (18/18 passed), full CTest regression suite (15/15 passed), and visual evidence captured.

3. [x] **Wave 8.3 — Native JSON Theme Engine & Theme Manager (Completed & Verified):**
   - Format-agnostic `SkinThemeModel` with semantic `ThemePalette` and schema versioning.
   - High-security `NativeThemeLoader` and `ThemeManifest` with strict v1.0 validation, Zip Slip & path traversal defense (`isSafeAssetPath`), memory (64MB) and dimension (4096px) limits.
   - Transactional `ThemeManager` with 7-step switching protocol, verified atomic rollback on error, multi-path discovery, and settings persistence to `General/Theme`.
   - Three complete production themes authored: `default_dark`, `classic_navy`, `clean_light` (with `theme.json`, `atlas.png`, `preview.png`).
   - Live UI integration across `MainWindow`, `TitleBarWidget`, `BottomControlBar`, and `PlaylistDrawer`.
   - Upgraded `PreferencesDialog` "Skin & Visual Theme" subpage with live preview thumbnail, metadata display, and transactional apply/reset.
   - Automated testing in `ThemeManagerTest` (14/14 passed) and full 16-target CTest suite passed 100% in 55.95s.
   - Visual evidence generated across resolutions (723x399, 1024x576, 1366x768) and DPIs (125%, 150%).

4. [x] **Wave 8.4 — Unified Skin & Theme Management, Full App Integration & Release Validation (Completed & Verified):**
   - Completed build and linking of `JonakiPlayer` and `AppVisualRegressionTest`.
   - Unified Skin & Theme Management interface integrated into `Preferences -> General -> Skin & Theme` (Dialog 376 layout): theme combobox, active indicator, dynamic 240x135 thumbnail preview, metadata labels, error banners, and action buttons (`Apply Theme Now`, `Restore Default Dark`, `Rescan Themes`, `Import Theme / Skin...`).
   - Full application theming across `MainWindow` (title bar, bottom control bar, seekbar, volume, playlist drawer, video container), `PreferencesDialog` (tree, groupboxes, buttons), `OpenUrlDialog`, `ContextMenuBuilder` (dynamic theme colors), and OSD synchronization via `MpvPlaybackEngine::setOsdColors`.
   - Global application palette propagation via `ThemeManager::applyApplicationPalette` (`qApp->setPalette(pal)`).
   - Security hardening: Symlink and directory junction rejection in `NativeThemeLoader::isSafeAssetPath`; SVG vector sanitization in `NativeThemeLoader::validateSvgSecurity` (XXE, scripts, event handlers, external URLs).
   - Dual-pipeline convergence verified: Native JSON themes and PotPlayer `.dsf`/XML skins both compile cleanly into unified `SkinThemeModel`.
   - Runtime theme switching during playback verified with 100% invariant preservation (position, speed, playlist, subtitle sync, A-B repeat loop points, active hardware decoder).
   - Visual regression testing in `AppVisualRegressionTest`: 9/9 passed (100%), capturing real application screenshots across all 3 themes (`default_dark`, `classic_navy`, `clean_light`) at 723x399, 1024x576, 1366x768, playlist drawer open, Preferences pages, Open URL dialog, and context menus.
   - Standalone Windows release package built in `dist/JonakiPlayer-Release-Windows/`: 182 files, 257.86 MB, complete DLL runtime dependencies, 0 proprietary PotPlayer assets.
   - Standalone execution verified in `tools/verify_standalone_package.py` with sanitized PATH containing 0 MSYS2/GCC dependencies. Real application screenshot generated at `docs/reverse-engineering/evidence/app_standalone_packaged_run.png`.
   - Full test suite verified: all 17 registered CTest targets passing 100% in 58.21s.

5. [x] **Wave 8.5 — Live Skin Sprite Rendering & Integration Remediation (Completed & Verified):**
   - Refreshed root `README.md` (commit `652421e`) with accurate post-M8 architecture, capabilities, build/test steps, and status.
   - Designed and implemented `SkinButton` (`src/ui/SkinButton.h/.cpp`) delivering 4-state multi-sprite blitting (`Normal`, `Hover`, `Pressed`, `Disabled`, and checked states) with seamless fallback to styled CSS text glyphs.
   - Integrated `SkinButton` across `TitleBarWidget` (`CMD_MINIMIZE`, `CMD_MAXIMIZE`, `CMD_CLOSE`, `CMD_PIN`, `CMD_MAIN_MENU`) and `BottomControlBar` (`CMD_PLAY`, `CMD_PAUSE`, `CMD_STOP`, `CMD_PREV`, `CMD_NEXT`, `CMD_OPEN`, `CMD_PLAYLIST`, `CMD_CONTROL_BOX`, `CMD_MUTE`).
   - Fixed `NativeThemeLoader` control type assignment (`ControlType::Button`) and `SkinRenderer` state frame fallback.
   - Added `SkinButtonTest` (`tests/unit/test_skin_button.cpp`) and added `testLiveControlBarSpriteFidelity` to `AppVisualRegressionTest`.
   - Verified 18/18 CTest targets passing 100% in 78.57s.
   - Verified standalone release package on isolated PATH with screenshot generation (`tools/verify_standalone_package.py`).

---

## Active Milestone: Post-M8 Closure & M9 Planning Lock (Completed)

- [x] **Post-M8 Independent Acceptance Audit:** Completed across Skin Compatibility, Theme Architecture, Security/Packaging, Git Integrity, and Test Quality.
- [x] **M8 Defect Register:**
  - DEF-M8-01: Remediated in Wave 8.5 (live sprite blitting integrated via `SkinButton`).
  - DEF-M8-02: Remediated during Audit (git commit object `569c40b` restored non-destructively via direct fetch from `origin`; `git fsck --full` verified 100% clean).
  - DEF-M8-03: Distribution packaging verified standalone with isolated PATH; NSIS/MSI installer scheduled for M10.
- [x] **M8 Acceptance Classification Reassessment:** Formally reassessed against original M8 scope and roadmap. Reconciled that arbitrary skin directive approximations (`SK-04` Partial Parity), Linux CI (M9), soak/leak profiling (M9), and installer (M10) do not block M8.
- [x] **Final M8 Status:** Formally **Accepted with Documented Limitations**.
- [x] **Milestone M9 Planning Package & Specification Audit:** Detailed planning package prepared and audited (`milestone_M9_implementation_plan.md`) covering Waves 9.1–9.5. Refined specifications include verified bundled `mpv_error` constants (`-10` to `-18`), multi-factor context-aware EOF classification, documented `framedrop` telemetry properties (`frame-drop-count`, `decoder-frame-drop-count`, `vo-delayed-frame-count`, `mistimed-frame-count`), execution-gated callback lifetime protocol eliminating nested `processEvents`, asynchronous command signature and submission handling for `mpv_command_async()`, condition-variable timed worker-join protocol with fail-fast failure classification, updated OS matrix (Win 11 25H2/26H2, Fedora 43/44+), and strict acceptance criteria separating invariants from provisional performance targets.

---

## Active Milestone: M9 — Stability, Performance & Hardening

### Wave 9.1: Thread Safety, Asynchronous Teardown & Callback Synchronization (Completed & Verified)
- [x] Asynchronous `mpv_command_async("stop", CMD_REPLY_SHUTDOWN_STOP)` with submission error handling and command-reply tracking.
- [x] Execution-gated callback lifetime management (`RenderUpdateGate`) with in-flight drain and `removePostedEvents` queue hygiene.
- [x] Cooperative condition-variable timed worker-join protocol with 500ms diagnostic timeout and 3000ms fail-fast abort path.
- [x] Enforced OpenGL render-context teardown ordering (`mpv_render_context_free` strictly preceding `mpv_terminate_destroy`).
- [x] Integrated async frame capture cancellation and abortion via `mpv_abort_async_command`.
- [x] Configured separate sanitizer options (`ENABLE_UBSAN`, `ENABLE_ASAN`, `ENABLE_TSAN`, `ENABLE_WIN32_HEAP_CHECK`) in `CMakeLists.txt`.
- [x] Implemented `TeardownLifecycleTest` (`tests/unit/test_teardown_lifecycle.cpp`) covering all 10 required teardown and thread safety scenarios (10/10 passed).
- [x] Full regression test pass across all 19 CTest targets (100% passed in 82.15s).

---

## Active Round-8 Closure Summary (2026-12-15)

- [x] **Wave 1 (`BUG-01` – `BUG-05`):** Fixed `SettingsManager` schema preservation + `SettingsTransaction` bool/string/dirty consistency, `MpvPlaybackEngine` N-pass A-B loop accuracy + `loadMedia()` track/loop reset, `FrameCaptureHelper` `StoreInMediaFolder` + `s_lastSavedMutex`, `SubtitleBrowserDialog` delay baking / embedded track order / UTF-8 BOM & UTF-16BE decoding, and `VideoOpenGLWidget` `Alt+Drag` 0..100 margin clamping.
- [x] **Wave 2 (`BUG-06` – `BUG-08`):** Fixed `BottomControlBar` `m_thumbPopup` cleanup & `setTouchMode()` sprite/model preservation, `MainWindow` folder open / sibling extension filter / external sub reset / `AutoHide` chrome width math / DesktopMode AoT restore / ControlBox 4.0x speed sync, and `PlaylistController`/`PlaylistDrawer` identity-based queue tracking, manual `RepeatOne` Next, CUE Track 1 resume guard, and `.dpl` `playName` persistence.
- [x] **Wave 3 (`GAP-R8-01` – `GAP-R8-06`):** Added internal drag-and-drop playlist reorder (`PlaylistModel` MIME + `QListView::InternalMove`), 3-way `When Files Opened`, Startup `PlayLastPlayed` & `RestoreWindowState`, CLI `/simple` & writable `config=<name>` profile override & `/autoplay` playlist fallback, Capture `StoreInMediaFolder`/`IncludeSubtitles` toggles, `CopyMediaName` & `CopyMediaPathAndName`, `DisableDefaultHotkeys`, Skin `TouchMode` pref checkbox, `9` Recall Custom Window Size, and refined keyframe step.
- [x] **Wave 4 (`GAP-R8-07` – `GAP-R8-11`):** Added `Add Subtitle...`, `Align Center`, `H/V Spacing` (`Alt+Num+4/6/2/8`), numeric ms Sync dialog, `Save Subtitle As...` (`Ctrl+Alt+S`), conditional bottom margin (`MarginOnlyWhenSubExists`) & `Use Fade Effect`, Audio Stereo Balance (`L<->R` pan), 3D `Swap L/R` + filename auto-detect, `AutoRotate` `180/270`, fine 0.1s A-B shift + `Alt+\` Marked Section, and 4 clean-room GLSL shaders (`wave`, `sphere`, `letterbox`, `mask_box`) + Video FX (`Gradual Denoise`, `Deband`, `Motion Blur`).
- [x] **Wave 5 (Verification):** Added regression tests in `SettingsTest`, `PlaylistTest`, `ABRepeatTest`, `AudioVideoFilterTest`, and `AppVisualRegressionTest`; rebuilt cleanly and verified `23/23` CTest passing (100% in `93.25s`), Linux asset/workflow validators passing, and Win32 headers isolated to `src/platform/` & `src/application/main.cpp:8`.

---

## Next Wave: Wave 9.2 — Corrupted, Fuzzed & Malformed Media Resilience

*Awaiting explicit user authorization before starting Wave 9.2.*
