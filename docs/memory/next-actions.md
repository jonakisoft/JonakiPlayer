# Next Actions Register

This file maintains the immediate, ordered implementation tasks for active sessions.

---

## Active Milestone: M8 — Skin Engine Fidelity & Complete Theming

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

3. [ ] **Wave 8.3 — Native JSON Theme Engine & Theme Manager (Awaiting Authorization):**
   - Native JSON theme loader parsing `theme.json` schemas.
   - Dynamic theme switching, active theme state, and fallback mechanisms.
   - Clean-room popup menu styling (`CustomPopupMenuDef`).
   - Implement `PotPlayerSkinCompiler` and `NativeThemeLoader` (JSON schema).
   - Unify painting under single `SkinRenderer`.
   - Malformed theme containment and default fallback.
4. [ ] **Wave 8.4 — Visual Regression & High-DPI Validation:**
   - High-DPI scaling validation (DPR 1.0, 1.25, 1.50).
   - Multi-resolution geometry test suite (723×399, 800×450, 1024×576, 1366×768, Fullscreen).
   - Component-level SSIM visual regression test.
   - Full parity matrix sign-off.
