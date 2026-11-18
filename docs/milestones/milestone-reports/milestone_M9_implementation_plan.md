# Milestone M9 Implementation Plan: Stability, Performance & Hardening

> **Milestone:** M9 — Stability, Performance & Hardening  
> **Status:** PLANNING LOCKED — AWAITING IMPLEMENTATION AUTHORIZATION  
> **Date:** November 18, 2026  
> **Architecture Reference:** [`PROJECT_CONTEXT.md`](file:///f:/Projects/JonakiPlayer/PROJECT_CONTEXT.md), [`ROADMAP.md`](file:///f:/Projects/JonakiPlayer/ROADMAP.md)  
> **Planning Rule:** Implementation for Wave 9.1 will NOT begin until this plan is formally authorized by the user.  

---

## 1. Executive Summary & Objectives

Milestone M9 transitions **JonakiPlayer** from a feature-complete reimplementation of PotPlayer to an exceptionally robust, hardened, production-grade media player. Milestones M0 through M8 established core playback, frameless UI, playlist drawer, subtitle engine, audio/video filters, network streaming, async frame capture, and a unified clean-room skin and JSON theme engine (passing 18/18 CTest targets, 100%).

Milestone M9 is dedicated exclusively to:
1. **Thread Safety & Deterministic Teardown:** Eliminating deadlocks, race conditions, and hung shutdown sequences across Qt GUI, `libmpv`, OpenGL FBO rendering, and asynchronous capture workers.
2. **Corrupted & Malformed Media Resilience:** Hardening decoders, demuxers, and parsers against truncated containers, damaged headers, zero-byte inputs, dropped streaming sockets, and malformed subtitle encodings.
3. **Resource Leak & Memory Growth Elimination:** Profiling heap allocation and verifying flat asymptotic memory curves ($O(1)$ plateau) during continuous playback.
4. **Empirical Performance Profiling:** Establishing reproducible performance baselines (idle, 1080p, 4K) on standard hardware without relying on arbitrary, unmeasured thresholds.
5. **Linux Build & Runtime Validation:** Compiling and executing the complete application and test suite under native Linux, verifying `src/platform/` abstractions (PipeWire/PulseAudio, X11/Wayland, VAAPI).
6. **Cross-Platform Sanitizer Strategy:** Leveraging UBSan and heap profiling on Windows MSYS2, and ASan, UBSan, and TSan on Linux.
7. **Subsystem Edge-Case Hardening:** Stress-testing playlist scaling (10,000 items), rapid subtitle track cycling, live theme switching stress, and high-frequency seek scrubbing.

---

## 2. Toolchain Sanitizer & Platform Matrix

To avoid unachievable testing configurations, the sanitizer strategy explicitly distinguishes toolchain capabilities between Windows MSYS2 UCRT64 and Linux:

| Toolchain / Platform | Sanitizer / Profiler | Support Status | Scope & Application |
|---|---|---|---|
| **Windows 10/11 (MSYS2 UCRT64 GCC 16.2.0)** | **UBSan (`-fsanitize=undefined`)** | **Fully Supported** | Detects integer overflow, null-pointer dereferences, alignment errors, and shift violations across all CTest targets. |
| **Windows 10/11 (MSYS2 UCRT64 GCC 16.2.0)** | **ASan (`-fsanitize=address`)** | **Partial / Experimental** | MinGW-w64 GCC ASan has known runtime DLL symbol interception limitations with native Windows OS DLLs. Configured as an optional diagnostic build target; supplemented by Windows CRT/Heap profiling. |
| **Windows 10/11 (MSYS2 UCRT64 GCC 16.2.0)** | **TSan (`-fsanitize=thread`)** | **Unsupported** | TSan requires specific memory address mappings and pthread runtime primitives not available on Windows MinGW. **Excluded on Windows by design.** |
| **Windows 10/11 (MSYS2 UCRT64 GCC 16.2.0)** | **Windows Heap / CRT Diagnostics** | **Fully Supported** | Tracking process commit charge, Resident Set Size (RSS), and Win32 heap blocks via custom diagnostic harness. |
| **Linux (Ubuntu 22.04+ / Debian 12 Clang/GCC)** | **ASan (`-fsanitize=address`)** | **Fully Supported** | Primary AddressSanitizer target: full memory leak and buffer-overflow detection. |
| **Linux (Ubuntu 22.04+ / Debian 12 Clang/GCC)** | **UBSan (`-fsanitize=undefined`)** | **Fully Supported** | Full undefined behavior coverage. |
| **Linux (Ubuntu 22.04+ / Debian 12 Clang/GCC)** | **TSan (`-fsanitize=thread`)** | **Fully Supported** | Primary ThreadSanitizer target: detects race conditions between Qt GUI thread, mpv worker, and playback callbacks. |
| **Linux (Ubuntu 22.04+ / Debian 12)** | **Valgrind (Memcheck)** | **Fully Supported** | Deep memory and file-descriptor leak verification. |

---

## 3. Wave Breakdown & Task Decomposition

```mermaid
flowchart TD
    W91["Wave 9.1:\nThread Safety & Multi-Threaded\nDeterministic Teardown"] --> W92["Wave 9.2:\nCorrupted & Malformed\nMedia Resilience"]
    W91 --> W93["Wave 9.3:\nLong-Duration Soak Testing\n& Performance Baselines"]
    W92 --> W94["Wave 9.4:\nLinux Build Validation\n& Cross-Platform CI"]
    W93 --> W94
    W94 --> W95["Wave 9.5:\nSubsystem Edge-Case Stress\n& Final Hardening Report"]
```

---

### Wave 9.1: Thread Safety, Deterministic Multi-Threaded Teardown & Sanitizers

**Goal:** Guarantee 100% deadlock-free shutdown and thread-safe cross-thread event dispatching across all application subsystems.

- **Task 9.1.1 — Deterministic Teardown Protocol Audit & Remediation**
  - Audit shutdown sequences across:
    1. Qt GUI Thread (main window destruction, widget unregistering).
    2. `libmpv` Core Worker Thread (`mpv_create`, `mpv_wait_event`, `mpv_terminate_destroy`).
    3. OpenGL FBO Rendering Context (`mpv_render_context`, context destruction in `VideoOpenGLWidget`).
    4. Async Frame Capture Workers (managed operations in `FrameCaptureManager`, thread pools).
  - Enforce strict lifecycle order:
    1. Unbind playback engine callbacks.
    2. Cancel and await pending asynchronous snapshot operations (bounded 500ms timeout via condition variable).
    3. Issue `mpv_command_string("stop")` to cease audio/video decoding.
    4. Call `mpv_render_context_free()` while the OpenGL context is active (`makeCurrent()`).
    5. Destroy `mpv_handle`.
    6. Teardown UI widgets and database connections.
  - Verify zero crash-on-exit or hung process zombies upon closing the window during active playback or capture.

- **Task 9.1.2 — Sanitizer Build Targets Configuration**
  - Configure CMake build presets in `CMakePresets.json` / `tests/CMakeLists.txt`:
    - `build-ubsan`: `-fsanitize=undefined -fno-omit-frame-pointer` (Windows MSYS2 & Linux).
    - `build-asan`: `-fsanitize=address -fno-omit-frame-pointer` (Linux primary; experimental Windows).
    - `build-tsan`: `-fsanitize=thread -fno-omit-frame-pointer` (Linux only).
  - Run the full 18-target CTest suite under UBSan; eliminate any detected undefined behaviors.

---

### Wave 9.2: Corrupted, Fuzzed & Malformed Media Resilience

**Goal:** Ensure the player handles completely broken, fuzzed, truncated, or invalid inputs with clean error dialogs/logs and immediate recovery to idle state, with zero crashes.

- **Task 9.2.1 — Clean-Room Synthetic Corrupted Media Fixtures**
  - Develop Python generator `tools/generate_fuzzed_media.py` producing clean-room synthetic test assets:
    - *Truncated Containers:* Valid MP4, MKV, and AVI files truncated at 5%, 25%, 50%, and 90% file size (missing headers/index atoms).
    - *Header Bit-Flips:* Targeted byte mutations inside container headers (`ftyp`, `moov`, `EBML`, `RIFF`).
    - *Zero-Byte & Degenerate Files:* 0-byte file, 1-byte file, file containing 1MB of pure zero-bytes (`/dev/zero`).
    - *Vanishing Media:* Media file deleted or locked by another process immediately after opening.
  - Implement automated test suite `CorruptedMediaTest` asserting:
    - Player does not crash or throw unhandled exceptions.
    - `IPlaybackEngine` transitions to `PlaybackState::Stopped` or emits `playbackError()`.
    - UI remains responsive; seekbar and timecodes reset to zero.

- **Task 9.2.2 — Network Stream Drops & Malformed Subtitles Resilience**
  - Simulate network errors via local HTTP test server:
    - HTTP 404 Not Found, HTTP 500 Internal Error, HTTP 403 Forbidden.
    - Dropped TCP connections mid-stream (abrupt socket reset during chunked transfer).
    - Invalid TLS certificates (self-signed, expired, hostname mismatch) confirming rejection.
  - Test malformed subtitle inputs:
    - Broken UTF-8/UTF-16 encoding byte sequences.
    - Corrupted ASS/SSA syntax (unclosed style brackets, invalid color codes).
    - Out-of-order, negative, or overlapping timestamp spans.

---

### Wave 9.3: Long-Duration Playback & Empirical Performance Baseline Profiling

**Goal:** Establish reproducible performance baselines and verify continuous playback stability with zero memory leakage over extended durations.

- **Test Category Separation (Non-Negotiable Architecture Rule):**
  - *Standard Regression Tests (CTest):* Fast execution (< 120s total) for CI and daily commits.
  - *Dedicated Long-Running Soak Tests:* Standalone test harness (`tools/run_soak_test.py`) decoupled from ordinary CTest.

- **Task 9.3.1 — Reproducible Benchmark Test Bench & Baseline Profiling**
  - Document reference test hardware and standard benchmark test matrix:
    - State 1: **Idle Baseline** (MainWindow visible, OpenGL FBO active, 0 media loaded).
    - State 2: **1080p H.264 Playback Baseline** (standard 1920x1080 30fps clip, hardware decoding).
    - State 3: **4K HEVC Playback Baseline** (3840x2160 60fps clip, hardware decoding D3D11VA/DXVA2).
  - Measure and record baseline metrics:
    - Process Working Set (Private Bytes / RSS).
    - CPU utilization percentage over 60-second window.
    - GPU decode engine utilization.
  - Establish empirical tolerances relative to baseline: no arbitrary numbers without measured foundation.

- **Task 9.3.2 — Continuous Soak Test Harness (2h Standard, 12h Extended)**
  - Implement `tools/run_soak_test.py`:
    - Launches `JonakiPlayer` in looped playback mode with periodic status logging.
    - Samples private working set, handle count, and frame render times every 30 seconds.
    - Computes regression slope $d(\text{RAM})/dt$ after initial 5-minute buffering warm-up.
  - Acceptance Criteria:
    - Memory curve must plateau to an asymptotically zero slope ($O(1)$ constant), demonstrating zero unmanaged leak.
    - Zero playback stalls, audio/video clock drift ($\le 10\text{ ms}$), or process terminations.

---

### Wave 9.4: Linux Build Validation & Cross-Platform CI

**Goal:** Validate clean compilation, platform abstractions, and headless automated testing on Linux.

- **Task 9.4.1 — Linux Build Toolchain & Abstraction Verification**
  - Verify build on Ubuntu 22.04 LTS / Debian 12 using GCC 12+ / Clang 15+ and Qt 6.
  - Verify platform layer in `src/platform/`:
    - Audio backend: PipeWire / PulseAudio integration via `libmpv`.
    - Windowing: Frameless windowing and event handling under X11 and Wayland.
    - Hardware video acceleration: VAAPI and NVDEC configuration.
  - Validate package dependency documentation in `README.md`.

- **Task 9.4.2 — Headless Linux CTest Execution & TSan Pass**
  - Execute full test suite in Linux offscreen mode:
    ```bash
    export QT_QPA_PLATFORM=offscreen
    ctest --output-on-failure
    ```
  - Compile and execute with ThreadSanitizer (`-fsanitize=thread`) under Linux:
    - Verify zero data races between Qt main loop, mpv event callbacks, and audio output.

---

### Wave 9.5: Subsystem Edge-Case Hardening & Regression Suite Expansion

**Goal:** Stress-test system boundaries across all user-facing subsystems under high-frequency interaction.

- **Task 9.5.1 — Subsystem Edge-Case Stress Testing**
  - *Playlist Scaling:* Stress-test `PlaylistModel` with 10,000 items; verify fast virtualization, sorting, shuffle, and instant search without UI freezing.
  - *Subtitle Track Thrashing:* Rapidly switch subtitle tracks 50 times in 5 seconds during playback.
  - *Live Theme Switching Stress:* Rapidly switch between `default_dark`, `classic_navy`, and `clean_light` during 4K video playback with subtitles active; assert zero frame drops, decoder resets, or texture artifacts.
  - *High-Frequency Scrubbing:* Automate rapid seek scrubbing (100 seeks/minute) across timeline seekbar; assert decoder recovers smoothly without audio pop or deadlock.
  - *Extreme Window Resizing:* Thrash window size from minimum (300×160) to 4K resolution (3840×2160) and fullscreen; assert zero layout breakage or OpenGL FBO allocation failure.

- **Task 9.5.2 — Final Stability Verification & Report**
  - Compile comprehensive Milestone M9 Completion Report documenting:
    - Benchmark baselines and soak test memory curves.
    - Sanitizer audit results (UBSan on Windows; ASan, UBSan, TSan on Linux).
    - Corrupted media test results.
    - Linux platform validation evidence.
  - Update `docs/feature-parity/feature-matrix.md` and `ROADMAP.md`.

---

## 4. Measurable Acceptance Criteria

To achieve formal acceptance for Milestone M9, the implementation must empirically satisfy:

| ID | Criterion | Verification Method | Target Metric |
|---|---|---|---|
| **M9-AC-01** | **Deterministic Teardown** | Automated rapid open/close test (50 cycles during active playback) | 100% clean exits, 0 hangs, process terminates within $\le 1.0\text{ s}$. |
| **M9-AC-02** | **Undefined Behavior Free** | Full CTest suite compiled with `-fsanitize=undefined` | 0 UBSan diagnostics reported across all 18+ targets. |
| **M9-AC-03** | **Thread Safety (Linux)** | Linux test run compiled with `-fsanitize=thread` | 0 TSan data race warnings reported. |
| **M9-AC-04** | **Corrupted Media Resilience** | `CorruptedMediaTest` suite (truncated, bit-flipped, zero-byte assets) | 100% graceful handling; 0 crashes, 0 unhandled exceptions. |
| **M9-AC-05** | **Memory Plateau (Soak Test)** | 2-hour continuous looped playback monitoring via `run_soak_test.py` | Memory slope $d(\text{RAM})/dt \approx 0$ post 5-min warm-up; $\Delta \text{RAM} \le 5\%$ variance. |
| **M9-AC-06** | **Audio/Video Sync Stability** | 2-hour playback clock drift sampling | $\lvert t_{\text{audio}} - t_{\text{video}} \rvert \le 15\text{ ms}$ throughout playback. |
| **M9-AC-07** | **Playlist Scaling** | 10,000-item playlist loading and rendering test | Load time $\le 1.5\text{ s}$, instantaneous scrolling ($60\text{ fps}$ UI). |
| **M9-AC-08** | **Linux CI Verification** | Full CTest suite executed under Linux offscreen environment | 100% CTest targets pass. |

---

## 5. Risk Register & Mitigation Strategies

| Risk ID | Risk Description | Severity | Probability | Mitigation Strategy |
|---|---|---|---|---|
| **R-M9-01** | Toolchain Sanitizer Asymmetry (Windows lacks native TSan/full ASan) | Medium | High | Decouple sanitizer execution: use UBSan and Win32 heap profiling on Windows MSYS2; execute TSan and ASan natively in Linux environment / Linux CI container. |
| **R-M9-02** | Soak Test Execution Time Blocking Development | Medium | Medium | Strictly isolate multi-hour soak tests (`tools/run_soak_test.py`) from ordinary CTest targets. Ordinary CTest remains under 2 minutes. |
| **R-M9-03** | Hardware Decoding Variability Across Systems | High | Medium | Use `hwdec=auto-safe` with dynamic fallback to multi-threaded software decoding (`FFmpeg`); test both modes explicitly. |
| **R-M9-04** | Subtitle Font Rendering Differences on Linux | Low | Medium | Bundle or reference standard fallback fonts (`DejaVu Sans`, `Liberation Sans`) via `libass` fontprovider. |

---

## 6. Decisions Requiring User Approval

The following architectural and operational decisions are submitted for user review:

1. **Authorization to Begin Milestone M9:** Confirm formal authorization to unlock Milestone M9 and begin Wave 9.1 implementation.
2. **Linux Validation Environment:** Select preferred Linux execution environment:
   - *Option A:* Local native Linux machine or dual-boot.
   - *Option B:* Docker container / WSL2 Ubuntu environment running locally.
   - *Option C:* GitHub Actions automated Linux CI workflow (matrix build on Ubuntu 22.04 / 24.04).
3. **Soak Test Target Durations:** Confirm agreement on standard soak test durations:
   - *Standard Automated Soak:* 2 hours continuous looped playback.
   - *Extended Optional Soak:* 12 hours overnight stress run.

---

*Planning Lock is active. Implementation will not commence until explicit user authorization is provided.*
