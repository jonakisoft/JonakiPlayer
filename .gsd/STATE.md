---
updated: 2026-11-23T10:15:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering (IN PROGRESS)
**Phase:** Phase 10 - Packaging & Cross-Platform Release
**Wave:** Wave 10.3 — Linux Desktop Integration, CMake Install Rules, CPack DEB & AppImage Recipe (COMPLETED / VALIDATED ON WINDOWS)
**Status:** wave-completed (Wave 10.2b Deflate hotfix verified & committed; Wave 10.3 implemented & statically validated; 23/23 CTest targets passing 100%; awaiting Wave 10.4 Linux CI execution)
**Plan:** Milestone M10 Implementation Plan

## Last Action

- Completed and verified **Wave 10.2b (Hotfix) & Wave 10.3: Linux Desktop Integration, CPack DEB & AppImage Recipe**:
  1. **Wave 10.2b Deflate Hotfix (Commit `cb3f954`):**
     - Enforced standard Deflate compression (`-mm=Deflate -mx=9`) in `tools/package_windows_release.py`.
     - Updated `tools/verify_standalone_package.py` to extract portable ZIP via native Windows PowerShell `Expand-Archive`.
     - Verified 100% pass with zero third-party decompression tools required.
  2. **Canonical Desktop Identity (`org.jonakiplayer.JonakiPlayer`):**
     - Standardized reverse-DNS identity across all Linux specifications.
     - Wired `setDesktopFileName(QStringLiteral("org.jonakiplayer.JonakiPlayer"))` in `src/application/JonakiApplication.cpp` for Wayland and KDE/GNOME dock matching.
  3. **Multi-Size Freedesktop Hicolor Icons:**
     - Generated 7 standard raster PNG icons (`16x16` through `512x512`) under `packaging/linux/icons/hicolor/<size>x<size>/apps/org.jonakiplayer.JonakiPlayer.png`.
     - Removed invalid `scalable/apps/jonaki.png` rule.
  4. **Desktop Entry & AppStream Metadata:**
     - Authored `packaging/linux/org.jonakiplayer.JonakiPlayer.desktop` with categories, comprehensive media MIME types, and `StartupWMClass`.
     - Authored `packaging/linux/org.jonakiplayer.JonakiPlayer.metainfo.xml.in` configured dynamically by CMake to sync with `${PROJECT_VERSION}` (`0.1.0`).
  5. **CMake GNUInstallDirs & Linux RPATH Hygiene:**
     - Integrated `GNUInstallDirs` in `CMakeLists.txt`.
     - Configured Linux RPATH hygiene (`CMAKE_SKIP_BUILD_RPATH FALSE`, `CMAKE_BUILD_WITH_INSTALL_RPATH FALSE`, `CMAKE_INSTALL_RPATH ""`).
     - Defined clean `install()` rules with strict `TDR-011` exclusions for skins, themes, licenses, and freedesktop assets.
  6. **CPack DEB Packaging Configuration:**
     - Configured CPack DEB with `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON` to dynamically calculate library dependencies (`libmpv1` vs `libmpv2`, etc.) across Ubuntu/Debian releases.
  7. **Linux AppImage & Verification Scripts:**
     - Authored `packaging/linux/build_appimage.sh` and `packaging/linux/verify_linux_package.sh` with pure LF line endings, enforced via `.gitattributes`.
  8. **Static & Regression Verification:**
     - Verified XML parsing and version in AppStream metadata.
     - Verified `.desktop` entry and all 7 icon dimensions via `tools/validate_linux_assets.py`.
     - Rebuilt and passed 23/23 CTest targets (100% in 169.52s).

## Next Steps

1. Present Wave 10.3 completion report to user.
2. Await user authorization before proceeding to **Wave 10.4: Linux CI Integration & Release Engineering** (GitHub Actions Linux runner execution, DEB/AppImage generation, and release publication).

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
| TDR-023 Canonical Windows Staging Architecture | Staging directory `dist/stage-windows-x64/` with single `themes/` and clean-room audit | 2026-11-23 | M10 Wave 10.2 |
| TDR-024 Per-User Default Inno Setup Engineering | Inno Setup 6 installer with `PrivilegesRequired=lowest`, opt-in associations, and data-preserving uninstall | 2026-11-23 | M10 Wave 10.2 |
| TDR-025 Standard Freedesktop Application Identity & Hicolor Icons | Reverse-DNS `org.jonakiplayer.JonakiPlayer`, `setDesktopFileName`, and 7 standard hicolor PNG sizes | 2026-11-23 | M10 Wave 10.3 |
| TDR-026 Dynamic Debian Shlibdeps & Linux RPATH Hygiene | `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON` without hardcoded library versions, empty install RPATH | 2026-11-23 | M10 Wave 10.3 |

## Blockers

*None.*

## Concerns

*None.*
