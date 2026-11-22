---
updated: 2026-11-22T17:35:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M9 — Stability, Performance & Hardening (ACTIVE)
**Phase:** Phase 9 - Stability, Performance & Hardening
**Wave:** Wave 9.4 — Linux Build Validation & Cross-Platform CI (COMPLETED & VERIFIED)
**Status:** wave-completed (Wave 9.4 completed; Level 1 CI workflow created for Ubuntu 22.04/24.04 with GCC/Clang and separated sanitizers; cross-platform fixes verified; 21/21 CTest targets passing 100%; ready for Wave 9.5 authorization)
**Plan:** Milestone M9 Implementation Plan (`docs/milestones/milestone-reports/milestone_M9_implementation_plan.md`)

## Last Action

- Completed and verified **Wave 9.4: Linux Build Validation & Cross-Platform CI**:
  1. **Automated Linux CI Workflow (`.github/workflows/linux-ci.yml`):**
     - Matrix builds covering Ubuntu 22.04 LTS and Ubuntu 24.04 LTS under GCC (11/12, 13/14) and Clang (14/15, 18).
     - Headless CTest execution under `QT_QPA_PLATFORM=offscreen`.
     - Segregated, isolated jobs for UndefinedBehaviorSanitizer (UBSan), AddressSanitizer with leak detection (ASan/LSan), and ThreadSanitizer (TSan).
     - Automated verification of `cmake --install` distribution packaging.
  2. **Sanitizer Suppressions (`tests/sanitizers/`):**
     - Authored `lsan.supp`, `tsan.supp`, and `ubsan.supp` with zero-tolerance policy for application code.
     - Documented third-party process-lifetime singletons (fontconfig, Qt 6 internal core singletons, Mesa DRI drivers, Wayland/X11 client libraries).
  3. **Cross-Platform C++ / CMake Corrections:**
     - Lowered Qt 6 baseline in `CMakeLists.txt` to `find_package(Qt6 6.2 REQUIRED)` to support Ubuntu 22.04 LTS out of the box.
     - Added `find_package(Threads REQUIRED)` and unified standard platform linking (`Threads::Threads GL` on Linux; `dwmapi shell32 user32 opengl32 psapi` on Windows).
     - Implemented native Wayland window move dispatch in `TitleBarWidget::mousePressEvent` via `window()->windowHandle()->startSystemMove()`.
     - Appended standard Linux installation theme directories (`/usr/share/jonaki/themes`, `<prefix>/share/jonaki/themes`) to `ThemeManager` discovery paths.
  4. **Regression & Capability Gating Audit:**
     - Verified clean rebuild and 100% CTest pass rate (21/21 targets passed in 172.04s) on Windows reference test bench.
     - Documented Linux Level 2 native desktop capability gating: headless runners do not constitute native desktop proof; PipeWire and VA-API capabilities are cataloged strictly as Not Tested on non-qualifying environments (never falsely marked Passed).
     - Carried forward standard 2-hour soak test and Machine B 4K HEVC hardware decode as documented pending verification items.
     - Published comprehensive report at `docs/linux/linux_platform_validation_report.md`.

## Next Steps

1. Present Wave 9.4 completion and verification report to the user.
2. Await authorization before proceeding to **Wave 9.5: Subsystem Edge-Case Hardening & Final Stability Verification**.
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
