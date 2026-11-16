---
updated: 2026-11-16T18:35:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M8 — High-Fidelity Custom Skin Engine (COMPLETED & VERIFIED)
**Phase:** Phase 8 - Skin Engine Fidelity & Complete Theming
**Wave:** Wave 8.4 — Unified Skin & Theme Management, Full Application Integration and Release Validation (Completed & Verified)
**Status:** milestone-completed (Milestone M8 finalized; awaiting review before Milestone M9)
**Plan:** Milestone M8 Implementation Plan (`docs/milestones/milestone-reports/milestone_M8_implementation_plan.md`)

## Last Action

- Executed and verified Milestone M8 Wave 8.4 (Unified Skin & Theme Management, Full Application Integration and Release Validation):
  - Application-Wide UI Theming: Unified theming across `MainWindow` (title bar, bottom control bar, seekbar, volume, playlist drawer, video container), `PreferencesDialog` (category tree, groupboxes, standard buttons), `OpenUrlDialog`, `ContextMenuBuilder` (dynamic colors, hover, separators), and `MpvPlaybackEngine::setOsdColors` (OSD sync).
  - Global Palette Propagation: Integrated `ThemeManager::applyApplicationPalette` calling `QApplication::setPalette()` on theme changes and initialization.
  - Dedicated Theme Management Interface: Full implementation in `Preferences -> General -> Skin & Theme` (Dialog 376 layout) with dynamic theme combobox, active indicator, dynamic 240×135 px thumbnail preview, metadata labels, error banners, and action buttons (`Apply Theme Now`, `Restore Default Dark`, `Rescan Themes`, `Import Theme / Skin...`).
  - Dual-Pipeline Ingestion: Both native JSON themes and PotPlayer `.dsf` / XML skins compile into the unified `SkinThemeModel`.
  - Security Hardening: Symlink and directory junction protection in `NativeThemeLoader::isSafeAssetPath`; SVG vector sanitization in `NativeThemeLoader::validateSvgSecurity` (XXE, scripts, event handlers, external URLs).
  - Playback Invariant Preservation: Verified runtime switching during active playback preserves position, speed, playlist, subtitle sync, A-B repeat points, and active hardware decoder with zero reload or glitching.
  - Automated Visual Regression: `AppVisualRegressionTest` (9/9 passed, 100%) capturing real application screenshots across all 3 themes (`default_dark`, `classic_navy`, `clean_light`) at 723x399, 1024x576, 1366x768, and all dialogs/menus.
  - Standalone Windows Packaging: Assembled standalone distribution bundle in `dist/JonakiPlayer-Release-Windows/` (182 files, 257.86 MB) with 0 proprietary assets and all Qt/libmpv/FFmpeg runtimes. Verified execution with isolated PATH in `tools/verify_standalone_package.py`.
  - Full Regression Suite: All 17 registered CTest targets passing 100% in 58.21s.

## Next Steps

1. Present Milestone M8 completion report to user.
2. Await user review and authorization before beginning **Milestone M9: Core Subtitle Systems, Advanced ASS/SSA Styles & OSD**.

## Active Decisions

| Decision | Choice | Made | Affects |
|----------|--------|------|---------|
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

## Blockers

*None. Milestone M8 complete; awaiting user review for Milestone M9.*

## Concerns

*None.*
