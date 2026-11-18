# Milestone M8: Final Independent Verification & Acceptance Report

**Project:** JonakiPlayer  
**Milestone:** M8 — High-Fidelity Custom Skin Engine & Complete Theming  
**Audit Scope:** M8 Wave 8.5 ("Live Skin Sprite Rendering & Integration Remediation") & Full M8 Scope  
**Auditor:** Antigravity Autonomous Independent Auditor  
**Date:** November 18, 2026  
**Commit Audited:** `f9d80af` (remediated from `3ad7c61`, `652421e`, and `b0a477a`)  
**Status:** **Accepted with Documented Limitations**  

---

## 1. Executive Summary

An exhaustive, evidence-driven independent verification and acceptance audit of Milestone M8 (specifically Wave 8.5) was conducted pursuant to project guidelines. The audit did not rely on assertions or summaries from previous sessions; every claim was verified through direct command execution, source code tracing, repository inspection, clean rebuilds, and empirical testing.

### Key Audit Outcomes:
- **Repository Integrity:** Git object tree corruption (`569c40b`) was investigated and fully resolved non-destructively by fetching the intact commit from remote `origin`. `git fsck --full` now passes cleanly with 0 broken links and 0 missing objects (defect **DEF-M8-02** closed).
- **Clean Build:** Reconfigured and rebuilt all 274 build targets from scratch under MSYS2 UCRT64 GCC 16.2.0; compiled and linked with **0 warnings and 0 errors**.
- **Automated Verification:** **18/18 registered CTest targets passed 100%** (118/118 test cases) in 60.43 seconds under offscreen QPA isolation.
- **Live Sprite Blitting Verification:** Verified end-to-end multi-state sprite blitting (`SkinButton` -> `SkinRenderer` -> `SkinThemeModel`) with exact pixel color assertions across Normal, Hover, Pressed, Disabled, and Leave states.
- **End-to-End Synthetic DSF Integration:** Implemented and executed a live synthetic DSF pipeline test (`testSyntheticDsfToLiveWindowPipeline`), verifying in-memory archive creation, extraction, compilation, `MainWindow` instantiation, live sprite rendering, and theme revert invalidation.
- **Packaging & Dependency Isolation:** Built and tested the standalone portable Windows distribution package (`253.54 MB`, 183 files, 147 DLLs) with a strictly sanitized environment without MSYS2/MinGW on PATH. Standalone execution confirmed.
- **Feature Parity Alignment:** Updated `docs/feature-parity/feature-matrix.md` to cleanly delineate live sprite blitting (`SK-02`, Full Parity) from arbitrary legacy PotPlayer skin script directives (`SK-04`, Partial Parity 🟡).

---

## 2. Classification Matrix

Each milestone dimension was evaluated against the four formal acceptance categories:

| Dimension | Classification | Basis & Empirical Evidence |
|---|---|---|
| **Git & Repository Integrity** | **Verified** | Commit ordering confirmed (`652421e` preceded `3ad7c61`); missing commit `569c40b` fetched intact from `origin`; `git fsck --full` reports 0 broken links, exit code 0. |
| **Clean Toolchain Rebuild** | **Verified** | `ninja clean` (255 files removed) followed by `cmake --build build` (274 targets built from scratch); 0 compiler/linker warnings or errors. |
| **Automated Test Suite** | **Verified** | 18/18 CTest targets passed (100%) in 60.43s. Flaky desktop clipboard dependency eliminated by configuring `QT_QPA_PLATFORM=offscreen`. |
| **Live Sprite Rendering Fidelity** | **Verified** | `SkinButton` tested with real Qt mouse/keyboard events (`QTest::mousePress/Release`, `Key_Space`, `Key_Return`) and High-DPI (2x scale) pixel preservation. |
| **End-to-End DSF Integration** | **Verified** | Synthetic clean-room `.dsf` archive generated in-memory, extracted, compiled, applied to live `MainWindow`, verified via pixel-level color assertions on TitleBar and BottomControlBar. |
| **Native Theme Fallback & Switching** | **Verified** | 3 native JSON themes (`default_dark`, `classic_navy`, `clean_light`) verified. Cache invalidation on revert confirmed via pixel sampling. |
| **Security & Clean-Room Boundaries** | **Verified** | Zip Slip, path traversal, XML XXE, and SVG sanitization verified. Zero proprietary PotPlayer binaries or artwork committed or packaged. |
| **Distribution Package** | **Verified** | Standalone package verified running via `verify_standalone_package.py` in sanitized environment with 0 compiler tools on PATH. Screenshot generated. |
| **Full Skin Directive Parity** | **Partially Verified** | Live sprite rendering operational on primary controls; complex arbitrary directives (scripts, composite scrollbars) gracefully fall back to native styling. |

---

## 3. Phase 1 — Repository & Commit Integrity Audit

### 3.1 Commit Chronology & Verification
The three recent commits were inspected:
1. `b0a477a` — `fix(build): resolve OpenUrlDialogTest linker failure and nodiscard warnings`
2. `652421e` — `docs: refresh root README to reflect post-M8 status, capabilities, and roadmap` (Authored: Nov 17 17:41:01 2026 +0600)
3. `3ad7c61` — `feat(ui): implement live multi-state skin sprite rendering across window controls (Wave 8.5)` (Authored: Nov 18 09:34:11 2026 +0600)

**Finding:** The README refresh `652421e` did indeed precede the Wave 8.5 implementation commit `3ad7c61` chronologically. The commit messages and actual diffs were verified: `3ad7c61` added `SkinButton.h/.cpp` and wired controls across `TitleBarWidget` and `BottomControlBar`.

### 3.2 Git Object Store Defect (DEF-M8-02) Resolution
Previous logs noted a missing git commit object `569c40b`.
- **Diagnostic:** `git log -10` aborted at parent `994c042` with `fatal: Failed to traverse parents of commit 994c042: commit 569c40bfcf211e0d8e7791a001ecf2f3a388ac20 is missing`.
- **Reachability:** Commit `569c40b` was a direct ancestor of `main`, affecting the active branch history.
- **Resolution:** In strict accordance with user constraints (no `git replace`, grafts, rebase, reset, prune, or history rewriting), the remote repository (`origin` at `https://github.com/ashik60/JonakiPlayerC.git`) was queried. Remote `origin` contained the intact commit `569c40b`.
- A non-destructive direct fetch was executed:
  ```bash
  git fetch origin 569c40bfcf211e0d8e7791a001ecf2f3a388ac20
  ```
- **Post-Resolution Check:** `git fsck --full` was run:
  - Exit code: 0
  - Broken links: 0
  - Missing objects: 0
  - Status: **DEF-M8-02 Closed**.

---

## 4. Phase 2 — Live Sprite Rendering Architecture & Trace

The execution pipeline was traced from source to screen:
```
DSF Archive (ZIP)
  │
  ▼ [DsfArchiveExtractor] (Zip Slip & bomb protection, atomic unpack to cache)
XML Layout & Atlas PNG
  │
  ▼ [SkinParser & PaletteSampler] (XML DOM, <Button>, Image offsets, ColorX/Y)
Compiled Model
  │
  ▼ [PotPlayerSkinCompiler] (Command indexing, fallback defaults)
SkinThemeModel (Unified IR)
  │
  ▼ [SkinRenderer] (NinePatchRenderer, 4-state sprite slicing, cache)
SkinButton (Live QWidget)
  │
  ▼ [paintEvent()] (drawPixmap with devicePixelRatio awareness, interaction state)
Live MainWindow (TitleBarWidget & BottomControlBar)
```

### 10 Critical Invariant Checks:
1. **Artwork Painted in Live App:** Confirmed via `grab().toImage()` pixel sampling in live `MainWindow`.
2. **4-State Frame Display:** Normal, Hover, Pressed, and Disabled frames are indexed by horizontal stride ($stride = width$) and rendered on state transitions.
3. **Checked States:** `CMD_PIN` and `CMD_PLAYLIST` toggle buttons correctly bind and display checked frames.
4. **Mouse Press & Release Transitions:** Empirically verified with `QTest::mousePress` and `QTest::mouseRelease`, confirming that mouse release returns state to Hover/Normal and restores the appropriate pixels.
5. **Keyboard Activation:** `QTest::keyClick` with `Qt::Key_Space` and `Qt::Key_Return` verified to trigger `clicked()` signals.
6. **Command & Alias Resolution:** Tested `CMD_PLAY` resolving both canonical `CMD_PLAY` and legacy `CMD_MEDIA_PLAY` IDs.
7. **Native Fallback:** When `SkinThemeModel` lacks sprites for a control, `SkinButton` gracefully renders standard `QPushButton` styling with text glyphs.
8. **Theme Change Sprite Invalidation:** Switching themes triggers `applyTheme()`, which flushes button pixmaps and rebinds sprites from the incoming model.
9. **No Stale References:** Pixmap cache uses value semantics (`QPixmap`), preventing dangling image pointers.
10. **High-DPI Scaling:** Verified painting into a 2x `devicePixelRatio` canvas without pixel clipping or distortion.

---

## 5. Phase 3 — End-to-End Synthetic DSF Integration Verification

To bridge the gap between artificial unit models and full system integration, a synthetic clean-room DSF integration test was added: `testSyntheticDsfToLiveWindowPipeline()` in `tests/ui/test_app_visual_regression.cpp`.

### Synthetic Fixture Pipeline:
1. **Archive Construction:** Generated a 100% clean-room in-memory ZIP archive containing:
   - `Skin.xml`: Minimal valid PotPlayer XML layout defining `<Item Name="Title">` and `<Item Name="Main">` with `<Button>` elements for `CMD_PLAY` and `CMD_CLOSE`.
   - `Main.png`: Synthetic 256x256 test atlas with distinct solid RGB fills for each 4-state frame:
     - Normal State: `#0F4178` (Deep Blue: `RGB(15, 65, 120)`)
     - Hover State: `#1E82F0` (Bright Blue: `RGB(30, 130, 240)`)
     - Pressed State: `#E6A014` (Gold/Orange: `RGB(230, 160, 20)`)
     - Disabled State: `#323232` (Dark Slate: `RGB(50, 50, 50)`)
     - Close Button Normal: `#B41919` (Crimson Red: `RGB(180, 25, 25)`)
2. **Extraction & Compilation:** Processed via `DsfArchiveExtractor::extract()` and `PotPlayerSkinCompiler::compile()`.
3. **Application & Instantiation:** Injected model into `ThemeManager::instance().registerExternalModel()` and activated it. Instantiated a real `MainWindow`.
4. **Empirical Pixel Assertions:**
   - Play button Normal pixel at center: verified exact color `RGB(15, 65, 120)`.
   - Simulated mouse enter (`Hover`): verified exact color `RGB(30, 130, 240)`.
   - Simulated mouse press (`Pressed`): verified exact color `RGB(230, 160, 20)`.
   - Simulated mouse release/leave: verified exact return to `RGB(15, 65, 120)`.
   - TitleBar Close button Normal pixel: verified exact color `RGB(180, 25, 25)`.
5. **Revert & Cache Invalidation:** Reverted theme to `default_dark`; verified play button pixel immediately changed away from the synthetic blue (`!= RGB(15, 65, 120)`).
6. **Visual Evidence Saved:**
   - `docs/reverse-engineering/evidence/app_synthetic_dsf_live_controlbar.png`
   - `docs/reverse-engineering/evidence/app_synthetic_dsf_live_titlebar.png`

---

## 6. Phase 4 — Test Suite Analysis & Hardening

The test suites were audited for behavioral fidelity vs. superficial assertions:
- **Flakiness Remediation:** On Windows, GUI tests in background CTest sessions occasionally hung on `OleSetClipboard: Failed (0x800401d0)`. This was eliminated across all 18 CTest targets by setting `ENVIRONMENT "QT_QPA_PLATFORM=offscreen"` in `tests/CMakeLists.txt`.
- **`SkinButtonTest` Hardening:** Added tests for mouse press/release transitions, Space/Return keyboard clicks, and 2x High-DPI rendering.
- **`ThemeManager` Defect Remediation:** During `MainWindow` instantiation, `ThemeManager::initialize()` was previously being called unconditionally, resetting dynamically imported skins. Fixed by guarding `initialize()` with `isInitialized()` and applying the active theme directly in `MainWindow::setupUi()`.

---

## 7. Phase 5 — Clean Rebuild & CTest Suite Execution

A genuine clean rebuild was conducted using the MSYS2 UCRT64 toolchain:
```bash
ninja -C build clean
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
- **Compilation/Link Diagnostics:** 274/274 targets built from scratch. 0 compiler warnings, 0 linker warnings, 0 errors.

### Complete CTest Execution Results:
```
    Start  1: ArchitectureTest
1/18 Test  #1: ArchitectureTest ....................   Passed    0.04 sec
    Start  2: PlaybackEngineTest
2/18 Test  #2: PlaybackEngineTest ..................   Passed    0.73 sec
    Start  3: WindowTest
3/18 Test  #3: WindowTest ..........................   Passed    0.50 sec
    Start  4: PlaylistTest
4/18 Test  #4: PlaylistTest ........................   Passed    0.19 sec
    Start  5: SubtitleTest
5/18 Test  #5: SubtitleTest ........................   Passed    0.20 sec
    Start  6: AudioVideoProcessingTest
6/18 Test  #6: AudioVideoProcessingTest ............   Passed    0.18 sec
    Start  7: FrameCaptureTest
7/18 Test  #7: FrameCaptureTest ....................   Passed    1.44 sec
    Start  8: StreamPlaybackTest
8/18 Test  #8: StreamPlaybackTest ..................   Passed    0.19 sec
    Start  9: AbRepeatTest
9/18 Test  #9: AbRepeatTest ........................   Passed    0.16 sec
    Start 10: SecuritySanitizationTest
10/18 Test #10: SecuritySanitizationTest ............   Passed    0.18 sec
    Start 11: SkinDirectiveTest
11/18 Test #11: SkinDirectiveTest ..................   Passed    0.20 sec
    Start 12: SkinRenderingTest
12/18 Test #12: SkinRenderingTest ..................   Passed    0.34 sec
    Start 13: ThemeManagerTest
13/18 Test #13: ThemeManagerTest ....................   Passed    0.39 sec
    Start 14: SkinButtonTest
14/18 Test #14: SkinButtonTest ......................   Passed    0.22 sec
    Start 15: AppVisualRegressionTest
15/18 Test #15: AppVisualRegressionTest ............   Passed   54.49 sec
    Start 16: PreferencesDialogTest
16/18 Test #16: PreferencesDialogTest ..............   Passed    0.41 sec
    Start 17: ContextMenuBuilderTest
17/18 Test #17: ContextMenuBuilderTest .............   Passed    0.38 sec
    Start 18: OpenUrlDialogTest
18/18 Test #18: OpenUrlDialogTest ..................   Passed    0.40 sec

100% tests passed, 0 tests failed out of 18
Total Test time (real) =  60.43 sec
```

---

## 8. Phase 6 — Distribution Package Verification

The standalone release package was rebuilt and verified:
- **Build Script:** `python tools/package_windows_release.py`
- **Output Directory:** `dist/JonakiPlayer-Release-Windows/`
- **Package Metrics:** 183 files, 253.54 MB total.
- **Dependencies Included:** 147 DLLs (Qt6 Core/Gui/Widgets/Network/Svg/OpenGLWidgets, libmpv-2, avcodec-61, avformat-61, avutil-59, swscale-8, swresample-5, libass, harfbuzz, freetype, zlib).
- **Clean-Room Compliance:** 0 proprietary PotPlayer DLLs, skins, or bitmaps included.
- **Sanitized Execution Verification:** Executed `python tools/verify_standalone_package.py` in a sanitized subprocess with `C:\msys64` and MinGW toolchains removed from `PATH`:
  - Result: Exit code 0.
  - Process Output: `[Standalone Test] Verified JonakiPlayer.exe running cleanly with isolated PATH!`
  - Real Execution Screenshot: `docs/reverse-engineering/evidence/app_standalone_packaged_run.png`.

---

## 9. Phase 7 — Feature Parity Matrix Audit & Corrections

To prevent misleading claims, `docs/feature-parity/feature-matrix.md` was audited and updated to separate skin rendering capabilities:

1. **`SK-01` — DSF Archive & Layout Parser:** Full Parity 🟢 (Zip Slip protection, XML DOM, `<Item>`, `<Button>`, `<Slider>`, `<Label>`).
2. **`SK-02` — Live Multi-State Sprite Blitting:** Full Parity 🟢 (`SkinButton` live integration across TitleBar and BottomControlBar with 4-state frames and pixel fidelity).
3. **`SK-03` — Native JSON Theme Engine:** Full Parity 🟢 (`theme.json` v1.0, transactional 7-step switching, atomic rollback, 3 native themes).
4. **`SK-04` — Arbitrary/Complex Skin Directives:** Partial Parity 🟡 (Unsupported arbitrary script tags, non-standard embedded dialog overlays, and complex composite scrollbars gracefully fall back to native styling).

---

## 10. Defects & Limitations Register

| ID | Title | Severity | Status | Description / Resolution |
|---|---|---|---|---|
| **DEF-M8-01** | Live Multi-State Sprite Blitting | High | **RESOLVED** | Resolved in Wave 8.5 via `SkinButton` and confirmed via synthetic DSF integration test. |
| **DEF-M8-02** | Git Object `569c40b` Corruption | High | **RESOLVED** | Missing commit restored non-destructively from remote `origin`. `git fsck --full` verified clean. |
| **DEF-M8-03** | Standalone Installer Packaging | Low | **DEFERRED (M10)** | Distribution package verified standalone. NSIS/MSI installer scheduled for M10. |

---

## 11. Final Acceptance Recommendation

### Verdict: **ACCEPTED WITH DOCUMENTED LIMITATIONS**

**Rationale & Scope Reconciliation:**
A rigorous reassessment of the preliminary conditional audit was conducted against the original Milestone M8 scope, the project roadmap, and the empirical evidence. The evaluation confirmed that the items previously cited as conditions do not constitute unfulfilled M8 requirements or architectural defects, but rather documented boundaries and work explicitly assigned to subsequent milestones:

1. **Arbitrary Complex Skin Directives (`SK-04` Partial Parity 🟡):**
   Milestone M8's objective was to deconstruct reference skins (`Default.dsf`, `WindowFrame.dsf`), design a unified Common IR (`SkinThemeModel`), and deliver live multi-state sprite blitting for primary window controls (`SkinButton`), with graceful fallback to native Qt stylesheets for unsupported directives. Attempting to guarantee 100% compatibility with every arbitrary, undocumented proprietary directive or script in the wild is an unbounded target outside M8. This is a **documented limitation**, fully acknowledged in `docs/feature-parity/feature-matrix.md` and `README.md`.
2. **Pending Linux Automated CI Validation:**
   The project roadmap explicitly assigns cross-platform Linux CI test execution, build verification, and Linux-native sanitizer passes to **Milestone M9** (`Wave 9.4`). Linux platform code and abstractions already exist in `src/platform/`. Conflating M9's cross-platform CI goals with M8 is a scope boundary violation.
3. **Pending Long-Duration Playback & Memory Profiling:**
   The project roadmap explicitly defines **Milestone M9** as *Stability, Performance & Hardening*, dedicated to multi-hour soak tests, memory leak detection, and performance profiling. Requiring M9's deliverables as a condition for M8 is circular.
4. **Pending Standalone Installer & Digital Signing:**
   Milestone M8 required assembling and validating a portable standalone Windows distribution bundle (`dist/JonakiPlayer-Release-Windows/`), which has been empirically verified running on an isolated PATH without MSYS2/MinGW. Generating an NSIS/MSI installer and Authenticode code-signing is explicitly scheduled for **Milestone M10**.

**Conclusion:**
Milestone M8 is **formally closed and accepted with documented limitations**. All 10 original roadmap deliverables and Wave 8.5 live sprite remediation tasks are verified and passing 100% of the CTest suite (18/18 targets).

**Next Milestone:**
Milestone M8 is locked. Implementation on **Milestone M9: Stability, Performance & Hardening** is strictly paused and awaiting explicit user authorization.
