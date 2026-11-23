---
updated: 2026-11-23T12:00:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering (COMPLETED)
**Phase:** Phase 10 - Packaging & Cross-Platform Release
**Wave:** Wave 10.5 — Release Documentation, Final Local Verification & M10 Closure (COMPLETED)
**Status:** milestone-completed (Milestone M10 fully completed and verified; 23/23 CTest targets passing 100%; standalone package verification suite 100% passing on isolated PATH; release documentation and user guide authored; all repository URLs aligned to jonakisoft/JonakiPlayer)
**Plan:** Milestone M10 Implementation Plan

## Last Action

- Completed and verified **Wave 10.5: Release Documentation, Final Local Verification & M10 Closure**:
  1. **Canonical Repository URL Alignment:**
     - Standardized all repository URLs, bug trackers, and metadata references across `CMakeLists.txt`, `packaging/linux/org.jonakiplayer.JonakiPlayer.metainfo.xml.in`, `packaging/windows/jonaki.iss`, and `packaging/THIRD_PARTY_NOTICES.txt` to `https://github.com/jonakisoft/JonakiPlayer`.
  2. **Release Documentation:**
     - Authored `CHANGELOG.md` at repository root adhering to Keep-a-Changelog format, documenting all delivered capabilities across M0–M10 under version `0.1.0` (2026-11-23) with explicit Known Limitations.
     - Authored comprehensive user guide `docs/user-guide/installation-and-usage.md` detailing system requirements, Inno Setup installer lifecycle (per-user/all-users), portable ZIP usage (`portable.flag`), SmartScreen verification (`certutil -hashfile`), Linux installation (.deb & AppImage), CLI flags, and keyboard navigation.
     - Authored production-ready release notes draft `docs/releases/v0.1.0-release-notes.md` covering all 4 distribution artifacts, checksums, and clean-room disclosures.
     - Updated root `README.md` to reflect v0.1.0 production release, 23/23 CTest pass status, packaging links, and completed roadmap.
  3. **Clean Rebuild & Embedded Git Commit SHA:**
     - Reconfigured CMake and rebuilt binary with Ninja, embedding current Git commit SHA (`7f186af`) into `build/generated/core/Version.h`.
     - Verified `JonakiPlayer.exe --version` outputs `JonakiPlayer 0.1.0 (7f186af)`.
  4. **Full Local Verification Pass:**
     - `ctest --test-dir build --output-on-failure`: 23/23 test targets passed (100%).
     - `python tools/validate_linux_assets.py`: All AppStream XML, desktop entry, 7 hicolor PNG icons, and shell script line endings passed.
     - `python tools/validate_workflows.py`: All 3 GitHub Actions workflows validated (Windows CI, Linux CI, Release).
     - `python tools/package_windows_release.py --mode all`: Staging tree created, Deflate portable ZIP generated (95.79 MB), Inno Setup installer compiled (69.84 MB), and `dist/SHA256SUMS.txt` written. Clean-room audit passed 100%.
     - `python tools/verify_standalone_package.py`: 100% passed on isolated PATH (native PowerShell `Expand-Archive` extraction, CLI `--version`, offscreen execution, complete data isolation with 0 `%APPDATA%` writes in portable mode, installer silent install/upgrade/uninstall).
     - `git fsck --full`: Repository integrity clean with 0 corrupt objects.
  5. **M10 Completion Report:**
     - Authored `docs/milestones/milestone-reports/milestone_M10_completion_report.md` with complete technical breakdown, artifacts summary, 23/23 CTest matrix, strict Evidence Classification Matrix, and Post-M10 Release Cut Checklist.

## Next Steps

1. Present M10 completion report to user.
2. User executes Post-M10 Release Cut actions:
   - Resolve Git credentials for `https://github.com/jonakisoft/JonakiPlayer.git`.
   - Run `git push origin main` to trigger Windows CI and Linux CI workflows remotely.
   - Tag release `git tag -a v0.1.0 -m "Release v0.1.0: Initial production-ready release"` and `git push origin v0.1.0` to trigger automated multi-platform release bundle workflow.
   - Review and publish draft GitHub Release with attached binaries and `SHA256SUMS.txt`.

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
| TDR-027 Pure Debian 12 Containerized Packaging in CI | `container: debian:bookworm` for `.deb` creation to guarantee clean Debian 12 ABI dependencies | 2026-11-23 | M10 Wave 10.4 |
| TDR-028 Parallel Release Aggregation & Draft Release Safety | Parallel multi-platform builds with consolidated checksums and draft GitHub Releases | 2026-11-23 | M10 Wave 10.4 |

## Blockers

*None.*

## Concerns

- Remote Git push currently requires user authentication setup (HTTP 403 for user `ashik60`). Tag creation and GitHub Release publishing should follow user authentication.
