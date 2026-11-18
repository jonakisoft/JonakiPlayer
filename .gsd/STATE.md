---
updated: 2026-11-16T18:35:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M8 — High-Fidelity Custom Skin Engine (FINALIZED & VERIFIED)
**Phase:** Phase 8 - Skin Engine Fidelity & Complete Theming
**Wave:** Wave 8.5 — Live Skin Sprite Rendering & Integration Remediation (Completed & Verified)
**Status:** milestone-completed (Milestone M8 fully verified with live sprite rendering; ready for Milestone M9 authorization)
**Plan:** Milestone M8 Implementation Plan (`docs/milestones/milestone-reports/milestone_M8_implementation_plan.md`)

## Last Action

- Executed and verified Milestone M8 Wave 8.5 (Live Skin Sprite Rendering & Integration Remediation):
  - Refreshed and committed root `README.md` (commit `652421e`) to accurately reflect post-M8 project state, architecture, test instructions, and limitations.
  - Implemented `SkinButton` widget (`src/ui/SkinButton.h`, `src/ui/SkinButton.cpp`) supporting 4-state sprite rendering (`Normal`, `Hover`, `Pressed`, `Disabled`, and checked states) with seamless CSS/text glyph fallback.
  - Integrated `SkinButton` across `TitleBarWidget` (`CMD_MINIMIZE`, `CMD_MAXIMIZE`, `CMD_CLOSE`, `CMD_PIN`, `CMD_MAIN_MENU`) and `BottomControlBar` (`CMD_PLAY`, `CMD_PAUSE`, `CMD_STOP`, `CMD_PREV`, `CMD_NEXT`, `CMD_OPEN`, `CMD_PLAYLIST`, `CMD_CONTROL_BOX`, `CMD_MUTE`).
  - Fixed `NativeThemeLoader::parseControls` to assign `ControlType::Button` when state maps are present, and enhanced `SkinRenderer::renderControl` to fall back to `stateFrames` when available.
  - Created dedicated unit test suite `SkinButtonTest` (`tests/unit/test_skin_button.cpp`) verifying fallback behavior, alias command resolution (`CMD_MEDIA_PLAY`), 4-state pixel colors, live widget binding, and theme switching.
  - Expanded `AppVisualRegressionTest` with `testLiveControlBarSpriteFidelity` confirming live window buttons bind valid sprites under active themes.
  - Updated visual regression evidence across themes and verified standalone Windows package execution (`tools/verify_standalone_package.py`) with isolated PATH.
  - Full test suite verified: **18/18 registered CTest targets passing 100% in 78.57s**.

## Next Steps

1. Present Milestone M8 Wave 8.5 completion report and README refresh to user.
2. Await user authorization before beginning **Milestone M9: Stability, Performance & Hardening**.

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

## Blockers

*None. Milestone M8 complete; awaiting user review for Milestone M9.*

## Concerns

*None.*
