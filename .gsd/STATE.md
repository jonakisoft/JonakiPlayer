---
updated: 2026-11-15T14:24:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M8 — High-Fidelity Custom Skin Engine
**Phase:** Phase 8 - Skin Engine Fidelity & Complete Theming
**Wave:** Wave 8.1 — Skin Parser Expansion & Palette Sampling (Completed & Verified)
**Status:** in-progress (Wave 8.1 completed; awaiting review before Wave 8.2)
**Plan:** Milestone M8 Implementation Plan (`docs/milestones/milestone-reports/milestone_M8_implementation_plan.md`)

## Last Action

- Executed and verified Milestone M8 Wave 8.1 (Skin Parser Expansion & Palette Sampling):
  - Ingestion Security (`DsfArchiveExtractor`): Zip Slip path traversal mitigation, drive letter/absolute path rejection, decompression bomb guards (50MB total, 20MB per file, 150 files, 100:1 ratio), duplicate collision prevention, atomic temporary directory staging.
  - XML Parser Expansion (`SkinParser`): Added `<ImageReplace>`, `<Image>`, `<SubImage>`, `<PlayPauseWidget>`, `<Static>`, `<Button>`, `<Slider>`, `<Label>`, `<Layout>`, scoped atlas inheritance stack, safe XML entity resolution.
  - Palette Sampling (`PaletteSampler`): Fast 64-bit coordinate cache, bounds checking, state variants (Normal, Hover, Pressed, Disabled), transparent pixel fallbacks, empirical verification against reference pixels in `Main.png`.
  - Alignment & Responsive Visibility: `Alignment='5'` mapped to `Qt::AlignCenter`, `VisParentMinWidth` and `VisMinLeft` threshold evaluation in `isVisibleAt()`.
  - Common IR Integration (`PotPlayerSkinCompiler`): Unified AST palette resolution and bidirectional `CmdID` / `AltCmdID` element indexing.
- Created and executed comprehensive `SkinDirectiveTest` with 19 test cases covering all archive security defenses, parser expansion, palette sampling, alignment, responsive visibility, and reference skin compilation.
- Executed all 14 project CTest targets: 100% pass rate in 41.61s.
- Produced `docs/milestones/milestone-reports/wave_8_1_completion_report.md` and updated `docs/reverse-engineering/skin-compatibility-audit.md`.

## Next Steps

1. Present Wave 8.1 completion results to the user.
2. Await user review and authorization before beginning **Wave 8.2: Skin Rendering & Frame Blitting** (4-frame button sprite extraction, 3-patch/9-patch border slicing, PlayPauseWidget animation overlay, custom composite ScrollBar).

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

## Blockers

*None. Wave 8.1 complete; awaiting user authorization for Wave 8.2.*

## Concerns

*None.*
