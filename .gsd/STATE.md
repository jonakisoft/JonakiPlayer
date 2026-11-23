---
updated: 2026-11-23T09:15:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering (IN PROGRESS)
**Phase:** Phase 10 - Packaging & Cross-Platform Release
**Wave:** Wave 10.1 — Application Release Readiness (COMPLETED)
**Status:** wave-completed (Wave 10.1 fully completed & verified; 23/23 CTest targets passing 100%; zero regressions; awaiting user authorization for Wave 10.2)
**Plan:** Milestone M10 Implementation Plan

## Last Action

- Completed and verified **Wave 10.1: Application Release Readiness (Cross-Platform Core)**:
  1. **Single-Source Versioning (`0.1.0`):**
     - CMake `project(JonakiPlayer VERSION 0.1.0 ...)` established as sole version source of truth.
     - Automated Git commit short-SHA detection via `git rev-parse --short HEAD` with graceful fallback to `"unknown"`.
     - Created `src/core/Version.h.in` configured to `build/generated/core/Version.h` with major/minor/patch and git commit string views.
     - Updated `src/core/Constants.h` to derive `APP_VERSION` directly from generated `Version.h`.
     - Converted `resources/icons/jonaki.rc` to `resources/icons/jonaki.rc.in` keeping PE metadata synchronized.
     - Registered `setApplicationVersion` in `JonakiApplication`.
     - Verified `--version` and `-v` CLI commands: prints `JonakiPlayer 0.1.0 (fbeba15)` and exits code `0` cleanly.
  2. **Centralized Path Resolution & Portable Mode (`AppPaths`):**
     - Implemented `AppPaths` in `src/core/AppPaths.h` and `src/core/AppPaths.cpp`.
     - Implemented deterministic 3-tier routing:
       1. `<appDir>/portable.flag` -> `<appDir>/data` (auto-created).
       2. `<appDir>/JonakiPlayer.ini` (without flag) -> `<appDir>`.
       3. Otherwise -> `QStandardPaths::AppDataLocation`.
     - Refactored `JonakiApplication`, `MainWindow`, and `ThemeManager` to route settings, logs, resume database, and user themes through `AppPaths`.
     - Removed hardcoded developer path `"F:/Projects/JonakiPlayer/resources/themes"` from `src/theme/ThemeManager.cpp`. Verified 0 occurrences of `F:/Projects` remain in `src/`.
     - Implemented theme discovery fallback for test/dev environments (`JONAKI_THEMES_DIR` environment variable, relative paths, and CMake theme copying).
  3. **Windows Application Manifest:**
     - Created `resources/icons/jonaki.manifest` with Common Controls v6, `asInvoker`, Windows 10/11 compatibility (`{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}`), `PerMonitorV2` DPI awareness, and `longPathAware`.
     - Embedded into PE executable via `jonaki.rc.in` resource `1 24`.
     - Empirically verified binary containment in `build/JonakiPlayer.exe`.
  4. **Cross-Platform Single-Instance IPC (`SingleInstanceGuard`):**
     - Implemented `SingleInstanceGuard` using `QLocalServer` and `QLocalSocket` with user-scoped socket naming.
     - Secondary process forwards launch arguments to running primary window and terminates cleanly with exit code 0.
     - Primary window raises, activates, and loads forwarded media.
     - Stale socket cleanup on crash recovery verified.
     - Implemented automatic bypass for `--new-instance`, `--version`, `--telemetry-file`, `--exit-after`, and `QT_QPA_PLATFORM=offscreen`.
  5. **Automated Unit Test Target (`ReleaseReadinessTest`, Target #23):**
     - Authored `tests/unit/test_release_readiness.cpp` covering version consistency, standard/portable paths, theme discovery, concurrent single-instance forwarding, stale socket recovery, and bypass rules.
     - 12/12 unit tests passing 100% in 0.71s.
  6. **Full Regression Verification:**
     - 23/23 CTest targets passing 100% in 163.75s with zero regressions.

## Next Steps

1. Present Wave 10.1 completion report to user.
2. Await user authorization before proceeding to **Wave 10.2: Windows Packaging & Installer Engineering** (standalone portable ZIP + NSIS/installer automation).

## Active Decisions

| Decision | Choice | Made | Affects |
|---|---|---|---|
| TDR-001 Architecture Stack | C++20 + Qt6 + CMake + libmpv + FFmpeg | 2026-11-09 | All phases |
| TDR-002 Skin Engine | Clean-room Qt XML skin parser & spritesheet renderer | 2026-11-09 | M3, M4, M8 |
| TDR-003 Playback Decoupling | Abstract `IPlaybackEngine` interface | 2026-11-09 | M2, M5, M6 |
| TDR-004 Windows Toolchain | MSYS2 UCRT64 toolchain | 2026-11-09 | Build & test workflows |
| TDR-005 Video Surface Architecture | `QOpenGLWidget` + `mpv_render_context` (OpenGL FBO) | 2026-11-09 | M2, M3, M6 |
| TDR-006 Frameless Window Integration | Win32 `WM_NCHITTEST` + Qt frameless widget hierarchy | 2026-11-09 | M3, M4 |
| TDR-007 Playlist & Resume Schema | Daum `.dpl` parser + SQLite `MediaInfo.sdb` | 2026-11-09 | M4, M7 |
| TDR-008 Subtitle & OSD Pipeline | `libmpv` native `libass` + OSD overlay via `show-text` | 2026-11-09 | M5, M6 |
| TDR-009 Filter Chain Management | Unified `applyAudioFilters()` managing EQ and dynaudnorm | 2026-11-09 | M6, M7 |
| TDR-010 Common Skin & Theme IR | Unified `SkinThemeModel` IR + single `SkinRenderer` pipeline | 2026-11-12 | M8 |
| TDR-011 Clean-Room Reference Isolation | Exclude reference spritesheets/assets from distribution packaging | 2026-11-12 | M8, M10 |
| TDR-012 Secure Archive Extraction | Defense-in-depth Zip Slip, bomb ratio & duplicate protection in `DsfArchiveExtractor` | 2026-11-15 | M8 |
| TDR-013 Nine-Patch & Multi-State Blitting | Decoupled `NinePatchRenderer` & `SkinThemeModel` driving Qt painting | 2026-11-15 | M8 |
| TDR-014 Native JSON Theme Engine & ThemeManager | `theme.json` schema v1.0 + transactional 7-step switching with atomic rollback | 2026-11-15 | M8 |
| TDR-015 Application Palette & OSD Sync | `applyApplicationPalette` + `MpvPlaybackEngine::setOsdColors` | 2026-11-16 | M8 |
| TDR-016 Symlink & Vector Sanitization | Rejection of symlinks/junctions + XML entity/script filtering in SVGs | 2026-11-16 | M8 |
| TDR-017 Standalone Windows Distribution | Transitive DLL dependency packaging via `objdump` and `windeployqt` | 2026-11-16 | M8, Release |
| TDR-018 Live Multi-State SkinButton | `SkinButton` widget bridging `SkinRenderer` sprite blitting to live Qt controls | 2026-11-17 | M8 Wave 8.5 |
| TDR-019 Non-Destructive Git Integrity Restoration | Direct commit fetch from remote origin resolving loose object loss without rebase/grafts | 2026-11-18 | Repo integrity |
| TDR-020 Single-Source Versioning & Build Manifest | CMake `project(VERSION)` driving `Version.h.in`, `jonaki.rc.in`, and `--version` | 2026-11-23 | M10 Wave 10.1 |
| TDR-021 Centralized Path Resolution & Portable Mode | `AppPaths` 3-tier resolution: `portable.flag`, local INI, or `AppDataLocation` | 2026-11-23 | M10 Wave 10.1 |
| TDR-022 Cross-Platform Single-Instance IPC | `SingleInstanceGuard` using `QLocalServer`/`QLocalSocket` with automated test bypass | 2026-11-23 | M10 Wave 10.1 |

## Blockers

*None.*

## Concerns

*None.*
