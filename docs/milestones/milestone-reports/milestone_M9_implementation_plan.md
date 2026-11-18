# Milestone M9 Implementation Plan: Stability, Performance & Hardening

> **Milestone:** M9 — Stability, Performance & Hardening  
> **Status:** PLANNING LOCKED — REFINED TECHNICAL SPECIFICATION (Awaiting Implementation Authorization)  
> **Date:** November 18, 2026  
> **Architecture Reference:** [`PROJECT_CONTEXT.md`](file:///f:/Projects/JonakiPlayer/PROJECT_CONTEXT.md), [`ROADMAP.md`](file:///f:/Projects/JonakiPlayer/ROADMAP.md)  
> **Planning Rule:** Implementation for Wave 9.1 will NOT begin until this plan is formally authorized by the user.  

---

## 1. Executive Summary & Objectives

Milestone M9 transitions **JonakiPlayer** from a feature-complete reimplementation of PotPlayer to an exceptionally robust, hardened, production-grade media player. Milestones M0 through M8 established core playback, frameless UI, playlist drawer, subtitle engine, audio/video filters, network streaming, async frame capture, and a unified clean-room skin and JSON theme engine (passing 18/18 CTest targets, 100%).

Milestone M9 is structured into five focused waves:
- **Wave 9.1 — Thread Safety & Deterministic Teardown:** Provably safe multi-threaded teardown, non-destructive timeout semantics, and separate sanitizer build configurations.
- **Wave 9.2 — Corrupted & Malformed Media Resilience:** Hardening decoders, demuxers, and parsers against truncated containers, damaged headers, zero-byte inputs, dropped streaming sockets, and empirical hardware-decoder fallback testing using `hwdec-current`.
- **Wave 9.3 — Long-Duration Playback & Performance Baselines:** Establishing empirical performance baselines (idle, 1080p, 4K), reproducible multi-run statistical benchmarking, rigorous A/V synchronization verification using libmpv's `avsync` and `total-avsync-change`, and continuous soak testing decoupled from standard CTest.
- **Wave 9.4 — Linux Build Validation & Cross-Platform CI:** Two-level Linux validation comprising Level 1 (automated GitHub Actions CI with GCC/Clang, headless CTest, and Linux sanitizers) and Level 2 (native desktop runtime session on Wayland/X11 with PipeWire/PulseAudio and VAAPI).
- **Wave 9.5 — Subsystem Edge-Case Hardening:** Stress-testing playlist scaling (10,000 items), rapid subtitle track cycling, live theme switching stress, and high-frequency seek scrubbing.

---

## 2. Toolchain Sanitizer & Platform Matrix

To ensure rigorous validation without encountering unresolvable toolchain incompatibilities, the sanitizer strategy explicitly distinguishes capabilities across platforms and defines **strictly separated** CMake build configurations.

### 2.1 Sanitizer Configuration Separation & Toolchain Matrix

> [!IMPORTANT]
> **Mutual Exclusivity Rule:** ThreadSanitizer (TSan) and AddressSanitizer (ASan) / LeakSanitizer (LSan) have conflicting shadow memory mappings in GCC and Clang and **must never be combined** in the same binary or build pass.

| Build Configuration | Flags & Options | Supported Toolchains | Platform Scope | Detection Focus |
|---|---|---|---|---|
| **`Preset-UBSan`** | `-fsanitize=undefined -fno-omit-frame-pointer` | MSYS2 UCRT64 GCC 16.2.0, Linux GCC 12+, Clang 15+ | Windows & Linux (CTest & CI) | Integer overflows, null pointer dereferences, type alignment faults, out-of-bounds shifts. |
| **`Preset-ASan`** (with LSan) | `-fsanitize=address -fno-omit-frame-pointer` (with `LSAN_OPTIONS=detect_leaks=1`) | Linux GCC 12+, Linux Clang 15+ (Primary); Windows MSYS2 GCC (Experimental/Diagnostic) | **Linux CI (Mandatory Gate)**; Windows developer diagnostic | Heap buffer overflows, use-after-free, stack/global out-of-bounds, heap memory leaks. |
| **`Preset-TSan`** | `-fsanitize=thread -fno-omit-frame-pointer` | Linux GCC 12+, Linux Clang 15+ | **Linux CI & Native Linux Only** (*Unsupported on Windows MinGW GCC*) | Cross-thread data races, lock inversion deadlocks between GUI, mpv event thread, and audio callbacks. |
| **`Win32-HeapProfile`** | Win32 Heap Diagnostics / CRT Memory Tracking | MSYS2 UCRT64 GCC 16.2.0 | Windows 10/11 Bench | Resident Set Size (RSS), private commit charge, Win32 handle leaks, heap allocation growth slope. |

### 2.2 Instrumentation Scope & Prebuilt Third-Party Dependencies

- **Instrumented Targets:** All JonakiPlayer first-party source targets (`JonakiPlayerCore`, `JonakiPlayerUI`, and all 18+ test targets) are compiled with full sanitizer instrumentation.
- **Uninstrumented Dependencies:** Prebuilt dynamic libraries (`Qt6Core.dll` / `libQt6Core.so`, `libmpv-2`, `libavcodec`, OpenGL ICD drivers) are **uninstrumented**.
- **Interception Boundary Defense:** Prebuilt shared libraries allocating memory internally (e.g. Qt font engine caches, Mesa/GPU driver scratch allocations) can trigger false positives in LeakSanitizer.
- **Strict Suppression Policy (No Indiscriminate Wildcards):**
  - Suppressions are maintained in dedicated, version-controlled files: `tests/sanitizers/lsan.supp`, `tsan.supp`, and `ubsan.supp`.
  - Every suppression entry must document:
    1. Third-party component identifier and upstream bug/behavior reference.
    2. Specific rationale establishing why JonakiPlayer code cannot prevent the allocation.
    3. Strictly scoped caller or symbol regex (e.g. `leak:^QGuiApplicationPrivate::createPlatformIntegration$`, never `leak:*` or `leak:*Qt*`).

---

## 3. Wave Breakdown & Technical Specifications

```mermaid
flowchart TD
    W91["Wave 9.1:\nThread Safety & Deterministic\nTeardown Protocol"] --> W92["Wave 9.2:\nCorrupted Media Resilience &\nHardware Decoder Fallback"]
    W91 --> W93["Wave 9.3:\nEmpirical Performance Baselines,\nA/V Sync & Soak Testing"]
    W92 --> W94["Wave 9.4:\nTwo-Level Linux Validation:\nCI & Native Runtime"]
    W93 --> W94
    W94 --> W95["Wave 9.5:\nSubsystem Edge-Case Stress\n& Final Hardening Report"]
```

---

### Wave 9.1: Thread Safety & Deterministic Teardown Protocol

**Goal:** Guarantee 100% deadlock-free shutdown and provably safe object lifetimes across all threads, without resorting to detached worker threads or unsafe resource destruction upon timeout.

#### 1. Detailed Shutdown Invariants across All Subsystems
To prevent use-after-free, dangling callbacks, or crashes on exit, the shutdown protocol enforces the following sequential invariants:

```
[Window Close / Exit Triggered]
  │
  ▼ (Phase 1: Ingestion & Capture Freeze)
Cancel Async Capture Tasks ──► Bounded Telemetry Wait (CV ≤ 500ms) ──► Join Capture Worker Threads
  │ (Workers guaranteed stopped; capture buffers safely reclaimed)
  ▼ (Phase 2: Playback Decoupling)
Unbind mpv Wakeup & Render Callbacks (set nullptr) ──► Issue mpv_command_string("stop")
  │ (Decoders halted; no new frame or event callbacks scheduled)
  ▼ (Phase 3: Render Context Teardown)
Acquire OpenGL Context (makeCurrent()) ──► mpv_render_context_free() ──► Release Context (doneCurrent())
  │ (FBO and GPU textures freed while OpenGL context is valid and active)
  ▼ (Phase 4: Engine Event Loop Join)
Signal m_running=false ──► mpv_wakeup(m_mpv) ──► m_eventThread.join()
  │ (mpv event thread guaranteed terminated; no further state events emitted)
  ▼ (Phase 5: Native Handle Termination)
Reset ab-loop properties ──► mpv_terminate_destroy(m_mpv) ──► m_mpv = nullptr
  │ (Core mpv instance destroyed safely with zero references remaining)
  ▼ (Phase 6: UI Subsystems & State Storage)
Flush MediaInfo.sdb ──► Serialize jonaki_settings.ini ──► Destroy Child Qt Widgets (Reverse Tree Order)
```

#### 2. Non-Destructive Timeout Semantics & Thread Safety
- **No Detached Owning Threads:** No thread accessing shared engine, buffer, or UI pointers may be detached (`thread.detach()`). Every worker thread must be joinable and explicitly joined.
- **Diagnostic Telemetry vs Resource Lifetime:**
  - A condition-variable wait (e.g. 500 ms) during worker cancellation is strictly a **telemetry diagnostic gate**, not an authorization to free memory.
  - If a worker thread fails to complete within 500 ms, the system logs a high-severity diagnostic alert:
    `[SHUTDOWN-TIMEOUT] Worker thread [TID] failed to acknowledge cancellation within 500ms. Active Op: FrameCapture. Awaiting thread join...`
  - The shutdown sequence **MUST NOT** destroy or invalidate buffers, handles, or contexts while the worker thread is running. It must continue waiting for the join.
  - If a worker thread remains unjoined after an extended timeout threshold (e.g. 3000 ms), indicating an unrecoverable deadlock in a third-party driver or decoder, the process must emit a stack dump and cleanly panic via `std::terminate()` or `abort()`, rather than corrupting memory through premature deallocation.
- **Reconciliation with 1.0s Process Termination Target:**
  - Under normal conditions, each shutdown phase executes cooperatively in $< 50\text{ ms}$, with total teardown completing well within the provisional 1.0-second end-to-end process termination target.
  - The 1.0-second target is a black-box system metric (from `closeEvent` to process exit code 0) verifying that the healthy cooperative path has zero unnecessary sleeps, polling delays, or blocking socket timeouts.

---

### Wave 9.2: Corrupted, Fuzzed & Malformed Media Resilience & Hardware Decoder Fallback

**Goal:** Ensure the player handles completely broken, fuzzed, truncated, or invalid inputs with clean error dialogs/logs and immediate recovery to idle state, with zero crashes; and thoroughly verify hardware-decoder fallback behavior.

#### 1. Hardware Decoder Fallback Testing & `hwdec-current` State Verification
Review of `libmpv 2.6.0` documentation confirms that decoding state must be tracked through documented properties rather than assuming `hwdec=auto-safe` handles every scenario autonomously. The test harness distinguishes five distinct decoder states:

1. **Requested Decoder Mode (`hwdec`):** The configured option (`"auto-safe"`, `"d3d11va"`, `"vaapi"`, `"nvdec"`, or `"no"`).
2. **Active Decoder (`hwdec-current`):** The read-only property returning the active decoder string (e.g. `"d3d11va"`, `"vaapi"`, or `"no"` when software decoding is active).
3. **Initialization Failure:** Occurs when the requested hardware backend cannot be instantiated at media load time (e.g. codec unsupported by GPU or driver missing). `hwdec-current` immediately reports `"no"`; playback proceeds seamlessly in software without user-facing disruption.
4. **Runtime Hardware Decoding Failure:** Occurs mid-playback (e.g. GPU device loss, driver crash, or bitstream corruption triggering decoder stall). libmpv's native fallback transitions `hwdec-current` from the hardware backend to `"no"`.
5. **Software Fallback State:** Playback continues via CPU decoders (`avcodec`) while `hwdec-current == "no"`.

**Testing Protocol:**
- Avoid implementing custom redundant fallback logic: verify that JonakiPlayer's integration relies on libmpv's native fallback mechanisms while correctly observing and reflecting `hwdec-current`.
- *Test Case 1 (Explicit Software Decoding):* Configure `hwdec=no`. Load standard video. Assert `hwdec-current == "no"` and frames render cleanly.
- *Test Case 2 (Hardware Activation):* Configure `hwdec=auto-safe` (or `d3d11va` / `vaapi` on supported test bench). Assert `hwdec-current != "no"` during playback.
- *Test Case 3 (Invalid Backend Resilience):* Request non-existent backend `hwdec=invalid_dummy_backend`. Assert `hwdec-current` falls back to `"no"`, player does not crash, and software decoding succeeds.
- *Test Case 4 (Mid-Stream Corrupted Bitstream Fallback):* Feed synthetic bitstream containing corrupt NAL units mid-stream. Assert player either recovers in software (`hwdec-current == "no"`) or cleanly transitions to `PlaybackState::Stopped` with an error event, without freezing the GUI.

#### 2. Clean-Room Synthetic Corrupted Media Fixtures
- Develop `tools/generate_fuzzed_media.py` producing clean-room synthetic test assets:
  - *Truncated Containers:* Valid MP4, MKV, and AVI files truncated at 5%, 25%, 50%, and 90% of total length.
  - *Damaged Headers:* Bit-flipped container headers (`ftyp`, `moov`, `EBML`, `RIFF`) and corrupt index tables.
  - *Zero-Byte & Degenerate Files:* 0-byte file, 1-byte file, 1MB file filled with pure zero-bytes.
  - *Vanishing Media:* Media file locked or deleted immediately after file open.
- Network stream fault injection: HTTP 404, HTTP 500, dropped TCP sockets mid-chunk, invalid/expired TLS certificates.
- Malformed subtitle resilience: Invalid UTF-8/UTF-16 encodings, truncated ASS style blocks, negative/overlapping timestamp spans.

---

### Wave 9.3: Long-Duration Playback, Empirical Performance Baselines & A/V Synchronization

**Goal:** Establish a rigorous, baseline-driven performance methodology, verify continuous playback stability over multi-hour soak runs, and validate A/V synchronization using documented libmpv properties.

#### 1. Baseline-Driven Performance Methodology & Statistical Protocol

> [!IMPORTANT]
> Numerical performance thresholds (memory variance, process termination, A/V sync, playlist load time) in the acceptance matrix are **Provisional Engineering Targets**. They will be calibrated and converted to mandatory acceptance criteria only after baseline measurements are established on reference hardware.

1. **Reference Configurations:**
   - *Benchmark Hardware Bench (Windows):* Intel Core i5-4200U (2 cores, 4 threads @ 1.60 GHz), 8 GB DDR3 RAM, Intel HD Graphics 4400 (D3D11VA / DXVA2), SATA SSD, Windows 10 Pro 64-bit.
   - *Automated CI Environment (Linux):* GitHub Actions standard Linux runner (`ubuntu-22.04`), 2-core vCPU, 7 GB RAM.
   - *Toolchain:* MSYS2 UCRT64 GCC 16.2.0 (Windows); GCC 12+ / Clang 15+ (Linux).
2. **Measurement Tools & APIs:**
   - Windows: `GetProcessMemoryInfo` (WorkingSetSize, PrivateUsage/CommitCharge), `GetProcessTimes` (Kernel & User CPU time), `std::chrono::steady_clock` for wall-clock elapsed time.
   - Linux: `/proc/self/statm` (Resident Pages, Shared Pages), `getrusage(RUSAGE_SELF, ...)`, `clock_gettime(CLOCK_MONOTONIC)`.
3. **Sampling Intervals & Warm-Up Periods:**
   - CPU & Memory Sampling: Sampled every 1.0 second during short benchmarks; sampled every 30 seconds during long soak runs.
   - A/V Sync Sampling: Sampled every 250 ms directly from mpv properties.
   - Warm-Up Protocol: Discard the first 5.0 seconds of playback after play, unpause, or seek to eliminate transient pipeline buffering and font engine initialization spikes.
4. **Repeated-Run Methodology & Statistical Reporting:**
   - Every benchmark must execute $N \ge 5$ independent repeated trials.
   - For every measured metric, report:
     $$\text{Mean } (\mu), \quad \text{Standard Deviation } (\sigma), \quad \text{Median } (p_{50}), \quad 95\text{th Percentile } (p_{95}), \quad 99\text{th Percentile } (p_{99}), \quad \text{Peak } (\text{Max})$$
5. **Baseline Establishment & Regression Governance:**
   - Baseline measurements ($B_0$) are recorded across three standardized reference states:
     - State 1: **Idle Baseline** (MainWindow visible, OpenGL FBO surface active, 0 media loaded).
     - State 2: **1080p H.264 Baseline** (1920×1080 @ 30fps clip, hardware decoding).
     - State 3: **4K HEVC Baseline** (3840×2160 @ 60fps clip, hardware decoding).
   - A build passes regression testing when:
     $$\text{Metric}_{p_{95}} \le B_0 \times (1 + \epsilon) + \text{margin}$$
     where $\epsilon$ represents the documented tolerance derived from the baseline variance.

#### 2. A/V Synchronization Verification Protocol
A/V synchronization must be measured using libmpv's documented properties rather than inferred externally:

- **Properties Sampled:**
  - `avsync` (double, seconds): The current synchronization offset between audio and video presentation timestamps. Positive values indicate audio leads video; negative values indicate audio lags video.
  - `total-avsync-change` (double, seconds): The cumulative A/V sync correction performed by mpv's internal resampler/frame-dropper.
  - `audio-pts` and `video-pts` (double, seconds): Current presentation timestamps.
- **Measurement Protocol & Transient Handling:**
  - *Sampling Rate:* Sampled every 250 ms during continuous playback.
  - *Warm-Up Masking:* Samples within the first 5.0 seconds of playback initiation are masked.
  - *Seek & Stream Transition Handling:* Upon seek, track switch, or file loop, enter a 3.0-second transient suppression window where samples are discarded while buffers refill.
  - *Intentional Audio Delay Handling:* If the user configures an intentional audio delay (`Shift + <` / `Shift + >`, stored in mpv option `audio-delay`), libmpv's `avsync` property reflects synchronization relative to that target offset. The test harness accounts for the configured delay:
    $$\Delta_{\text{sync}} = \lvert \text{avsync} \rvert \le \text{Provisional Target (15 ms)}$$
  - *Missing / Non-Applicable Streams:* For audio-only media (MP3/FLAC) or video-only media (silent MP4/GIF), `avsync` returns `MPV_ERROR_PROPERTY_UNAVAILABLE` or `NaN`. The test harness explicitly records `N/A - Single Stream` rather than flagging an error.
- **Distinction of Sync Domains:**
  - *Internal Playback-Clock Synchronization:* Measured by `avsync` inside `libmpv` (matching audio samples to video display frames).
  - *Physical Audio-Device Output Latency:* Device buffer latency introduced by Windows WASAPI or Linux PipeWire. Document that unit and soak tests measure internal synchronization; physical output latency depends on OS audio buffer configurations.

#### 3. Continuous Soak Testing (2h Standard, 12h Extended)
- **Strict Decoupling:** Soak testing (`tools/run_soak_test.py`) is completely decoupled from ordinary CTest. CTest runs fast (< 120s total).
- **Leak Detection Criterion:** After the initial 5-minute warm-up, the linear regression slope of memory over time $d(\text{RAM})/dt$ must be asymptotically zero ($O(1)$ flat plateau), proving zero unmanaged memory accumulation ($O(t)$).
- **Provisional Stability Target:** Zero playback stalls, zero crashes, and audio/video sync maintained throughout the soak duration.

---

### Wave 9.4: Two-Level Linux Validation Strategy

**Goal:** Ensure complete, verified cross-platform compatibility through a two-level validation structure combining automated headless CI and native desktop runtime testing.

```mermaid
flowchart TD
    subgraph L1 ["Level 1: Automated Headless CI (GitHub Actions)"]
        CI_Build["Clean CMake & Ninja Build\n(Ubuntu 22.04 / 24.04, GCC & Clang)"]
        CI_CTest["Headless CTest Suite\n(QT_QPA_PLATFORM=offscreen)"]
        CI_UBSan["UBSan Matrix Job\n(-fsanitize=undefined)"]
        CI_ASan["ASan + LSan Matrix Job\n(-fsanitize=address)"]
        CI_TSan["TSan Matrix Job\n(-fsanitize=thread)"]
        CI_Build --> CI_CTest
        CI_Build --> CI_UBSan
        CI_Build --> CI_ASan
        CI_Build --> CI_TSan
    end

    subgraph L2 ["Level 2: Native Linux Desktop Runtime Validation"]
        L2_Display["Display Servers:\nWayland (GNOME/KDE) & X11"]
        L2_Audio["Audio Sinks:\nPipeWire (Native) & PulseAudio"]
        L2_HW["Hardware Decoders:\nVAAPI (Mesa/Intel/AMD) & NVDEC"]
        L2_UI["Interactive Verification:\nFrameless Resizing, Dragging,\nShortcuts & DPI Scaling"]
    end
```

#### Level 1 — Automated Headless CI (GitHub Actions)
- **Workflow Specification:** `.github/workflows/linux-ci.yml`.
- **Environment:** Ubuntu 22.04 LTS and Ubuntu 24.04 LTS runners.
- **System Dependencies:** `build-essential`, `cmake`, `ninja-build`, `qt6-base-dev`, `qt6-svg-dev`, `libmpv-dev`, `libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`, `zlib1g-dev`, `libgl1-mesa-dev`, `libxkbcommon-dev`, `libasound2-dev`.
- **Headless Execution:** `export QT_QPA_PLATFORM=offscreen`.
- **Matrix Build Jobs:**
  1. *Release Build Job:* Clean compilation with GCC 12/13 and Clang 15/16; full 18-target CTest execution.
  2. *UBSan Build Job:* `-fsanitize=undefined` build; verifies 0 undefined behavior diagnostics.
  3. *ASan + LSan Build Job:* `-fsanitize=address` build with `LSAN_OPTIONS=detect_leaks=1`; verifies 0 memory leaks or memory safety violations using `tests/sanitizers/lsan.supp`.
  4. *TSan Build Job:* `-fsanitize=thread` build; verifies 0 cross-thread data race reports between Qt, mpv, and audio callbacks using `tests/sanitizers/tsan.supp`.

#### Level 2 — Native Linux Desktop Runtime Validation
Executed on an interactive physical or VM desktop installation:
- **Display Server Compatibility:**
  - *Wayland Session:* GNOME Shell (Mutter) and KDE Plasma (KWin) under Wayland. Verify frameless windowing, mouse cursor auto-hiding, and hotkey dispatching via Qt 6 `wayland-client`.
  - *X11 Session:* Xorg desktop. Verify window resize handles, border snapping, and fullscreen geometry.
- **Audio Subsystem Routing:**
  - *PipeWire:* Direct PipeWire audio output verification via `libmpv`. Test device switching (speakers to headphones) without audio freeze.
  - *PulseAudio:* Legacy PulseAudio compatibility fallback.
- **Hardware Acceleration:**
  - Verify VAAPI acceleration on Intel/AMD GPUs (`hwdec-current == "vaapi"`).
- **Interactive Checklist:**
  - Verify 100%, 125%, 150% fractional scaling on Wayland.
  - Verify title bar drag, minimize/maximize/restore, and custom context menu rendering.

---

### Wave 9.5: Subsystem Edge-Case Hardening & Regression Suite Expansion

**Goal:** Stress-test system boundaries across all user-facing subsystems under high-frequency interaction.

- **Task 9.5.1 — Subsystem Edge-Case Stress Testing**
  - *Playlist Scaling (10,000 Items):* Stress-test `PlaylistModel` with 10,000 synthetic items. Verify virtualized rendering, batch insertion, rapid sorting, and instant search filtering without GUI hitching. *(Provisional target: load time $\le 1.5\text{ s}$; to be converted to baseline-relative target post-measurement).*
  - *Subtitle Track Thrashing:* Rapidly switch subtitle tracks 50 times in 5 seconds during playback; verify zero thread deadlocks or memory corruption.
  - *Live Theme Switching Stress:* Rapidly switch between `default_dark`, `classic_navy`, and `clean_light` 30 times during active 4K video playback with subtitles active; assert zero frame drops, decoder resets, or texture artifacts.
  - *High-Frequency Scrubbing:* Automate rapid seek scrubbing (100 seeks/minute) across timeline seekbar; assert decoder recovers smoothly without audio pop or deadlock.
  - *Extreme Window Resizing:* Thrash window size from minimum (300×160) to 4K resolution (3840×2160) and fullscreen; assert zero layout breakage or OpenGL FBO allocation failure.

- **Task 9.5.2 — Final Stability Verification & Report**
  - Compile comprehensive Milestone M9 Completion Report documenting:
    - Benchmark baselines and soak test memory curves.
    - Sanitizer audit results (UBSan on Windows; ASan, UBSan, TSan on Linux).
    - Corrupted media test results.
    - Linux platform validation evidence (Level 1 CI logs and Level 2 desktop evidence).
  - Update `docs/feature-parity/feature-matrix.md` and `ROADMAP.md`.

---

## 4. Technical Acceptance Criteria

The acceptance framework strictly separates **Mandatory Invariant Criteria** (which must be 100% satisfied) from **Provisional Performance Targets** (which are calibrated against empirical baseline measurements):

### 4.1 Mandatory Invariant Acceptance Criteria

| ID | Criterion | Verification Method | Acceptance Standard |
|---|---|---|---|
| **M9-INV-01** | **Deterministic Safe Teardown** | 50 rapid open/close cycles during active media playback & frame capture | 100% clean exits, 0 hangs, 0 use-after-free, all worker threads safely joined prior to resource destruction. |
| **M9-INV-02** | **Undefined Behavior Free** | Full CTest suite compiled under `Preset-UBSan` (`-fsanitize=undefined`) | 0 UBSan diagnostics across all targets on Windows and Linux. |
| **M9-INV-03** | **Memory Safety & Leak-Free (Linux CI)** | Full CTest suite compiled under `Preset-ASan` (`-fsanitize=address`) | 0 memory safety violations (buffer overflow, use-after-free) and 0 unsuppressed memory leaks. |
| **M9-INV-04** | **Thread Safety (Linux CI)** | Full CTest suite compiled under `Preset-TSan` (`-fsanitize=thread`) | 0 unsuppressed data race reports between GUI, mpv event thread, and audio callbacks. |
| **M9-INV-05** | **Corrupted Media Resilience** | `CorruptedMediaTest` suite (truncated, bit-flipped, zero-byte assets) | 100% graceful handling; 0 crashes, 0 unhandled exceptions, player resets to idle/stopped. |
| **M9-INV-06** | **Hardware Decoder Fallback** | Automated decoder state test with corrupted bitstreams & invalid profiles | `hwdec-current` transitions to `"no"` without crashing; software playback resumes. |
| **M9-INV-07** | **Linux CI Verification** | Level 1 GitHub Actions automated CI workflow | 100% of headless CTest targets pass on Ubuntu 22.04 / 24.04 under GCC and Clang. |
| **M9-INV-08** | **Native Linux Runtime Validation** | Level 2 interactive desktop session checklist | Successful execution on Wayland/X11 with PipeWire and VAAPI. |

### 4.2 Provisional Performance Targets (Subject to Baseline Calibration)

> [!NOTE]
> These numerical values represent initial engineering targets. In Task 9.3.1, baseline values ($B_0$) will be measured on reference hardware across repeated trials ($N \ge 5$). Final criteria will be formally locked as $\text{Metric}_{p_{95}} \le B_0 \times (1 + \epsilon)$.

| ID | Metric | Provisional Target | Baseline Calibration Protocol |
|---|---|---|---|
| **M9-PRF-01** | **Process Termination Time** | $p_{95} \le 1.0\text{ s}$ | Measured end-to-end from `WM_CLOSE` to exit code 0 across 20 trials. |
| **M9-PRF-02** | **Memory Growth Plateau (Soak)** | $d(\text{RAM})/dt \approx 0$ ($< 5\%$ variance post-warmup) | 2-hour continuous soak test; private commit charge sampled every 30s after 5-min warm-up. |
| **M9-PRF-03** | **A/V Sync Offset** | $p_{95} \lvert \text{avsync} \rvert \le 15\text{ ms}$ | Sampled every 250ms during 1080p playback (excluding 5s warm-up and 3s post-seek transients). |
| **M9-PRF-04** | **Playlist Scaling (10k items)** | Load time $p_{95} \le 1.5\text{ s}$ | Measured across 5 repeated cold and warm loads of a 10,000-item synthetic playlist. |

---

## 5. Risk Register & Mitigation Strategies

| Risk ID | Risk Description | Severity | Probability | Mitigation Strategy |
|---|---|---|---|---|
| **R-M9-01** | **Toolchain Sanitizer Asymmetry:** Windows MinGW-w64 GCC lacks native TSan support and has partial runtime DLL interception for ASan. | Medium | High | **Decoupled Architecture:** Enforce UBSan and Win32 heap profiling on Windows MSYS2. Execute native TSan and ASan+LSan on Linux CI and native Linux environments. |
| **R-M9-02** | **Soak Test Execution Time:** Multi-hour soak runs can block rapid developer feedback. | Medium | Medium | Strictly isolate multi-hour soak tests (`tools/run_soak_test.py`) from standard CTest. Standard CTest runs in $< 120\text{ s}$. |
| **R-M9-03** | **Hardware Decoder Instability Under Corrupt Media:** Specific GPU drivers may hang when encountering malformed bitstreams. | High | Medium | Rely on libmpv's documented `hwdec-software-fallback` behavior; verify that `hwdec-current` transitions to `"no"` and software decoding takes over cleanly. |
| **R-M9-04** | **Uninstrumented Library False Positives:** Qt6 and Mesa allocations triggering false leak alarms in LSan. | Medium | High | Maintain strictly scoped suppression regexes in `tests/sanitizers/lsan.supp` with documented upstream justifications; no blanket wildcards permitted. |

---

## 6. Decisions Requiring User Approval Prior to Implementation

1. **Authorization for Milestone M9:** Formal approval of this refined implementation plan to unlock Milestone M9 and authorize Wave 9.1 execution.
2. **Linux Level 2 Testing Preference:** Preferred environment for executing Level 2 Native Desktop Runtime validation:
   - *Option A:* Local physical Linux workstation / dual-boot machine.
   - *Option B:* Local VM (VMware / VirtualBox) or WSL2 with WSLg graphics support.
3. **Soak Test Duration Standard:** Confirm acceptance of 2 hours continuous playback for automated standard soak testing, with an optional 12-hour overnight extended test.

---

*Planning Lock is active. In accordance with project instructions, no M9 implementation code has been written. Awaiting your explicit authorization to begin Milestone M9.*
