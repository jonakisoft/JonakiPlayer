---
updated: 2026-11-22T18:45:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M9 — Stability, Performance & Hardening (COMPLETED & VERIFIED)
**Phase:** Phase 9 - Stability, Performance & Hardening
**Wave:** Wave 9.5 — Subsystem Edge-Case Hardening & Final Stability Verification (COMPLETED)
**Status:** milestone-completed (Milestone M9 fully concluded across all 5 waves; 22/22 CTest targets passing 100%; zero regressions; M9 completion report published; standing by for user review)
**Plan:** Milestone M9 Implementation Plan (`docs/milestones/milestone-reports/milestone_M9_implementation_plan.md`)

## Last Action

- Completed and verified **Wave 9.5: Subsystem Edge-Case Hardening & Final Stability Verification**:
  1. **10,000-Item Playlist Scaling:**
     - Implemented batch insertion (`addItems`) and batch removal (`removeRows`) in `PlaylistModel`.
     - Updated `PlaylistController::addPaths` and `addDirectoryRecursive` to use batch insertions.
     - Measured 10,000 items inserted in **5 ms** (provisional budget: < 1500 ms) with a memory delta of only **1.97 MB** (budget: < 30 MB).
     - Verified $O(1)$ random access at indices 0, 5000, 9999, instant reordering (0 ms), and bulk removal of 500 items (0 ms).
  2. **Rapid Subtitle Cycling:**
     - Dispatched 50 rapid mutations across visibility, delay offsets, external files (`.srt`, `.ass`, `.vtt`), and track switches in 218 ms without race conditions, deadlocks, or leaks.
  3. **Live Theme Switching Stress:**
     - Executed 30 consecutive theme switches during active video playback across `default_dark`, `classic_navy`, `clean_light`, and an invalid theme fallback in **302 ms**.
     - Verified 100% preservation of active playback state (`Playing`), volume (85), speed (1.25), and model invariants with zero glitches.
  4. **High-Frequency Seek Scrubbing:**
     - Dispatched 50 rapid seek commands in **140 ms**, with final deterministic target stabilization without deadlocks or playback stalls.
  5. **Automated Unit Test Target (`SubsystemHardeningTest`, Target #22):**
     - Registered in `tests/CMakeLists.txt` and verified 100% pass rate in 4.81s.
  6. **Complete CTest Suite Verification:**
     - All 22/22 CTest targets passing 100% in 174.99s.
  7. **Milestone M9 Formal Closure:**
     - Published `docs/milestones/milestone-reports/milestone_M9_completion_report.md`.
     - Carried forward documented validation register items (2-hour soak test, Machine B 4K HEVC hardware acceleration, and GitHub Actions remote CI execution pending git push).

## Next Steps

1. Present Milestone M9 final completion report to user.
2. Await formal user acceptance of Milestone M9.
3. Do NOT begin Milestone M10 until authorized.
  1. **Playback Engine Telemetry API (`IPlaybackEngine.h`, `MpvPlaybackEngine.cpp`):**
     - Defined `struct PlaybackTelemetry` collecting `avsyncSec`, `totalAvsyncChangeSec`, `audioPtsSec`, `timePosSec`, `durationSec`, `dropFrameCount`, `voDropFrameCount`, `mistimedFrameCount`, `voDelayedFrameCount`, `hwdecCurrent`, `videoCodec`, `audioCodec`, `estimatedVfFps`, `audioDelaySec`, and validity booleans.
     - Implemented `getTelemetry()` in `MpvPlaybackEngine` querying native mpv properties (`avsync`, `total-avsync-change`, `audio-pts`, `time-pos`, `duration`, `frame-drop-count`, `decoder-frame-drop-count`, `mistimed-frame-count`, `vo-delayed-frame-count`, `hwdec-current`, `video-codec`, `audio-codec`, `estimated-vf-fps`, `audio-delay`).
     - Handled NaN and unavailable property codes cleanly without throwing or crashing.
     - Implemented mock telemetry in `MockPlaybackEngine`.
  2. **Application CLI Telemetry & Resource Sampling (`JonakiApplication.cpp`):**
     - Implemented CLI flags: `--telemetry-file <path>`, `--telemetry-interval-ms <ms>`, `--exit-after <sec>`, `--loop`, `--hwdec <mode>`, `--start-muted`.
     - Integrated Win32 `GetProcessMemoryInfo` for Working Set and Pagefile (Private Commit) tracking and `GetProcessTimes` for CPU percentage calculation.
     - Added periodic sampling via `QTimer` with immediate CSV flush on each sample.
  3. **Clean-Room Synthetic Benchmark Assets (`tools/generate_benchmark_media.py`):**
     - Generated 1080p H.264 (AAC, sine wave), 1080p HEVC (AAC), 4K HEVC (AAC), audio-only MP3, and video-only H.264 in `tests/test_data/benchmarks/`.
  4. **Multi-Tier Statistical Engine (`tools/benchmark_stats.py`):**
     - Tier 1 discrete trial statistics ($N=5$): Median ($p_{50}$), Min, Max, Range. Strict protocol exclusion of $p_{95}/p_{99}$ on $N < 20$.
     - Tier 2 continuous time-series statistics ($N \gg 1000$): Mean ($\mu$), StdDev ($\sigma$), Median ($p_{50}$), $p_{95}$, $p_{99}$, Peak (Max).
     - Warm-up masking: first 5.0 seconds discarded.
     - Transient suppression: samples within 3.0 seconds after seek/loop boundaries masked.
     - Ordinary least-squares linear regression slope calculation for memory growth rate $d(\text{RAM})/dt$ in MB/hr.
  5. **Automated Unit Test Target (`tests/unit/test_telemetry_benchmark.cpp`):**
     - Registered `TelemetryBenchmarkTest` (#21 in CTest).
     - Tests mock telemetry, single-stream telemetry, intentional audio delay offset, Tier 1 statistics math, Tier 2 statistics math, A/V sync transient masking, and linear regression slope.
     - Verified 100% pass in 1.74 seconds (zero bloat to regular test budget).
  6. **Empirical Performance Benchmarking on Machine A (`tools/run_performance_benchmark.py`):**
     - Machine A Hardware: Intel Core i5-4200U (2C/4T Haswell), Intel HD Graphics 4400 (Driver 20.19.15.4531), 8 GB RAM, Windows 10 Pro.
     - State 1 (Idle): Working Set = 67.57 MB, Commit = 70.30 MB, Slope = 0.000 MB/hr.
     - State 2 (1080p H.264 `d3d11va` HW): Startup Latency = 1115.0 ms ($N=5$), CPU = 10.94% Mean / 32.95% $p_{95}$, Working Set = 273.78 MB, Commit = 266.23 MB, Slope = 0.000 MB/hr, A/V Sync = 0.03 ms $p_{95}$ / 0.02 ms Median, Frame Drops = 0.
     - State 3a (1080p HEVC Software `no`): Startup Latency = 1190.0 ms ($N=5$), CPU = 40.36% Mean / 102.04% $p_{95}$, Working Set = 232.96 MB, Commit = 217.95 MB, Slope = 0.000 MB/hr, A/V Sync = 0.04 ms $p_{95}$ / 0.02 ms Median, Frame Drops = 0.
     - State 3b (4K HEVC Software Stress Test `no`): CPU = 188.09% Mean / 288.15% $p_{95}$, Working Set = 538.79 MB, Commit = 526.72 MB, Slope = 0.002 MB/hr, Frame Drops = 0.
     - Machine B (4K HEVC Hardware): Documented strictly as "Not Tested — Pending qualifying machine" (never marked as passed).
     - Produced `docs/benchmarks/benchmark_report_machine_a.md` and `tests/test_data/benchmarks/benchmark_results_machine_a.json`.
  7. **Continuous Playback Soak Harness (`tools/run_soak_test.py`):**
     - Completely decoupled from CTest.
     - Supports 2h standard / 12h extended continuous looped runs with 30s sampling, 5-minute warm-up masking, stall/freeze detection, linear memory slope, incremental CSV writing, and graceful SIGINT/Ctrl+C handling.
     - Validated short test run with exit code 0 and generated summary JSON and markdown report.
  8. **Full Regression Verification:**
     - 21/21 CTest targets passed 100% in 119.57 seconds.

## Next Steps

1. Present Wave 9.3 completion and empirical verification report to the user.
2. Await authorization before proceeding to **Wave 9.4: Linux Build Validation & Cross-Platform CI**.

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

## Blockers

*None. Milestone M8 complete; awaiting user review and authorization for Milestone M9.*

## Concerns

*None.*
