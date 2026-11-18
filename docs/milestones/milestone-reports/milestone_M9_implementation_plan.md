# Milestone M9 Implementation Plan: Stability, Performance & Hardening

> **Milestone:** M9 — Stability, Performance & Hardening  
> **Status:** PLANNING LOCKED — AUDITED & REFINED SPECIFICATION (Awaiting Implementation Authorization)  
> **Date:** November 18, 2026  
> **Architecture Reference:** [`PROJECT_CONTEXT.md`](file:///f:/Projects/JonakiPlayer/PROJECT_CONTEXT.md), [`ROADMAP.md`](file:///f:/Projects/JonakiPlayer/ROADMAP.md)  
> **Planning Rule:** Implementation for Wave 9.1 will NOT begin until this plan is formally authorized by the user.  

---

## 1. Executive Summary & Objectives

Milestone M9 transitions **JonakiPlayer** from a feature-complete reimplementation of PotPlayer to an exceptionally robust, hardened, production-grade media player. Milestones M0 through M8 established core playback, frameless UI, playlist drawer, subtitle engine, audio/video filters, network streaming, async frame capture, and a unified clean-room skin and JSON theme engine (passing 18/18 CTest targets, 100%).

Milestone M9 is structured into five focused waves:
- **Wave 9.1 — Thread Safety & Deterministic Teardown:** Provably safe multi-threaded teardown using asynchronous libmpv commands (`mpv_command_async`), non-destructive timeout semantics, diagnostic crash dumping on hang, and separated sanitizer build configurations.
- **Wave 9.2 — Corrupted & Malformed Media Resilience:** Hardening decoders, demuxers, and parsers against truncated containers, damaged headers, zero-byte inputs, and dropped streaming sockets; and rigorous hardware-decoder fallback testing using `hwdec-current`.
- **Wave 9.3 — Long-Duration Playback & Performance Baselines:** Establishing empirical performance baselines on reference hardware (with 4K HEVC explicitly software-bound on Haswell), multi-run statistical benchmarking (distinguishing run-level vs time-series distributions), rigorous A/V synchronization verification using libmpv's documented properties (`avsync`, `total-avsync-change`), and continuous soak testing decoupled from standard CTest.
- **Wave 9.4 — Linux Build Validation & Cross-Platform CI:** Two-level Linux validation comprising Level 1 (automated GitHub Actions CI with GCC/Clang, headless CTest, and Linux sanitizers) and Level 2 (native desktop runtime session on Debian KDE Wayland/X11 with PipeWire/PulseAudio and VAAPI hardware capability gating).
- **Wave 9.5 — Subsystem Edge-Case Hardening:** Stress-testing playlist scaling (10,000 items), rapid subtitle track cycling, live theme switching stress, and high-frequency seek scrubbing.

---

## 2. Operating System & Reference Hardware Benchmark Matrix

### 2.1 Operating System Classification Matrix
To ensure accuracy, the operating system support policy is divided into three distinct classifications:

| Operating System | Intended Compatibility Target | Currently Serviced OS Release Status | Actually Verified Project Environment |
|---|---|---|---|
| **Windows 10 (64-bit)** | Yes (Desktop multimedia target) | **Legacy / End of Servicing:** Home/Pro 22H2 reached Microsoft end of servicing (October 2025); Enterprise/IoT LTSC maintains support. Retained as an intentional compatibility target. | **Verified:** Windows 10 Pro 64-bit (Version 22H2 / Build 19045) on reference test bench Machine A. |
| **Windows 11 (64-bit)** | Yes (Primary modern target) | **Active Servicing:** Version 23H2 (serviced through November 2025) and Version 24H2 (serviced through November 2026). Validated for modern D3D11/12 presentation and HDR. | **Scheduled for M9/M10:** Validation on physical Windows 11 23H2/24H2 desktop machines. |
| **Linux (Wayland)** | Yes (First-class desktop target) | **Active Servicing:** Debian 12 (Bookworm), Ubuntu 22.04 LTS, Ubuntu 24.04 LTS, Fedora 40+ (Note: Fedora 39 reached EOL November 2024 and is excluded). | **Targeted for Wave 9.4:** Debian KDE Plasma (Wayland) as primary Level 2 native validation target. *(Not claimed as verified until tests pass).* |
| **Linux (X11)** | Yes (Fallback desktop session) | Active on major distributions alongside Wayland. | **Targeted for Wave 9.4:** Secondary Level 2 desktop session where available. *(Not claimed as verified until tests pass).* |

### 2.2 Reference Hardware Configurations & Benchmark Matrix

> [!CAUTION]
> **Silicon Capability Boundary:** The reference test bench GPU (Intel HD Graphics 4400, Haswell 4th-Gen) **does not possess hardware HEVC decoding capabilities**. Hardware-accelerated HEVC decoding was introduced by Intel in 6th-Generation (Skylake, hybrid) and 7th-Generation (Kaby Lake, fixed-function Main/Main10) Core processors.

To ensure empirical integrity, benchmark testing is strictly divided between the existing reference machine and a separate HEVC hardware-capable environment:

| Benchmark Machine | System Specifications | Test Benchmark State | Decode Mode & Codec | Expected `hwdec-current` | Measurement Intent |
|---|---|---|---|---|---|
| **Machine A (Reference Bench)** | Intel Core i5-4200U (2C/4T @ 1.60 GHz), Intel HD Graphics 4400 (Direct3D 11.1), 8 GB DDR3, SATA SSD, Windows 10 Pro 64-bit | **State 1: Idle Baseline** | N/A (0 media loaded) | N/A | Measures idle GUI and OpenGL FBO surface overhead. |
| **Machine A (Reference Bench)** | *Same as above* | **State 2: 1080p H.264 Baseline** | Hardware Accelerated (H.264 High@L4.1, 1080p @ 30fps, 8-bit YUV 4:2:0) | `"d3d11va"` or `"dxva2"` | Verifies hardware decoding on supported Haswell silicon. |
| **Machine A (Reference Bench)** | *Same as above* | **State 3: HEVC Software Stress Test** | **Explicitly CPU Software Decoding** (HEVC Main/Main10, 1080p & 4K, 8/10-bit) | **`"no"` (Software)** | **Software stress test:** Measures CPU thread saturation, thermal stability, and frame-drop behavior under high-load software decoding. **Never claimed as hardware accelerated.** |
| **Machine B (HEVC-Capable Bench)** | Dedicated physical machine / self-hosted GPU runner with fixed-function HEVC hardware decoding (e.g. Intel 7th-Gen+ Kaby Lake / AMD Zen2+ / NVIDIA Ampere/Turing GPU). *(Standard cloud CI runners have virtualized llvmpipe GPUs and cannot be used for this benchmark).* | **State 4: 4K HEVC Hardware Baseline** | Hardware Accelerated (HEVC Main10@L5.1, 3840×2160 @ 60fps, 10-bit YUV 4:2:0) | `"d3d11va"`, `"nvdec"`, or `"vaapi"` | Verifies 4K HEVC hardware acceleration on silicon with genuine fixed-function HEVC decoders. |

### 2.3 Asset Metadata Logging Mandate
For every benchmark run, the test harness must record and log:
1. Container format (`.mp4`, `.mkv`, `.ts`).
2. Video codec, profile, and level (e.g. `H.264 High@L4.1`, `HEVC Main10@L5.1`).
3. Bit depth (8-bit vs. 10-bit) and chroma subsampling (`yuv420p` vs. `yuv420p10le`).
4. Resolution ($W \times H$) and frame rate (e.g. 23.976, 29.97, 60.0 fps).
5. Average and peak bitrate (Mbps).
6. Audio codec, channel layout, and sample rate.
7. Active GPU model, PCI device ID, and driver version.
8. Active decoder reported by `hwdec-current`. **Rule: If `hwdec-current == "no"`, the run must be cataloged as software decoding.**

---

## 3. Toolchain Sanitizer & Concurrency Architecture

### 3.1 Sanitizer Configuration Separation & Scope Matrix

> [!IMPORTANT]
> **Sanitizer Scope Clarification:**
> - **ASan (AddressSanitizer):** Detects supported memory access violations (buffer overflows, use-after-free, double-free).
> - **LSan (LeakSanitizer):** Detects supported memory leaks (unreachable heap allocations).
> - **UBSan (UndefinedBehaviorSanitizer):** Detects undefined behavior (signed overflow, null dereferences, alignment faults).
> - **TSan (ThreadSanitizer):** Detects data races (unsynchronized concurrent memory access with at least one write). **TSan does NOT prove deadlock-free execution.** Deadlock prevention requires explicit watchdog timers, lock-order hierarchy analysis, and thread-lifecycle assertions.
> - **Mutual Exclusivity:** TSan and ASan/LSan use conflicting shadow memory mappings and **must never be combined** in the same binary.

| Build Configuration | Flags & Options | Supported Toolchains | Platform Scope | Detection Focus |
|---|---|---|---|---|
| **`Preset-UBSan`** | `-fsanitize=undefined -fno-omit-frame-pointer` | MSYS2 UCRT64 GCC 16.2.0, Linux GCC 12+, Clang 15+ | Windows & Linux (CTest & CI) | Undefined behavior: integer overflows, null-pointer dereferences, type alignment faults, out-of-bounds shifts. |
| **`Preset-ASan`** (with LSan) | `-fsanitize=address -fno-omit-frame-pointer` (with `LSAN_OPTIONS=detect_leaks=1`) | Linux GCC 12+, Linux Clang 15+ (Primary); Windows MSYS2 GCC (Diagnostic) | **Linux CI (Mandatory Gate)**; Windows developer diagnostic | Memory safety: heap buffer overflows, use-after-free, stack/global out-of-bounds, heap memory leaks. |
| **`Preset-TSan`** | `-fsanitize=thread -fno-omit-frame-pointer` | Linux GCC 12+, Linux Clang 15+ | **Linux CI & Native Linux Only** (*Unsupported on Windows MinGW GCC*) | Concurrency: cross-thread data races between GUI, mpv event thread, and audio callbacks. |
| **`Win32-HeapProfile`** | Win32 Heap Diagnostics / CRT Memory Tracking | MSYS2 UCRT64 GCC 16.2.0 | Windows 10/11 Bench | Memory tracking: process commit charge, Resident Set Size (RSS), Win32 handle leaks, heap allocation growth slope. |

### 3.2 Compiler-Specific UBSan Suppressions & Dependency Boundaries
- **Uninstrumented Prebuilt Libraries:** Prebuilt dynamic libraries (`Qt6Core`, `libmpv-2`, `libavcodec`, OpenGL ICD drivers) are uninstrumented and can trigger false positive leak or alignment reports.
- **Compiler-Specific Suppression Handling:**
  - *Clang:* Configured via runtime environment variable `UBSAN_OPTIONS=suppressions=tests/sanitizers/ubsan_clang.supp`.
  - *GCC:* Configured via compile-time flag `-fsanitize-ignorelist=tests/sanitizers/ubsan_gcc_ignorelist.txt` or version-appropriate runtime options.
- **Suppression Scoping Rule:** Every suppression entry must document:
  1. Upstream third-party component identifier.
  2. Concrete defect rationale establishing why application code cannot prevent the allocation or construct.
  3. Strictly scoped caller or symbol regex (e.g. `leak:^QGuiApplicationPrivate::createPlatformIntegration$`). **No blanket wildcards (`*` or `*Qt*`) are permitted.**

---

## 4. Libmpv Property Inventory & Telemetry Specification

To ensure runtime reliability, properties and events are audited against the bundled `libmpv 2.6.0` installation:

### 4.1 Documented Property Inventory
| Property Name | Data Type | Units | Expected Behavior | Dynamics during Seeks & Transitions | Behavior When Stream Absent |
|---|---|---|---|---|---|
| **`avsync`** | `double` (`MPV_FORMAT_DOUBLE`) | Seconds | Signed A/V presentation timestamp desync ($\text{PTS}_{\text{audio}} - \text{PTS}_{\text{video}}$). Fluctuates near $0.0\text{ s}$ on synchronized media. | Fluctuate/Invalid during seek and for initial 3.0s transient window post-seek. | Returns `MPV_ERROR_PROPERTY_UNAVAILABLE` or `NaN` on single-stream files (audio-only or silent video). |
| **`total-avsync-change`** | `double` (`MPV_FORMAT_DOUBLE`) | Seconds | Cumulative sync adjustments applied by audio resampler or video dropper. Should remain near $0.0\text{ s}$ without frame drops. | Resets or increments upon clock discontinuities. | Available when audio track is active; 0.0 or unavailable on video-only. |
| **`audio-pts`** | `double` (`MPV_FORMAT_DOUBLE`) | Seconds | Current presentation timestamp of active audio stream. Monotonically increases during playback. | Resets to seek target position; invalid while audio buffer refills. | Returns `MPV_ERROR_PROPERTY_UNAVAILABLE` when no audio stream exists. |
| **`time-pos`** | `double` (`MPV_FORMAT_DOUBLE`) | Seconds | Primary playback position (represents video presentation time when video is present). | Immediately updates to seek destination. | Available for all playable media with a timeline. |
| **`hwdec-current`** | `string` (`MPV_FORMAT_STRING`) | String identifier | Returns active hardware decoder (e.g. `"d3d11va"`, `"vaapi"`, `"nvdec"`) or `"no"` for software decoding. | May be **unavailable** before a decoder loads or on video-free media. `"no"` explicitly represents active software decoding. | Returns `MPV_ERROR_PROPERTY_UNAVAILABLE` when no video decoder is instantiated. |

> [!WARNING]
> The property `video-pts` is **not present** in the upstream libmpv property reference and must not be used. Presentation time is determined via `time-pos` for video and `audio-pts` for audio. All properties must be verified at runtime using `mpv_get_property()`.

### 4.2 Frame-Drop Telemetry Specification
Frame-drop analysis requires inspecting three distinct, documented telemetry properties alongside decoder configuration:
1. **`frame-drop-count` (`int64`):** Total cumulative frames dropped across all stages (decoder and VO). Available during active video playback.
2. **`decoder-frame-drop-count` (`int64`):** Cumulative frames dropped specifically inside `libavcodec` because decoding throughput cannot keep up with real-time video presentation.
3. **`vo-delayed-frame-count` (`int64`):** Cumulative frames that arrived late at the video output presentation loop (e.g. GPU swap-interval miss or compositor contention).

**Telemetry Governance Rules:**
- The meaning of drop counters depends on the configured `framedrop` option (`vo`, `dec`, or `no`) and the `display-sync-active` state.
- **Counter Invariant Rule:** A zero counter value **does not independently prove that no frames were missed or stuttered**. For example, if `framedrop=no` is configured, late frames are rendered late rather than dropped, resulting in visual stutter and increasing `avsync` desync without incrementing `decoder-frame-drop-count`. Both drop counters and `avsync` must be evaluated concurrently.

### 4.3 Playback Error Classification via `MPV_EVENT_END_FILE`
Rather than relying on boolean properties like `playback-abort`, playback termination is classified using `MPV_EVENT_END_FILE` and its `mpv_event_end_file` structure (`reason` and `error`):

| End-File Reason (`mpv_end_file_reason`) | Associated Error Code (`mpv_error`) | Classification | Expected Application Handling |
|---|---|---|---|
| **`MPV_END_FILE_REASON_EOF` (0)** | `0` (Success) | **Normal End-of-File** | Advance playlist if auto-play is enabled; otherwise transition to Stopped state. |
| **`MPV_END_FILE_REASON_STOP` (2)** | `0` (Success) | **User-Requested Stop** | Explicit stop commanded via UI, hotkey, or playlist track change. |
| **`MPV_END_FILE_REASON_QUIT` (3)** | `0` (Success) | **Application Shutdown** | Teardown sequence active; ignore error handling. |
| **`MPV_END_FILE_REASON_ERROR` (4)** | `MPV_ERROR_LOADING_FAILED` (-13) | **Media Load Failure** | File corrupted, zero-byte, unreadable, or missing container header. Emit user-friendly error banner; reset UI. |
| **`MPV_END_FILE_REASON_ERROR` (4)** | `MPV_ERROR_UNSUPPORTED` (-10) / `UNKNOWN_FORMAT` (-14) | **Decoder / Demuxer Failure** | Codec or stream format unsupported. Log diagnostic; reset UI. |
| **`MPV_END_FILE_REASON_ERROR` (4)** | Network / IO error codes | **Network Stream Interruption** | HTTP 404/500, TLS handshake failure, or socket dropped mid-stream. Update status indicator to disconnected. |

---

## 5. Wave Breakdown & Technical Specifications

```mermaid
flowchart TD
    W91["Wave 9.1:\nAsynchronous libmpv Teardown,\nCallbacks & Crash Dump Architecture"] --> W92["Wave 9.2:\nMalformed Media Resilience &\nHardware Decoder Fallback"]
    W91 --> W93["Wave 9.3:\nEmpirical Performance Baselines,\nA/V Sync & Multi-Tier Statistics"]
    W92 --> W94["Wave 9.4:\nTwo-Level Linux Validation:\nCI & Native Desktop Runtime"]
    W93 --> W94
    W94 --> W95["Wave 9.5:\nSubsystem Edge-Case Stress\n& Final Hardening Report"]
```

---

### Wave 9.1: Thread Safety, Asynchronous Teardown & Callback Synchronization

**Goal:** Guarantee 100% deadlock-free shutdown and provably safe object lifetimes across all threads, replacing synchronous blocking stop calls with non-blocking asynchronous commands (`mpv_command_async`), non-destructive timeout semantics, and diagnostic crash dumping.

#### 1. Detailed Asynchronous Teardown Protocol based on libmpv 2.6.0
The libmpv client documentation warns that synchronous calls like `mpv_command` and `mpv_command_string` may block for an unbounded time if the demuxer or network IO is stalled. The shutdown protocol replaces all synchronous stop commands with the following cooperative sequence:

```
[Window Close / Exit Triggered]
  │
  ▼ (Phase 1: Ingestion & Capture Freeze)
Cancel Async Capture Tasks ──► Bounded Telemetry Wait (CV ≤ 500ms) ──► Join Capture Worker Threads
  │ (Capture operations guaranteed stopped; capture buffers safely reclaimed)
  ▼ (Phase 2: Asynchronous Stop Request & Event Drain)
Submit mpv_command_async("stop", REPLY_SHUTDOWN_STOP)
  │ (Event loop remains alive; GUI pumps non-blocking QEventLoop while monitoring timeout)
  │ (Receive MPV_EVENT_COMMAND_REPLY and/or MPV_EVENT_END_FILE with REASON_STOP)
  ▼ (Phase 3: Callback Detachment & Synchronization)
mpv_render_context_set_update_callback(nullptr) ──► mpv_set_wakeup_callback(nullptr)
  │ (Drain pending queued Qt events: processEvents(ExcludeUserInputEvents))
  │ (No callbacks can execute or access engine pointers from this point)
  ▼ (Phase 4: Render Context Teardown)
Acquire OpenGL Context (makeCurrent()) ──► mpv_render_context_free() ──► Release Context (doneCurrent())
  │ (Render context freed while OpenGL context is valid, BEFORE mpv core destruction)
  ▼ (Phase 5: Event Loop Termination & Core Destruction)
Signal m_running=false ──► mpv_wakeup(m_mpv) ──► m_eventThread.join()
  │ (Event worker thread guaranteed joined)
  ▼ (Phase 6: Core Handle Destruction & Storage Flush)
mpv_terminate_destroy(m_mpv) ──► m_mpv = nullptr ──► Flush MediaInfo.sdb ──► Serialize settings
```

#### 2. Callback Lifetime & Synchronization Audit
- **mpv Wakeup Callback (`mpv_set_wakeup_callback`):** Must be unregistered (`set nullptr`) before core destruction. Any in-flight wakeup signal must be ignored via atomic boolean flag or weak pointer check to prevent invoking deleted Qt objects.
- **mpv Render-Update Callback (`mpv_render_context_set_update_callback`):** Must be unregistered before calling `mpv_render_context_free()`.
- **Frame Capture Callbacks:** Tracked via `FrameCaptureManager` active task registry. Must be cancelled and completed prior to Phase 4.
- **Qt Queued Signals:** A call to `qApp->processEvents(QEventLoop::ExcludeUserInputEvents)` ensures all cross-thread queued slot activations referencing the engine are processed or discarded before member destruction.
- **OpenGL Context Requirements:** `makeCurrent()` must be called before `mpv_render_context_free()`, and the render context must be freed **strictly before** `mpv_terminate_destroy(m_mpv)` is invoked, satisfying libmpv render API invariants.

#### 3. Non-Destructive Timeout Semantics & Fail-Fast Panic
- **No Detached Owning Threads:** No thread accessing shared engine, buffer, or UI pointers may be detached (`thread.detach()`). Every worker thread must be joinable and explicitly joined.
- **Diagnostic Telemetry vs Resource Lifetime:**
  - The 500 ms condition-variable timeout is strictly a **diagnostic telemetry threshold**. If a worker fails to acknowledge cancellation within 500 ms, the system emits a diagnostic log:
    `[SHUTDOWN-TIMEOUT] Worker thread [TID] failed to acknowledge cancellation within 500ms. Active Op: FrameCapture. Awaiting thread join...`
  - The shutdown sequence **MUST NOT** destroy or invalidate buffers, handles, or contexts while the worker thread is running. It must continue waiting for the join.
- **Fail-Fast Path as Abnormal Termination (Not Clean Shutdown):**
  - If a worker thread remains unjoined after an extended timeout threshold (3000 ms), indicating an unrecoverable deadlock in a third-party driver or decoder:
    1. The fail-fast path is triggered and explicitly classified as **Abnormal Process Termination** (never as a clean exit).
    2. Write diagnostic error log: `[FATAL-SHUTDOWN-DEADLOCK] Worker thread [TID] deadlocked after 3000ms. Initiating abnormal termination to prevent memory corruption.`
    3. Capture thread backtrace / mini-dump via platform crash diagnostic handler.
    4. Terminate process immediately via `std::terminate()` or `abort()`, preventing undefined memory corruption from premature resource freeing.

---

### Wave 9.2: Malformed Media Resilience & Hardware Decoder Fallback

**Goal:** Ensure the player handles completely broken, fuzzed, truncated, or invalid inputs with clean error dialogs/logs and immediate recovery to idle state, with zero crashes; and separately verify hardware-decoder fallback behavior.

#### 1. Hardware Decoder Fallback Testing & `hwdec-current` State Verification
Review of `libmpv 2.6.0` documentation confirms:
1. `hwdec=auto-safe` is an alias for `auto`.
2. `hwdec-current` may report `MPV_ERROR_PROPERTY_UNAVAILABLE` before media decodes; `"no"` represents active software decoding.
3. `hwdec-software-fallback` (and `vd-lavc-software-fallback`) defaults to three consecutive failed frames (`3`).

**Six Distinct Decoder Test Cases:**
- *Test Case 1 (Explicit Software Decoding):* Configure `hwdec=no`. Load standard video. Assert `hwdec-current == "no"` once media starts.
- *Test Case 2 (Successful Hardware Decoder Initialization):* Configure `hwdec=auto` on supported codec/GPU (e.g. H.264 on HD 4400 or HEVC on Machine B). Assert `hwdec-current != "no"` during playback.
- *Test Case 3 (Unsupported / Unavailable Hardware Backend):* Request backend not present on the OS (e.g. `hwdec=vaapi` on Windows or `hwdec=d3d11va` on Linux). Assert `hwdec-current` cleanly falls back to `"no"`, and software playback succeeds.
- *Test Case 4 (Hardware Decoder Initialization Failure):* Feed media with unsupported profile/codec for that GPU (e.g. 10-bit HEVC on HD 4400 with `hwdec=auto`). Assert hardware initialization fails gracefully, `hwdec-current` remains `"no"`, and software decoding takes over seamlessly.
- *Test Case 5 (Genuine Hardware Decoder Runtime Failure):* Test `hwdec-software-fallback` threshold (3 failed frames) where reproducibly testable under controlled driver simulation or mock decoder. *(Marked as simulated evidence).*
- *Test Case 6 (Corrupted Bitstream Handling vs. Decoder Fallback):* Feed synthetic bitstream containing corrupt NAL units mid-stream. Differentiate bitstream error resilience from hardware decoder failure: bitstream errors may be concealed by the decoder without triggering a hardware context fallback.
- **Rule:** Do not implement custom application-level fallback logic if libmpv already handles the behavior natively.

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

#### 1. Baseline-Driven Performance Methodology & Two-Tier Statistical Protocol

> [!IMPORTANT]
> Numerical performance thresholds (memory variance, process termination, A/V sync, playlist load time) in the acceptance matrix are **Provisional Engineering Targets**. They will be calibrated and converted to mandatory acceptance criteria only after baseline measurements are established on reference hardware.

To maintain statistical rigor, the measurement protocol strictly distinguishes between run-level trial distributions and continuous time-series distributions:

1. **Tier 1: Run-Level Observations (Across Independent Runs, $N = 5$):**
   - For repeated discrete executions (e.g. 5 process startup trials, 5 playlist load runs):
   - **Do NOT report p95 or p99** on $N = 5$ (statistically meaningless on small sample sizes).
   - Report:
     $$\text{Median } (p_{50}), \quad \text{Minimum } (\text{Min}), \quad \text{Maximum } (\text{Max}), \quad \text{Spread } (\text{Range} = \text{Max} - \text{Min})$$
   - If p95/p99 run-level latency claims are required for specific operations, a larger sample size of $N \ge 20$ runs must be executed.
2. **Tier 2: Per-Sample Time-Series Distributions (Within Continuous Runs, $N \gg 1000$):**
   - For continuous metrics sampled over time during soak/playback (e.g. 7,200 memory samples over a 2-hour soak test, or 2,400 A/V sync samples over a 10-minute playback test):
   - High sample count permits full statistical percentile reporting:
     $$\text{Mean } (\mu), \quad \text{StdDev } (\sigma), \quad \text{Median } (p_{50}), \quad 95\text{th Percentile } (p_{95}), \quad 99\text{th Percentile } (p_{99}), \quad \text{Peak } (\text{Max})$$
3. **Sampling Intervals & Warm-Up Masking:**
   - CPU & Memory Sampling: Sampled every 1.0 second during short benchmarks; sampled every 30 seconds during long soak runs.
   - A/V Sync Sampling: Sampled every 250 ms directly from mpv properties (`avsync`, `total-avsync-change`).
   - Warm-Up Protocol: Discard the first 5.0 seconds of playback after play, unpause, or seek to eliminate transient pipeline buffering and font engine initialization spikes.
4. **Baseline Establishment & Regression Governance:**
   - Baseline measurements ($B_0$) are recorded across the benchmark matrix defined in Section 2.2.
   - A build passes regression testing when:
     $$\text{Metric}_{p_{95}} \le B_0 \times (1 + \epsilon) + \text{margin}$$
     where $\epsilon$ represents the documented tolerance derived from the baseline variance.

#### 2. A/V Synchronization Verification Protocol
A/V synchronization must be measured using libmpv's documented properties:
- **Properties Sampled:**
  - `avsync` (double, seconds): The current synchronization offset between audio and video presentation timestamps. Positive values indicate audio leads video; negative values indicate audio lags video.
  - `total-avsync-change` (double, seconds): The cumulative A/V sync correction performed by mpv's internal resampler/frame-dropper.
  - `audio-pts` (double, seconds) and `time-pos` (double, seconds): Presentation timestamps.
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
        L2_KDE["Primary Target:\nDebian KDE Plasma (Wayland)"]
        L2_X11["Secondary Session:\nX11 (Where Available)"]
        L2_PipeWire["Audio Sink:\nPipeWire (Gated by HW/Driver)"]
        L2_VAAPI["HW Decoder:\nVAAPI (Gated by HW/Driver)"]
        L2_Gating["Capability Gating:\nUnavailable = Not Tested / N/A\n(Never Marked Passed)"]
        L2_KDE --> L2_PipeWire
        L2_KDE --> L2_VAAPI
        L2_KDE --> L2_Gating
    end
```

#### Level 1 — Automated Headless CI (GitHub Actions)
- **Workflow Specification:** `.github/workflows/linux-ci.yml`.
- **Environment:** Ubuntu 22.04 LTS and Ubuntu 24.04 LTS runners.
- **System Dependencies:** `build-essential`, `cmake`, `ninja-build`, `qt6-base-dev`, `qt6-svg-dev`, `libmpv-dev`, `libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`, `zlib1g-dev`, `libgl1-mesa-dev`, `libxkbcommon-dev`, `libasound2-dev`.
- **Headless Execution:** `export QT_QPA_PLATFORM=offscreen`.
- **Matrix Build Jobs:**
  1. *Release Build Job:* Clean compilation with GCC 12/13 and Clang 15/16; full 18-target CTest execution.
  2. *UBSan Build Job:* `-fsanitize=undefined` build; verifies 0 undefined behavior diagnostics using compiler-specific suppression configuration.
  3. *ASan + LSan Build Job:* `-fsanitize=address` build with `LSAN_OPTIONS=detect_leaks=1`; verifies 0 memory leaks or memory safety violations using `tests/sanitizers/lsan.supp`.
  4. *TSan Build Job:* `-fsanitize=thread` build; verifies 0 cross-thread data race reports between Qt, mpv, and audio callbacks using `tests/sanitizers/tsan.supp`.

#### Level 2 — Native Linux Desktop Runtime Validation
Executed on an interactive physical or VM desktop installation:
- **Primary Desktop Environment:** **Debian KDE Plasma (Wayland session)**, subject to verifying required Qt 6 and libmpv development versions.
- **Secondary Desktop Session:** **X11 desktop session**, tested separately where available.
- **Hardware & Driver Capability Gating:**
  - Test PipeWire and VAAPI only on configurations where the relevant hardware and drivers actually expose those capabilities.
  - **Non-Negotiable Gating Rule:** If a test machine lacks VAAPI hardware acceleration or PipeWire audio routing, the capability must be cataloged as **Not Tested** or **Not Applicable (N/A)** — **NEVER as Passed**.
  - A Docker container build or headless CI run **does not** constitute proof of native desktop compatibility.
- **Interactive Checklist:**
  - Verify Wayland fractional DPI scaling (100%, 125%, 150%).
  - Verify frameless window dragging, resize handles, and cursor auto-hiding under KWin compositor.
  - Verify hotkey dispatching via Qt 6 `wayland-client`.
  - Verify audio routing and dynamic device hot-plugging without audio freeze.

---

### Wave 9.5: Subsystem Edge-Case Hardening & Regression Suite Expansion

**Goal:** Stress-test system boundaries across all user-facing subsystems under high-frequency interaction.

- **Task 9.5.1 — Subsystem Edge-Case Stress Testing**
  - *Playlist Scaling (10,000 Items):* Stress-test `PlaylistModel` with 10,000 synthetic items. Verify virtualized rendering, batch insertion, rapid sorting, and instant search filtering without GUI hitching. *(Provisional target: load time $\text{Median} \le 1.5\text{ s}$ across 5 trials; to be converted to baseline-relative target post-measurement).*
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

## 6. Technical Acceptance Criteria

The acceptance framework strictly separates **Mandatory Invariant Criteria** (which must be 100% satisfied) from **Provisional Performance Targets** (which are calibrated against empirical baseline measurements):

### 6.1 Mandatory Invariant Acceptance Criteria

| ID | Criterion | Verification Method | Acceptance Standard |
|---|---|---|---|
| **M9-INV-01** | **Deterministic Safe Teardown** | 50 rapid open/close cycles during active media playback & frame capture | 100% clean exits, 0 hangs, 0 use-after-free; all worker threads safely joined prior to resource destruction. Any fail-fast timeout triggers abnormal termination with diagnostic stack dump. |
| **M9-INV-02** | **Undefined Behavior Free** | Full CTest suite compiled under `Preset-UBSan` (`-fsanitize=undefined`) | 0 UBSan diagnostics across all targets on Windows and Linux using compiler-specific suppression configs. |
| **M9-INV-03** | **Memory Safety & Leak-Free (Linux CI)** | Full CTest suite compiled under `Preset-ASan` (`-fsanitize=address`) | 0 memory safety violations (buffer overflow, use-after-free) and 0 unsuppressed memory leaks under ASan/LSan. |
| **M9-INV-04** | **Thread Safety (Linux CI)** | Full CTest suite compiled under `Preset-TSan` (`-fsanitize=thread`) | 0 unsuppressed data race reports between GUI, mpv event thread, and audio callbacks. |
| **M9-INV-05** | **Malformed Media Resilience** | `CorruptedMediaTest` suite (truncated, bit-flipped, zero-byte assets) | 100% graceful handling; 0 crashes, 0 unhandled exceptions; player reports appropriate playback error (`MPV_EVENT_END_FILE` with `MPV_END_FILE_REASON_ERROR`) and resets to idle/stopped. |
| **M9-INV-06** | **Hardware Decoder Fallback** | Automated decoder state test with unsupported profiles & simulated driver failure | `hwdec-current` transitions to `"no"` without crashing; software playback resumes where supported. Mocks cataloged as simulated evidence. |
| **M9-INV-07** | **Linux CI Verification** | Level 1 GitHub Actions automated CI workflow | 100% of headless CTest targets pass on Ubuntu 22.04 / 24.04 under GCC and Clang. |
| **M9-INV-08** | **Native Linux Runtime Validation** | Level 2 interactive desktop session checklist | Successful execution on Debian KDE Wayland/X11 with PipeWire and VAAPI where hardware exposes capabilities. |

### 6.2 Provisional Performance Targets (Subject to Baseline Calibration)

> [!NOTE]
> These numerical values represent initial engineering targets. In Task 9.3.1, baseline values ($B_0$) will be measured on reference hardware. Final criteria will be formally locked as $\text{Metric} \le B_0 \times (1 + \epsilon)$.

| ID | Metric | Provisional Target | Statistical Metric & Calibration Protocol |
|---|---|---|---|
| **M9-PRF-01** | **Process Termination Time** | $p_{95} \le 1.0\text{ s}$ | Sampled across $N \ge 20$ runs: report Median, Min, Max, and $p_{95}$ end-to-end from `closeEvent` to process exit code 0. |
| **M9-PRF-02** | **Memory Growth Plateau (Soak)** | $d(\text{RAM})/dt \approx 0$ ($< 5\%$ variance post-warmup) | Time-series sampling: private commit charge sampled every 30s over 2-hour soak test ($N \approx 240$ samples) post 5-min warm-up. |
| **M9-PRF-03** | **A/V Sync Offset** | $p_{95} \lvert \text{avsync} \rvert \le 15\text{ ms}$ | Time-series sampling: sampled every 250ms during 1080p playback ($N \approx 2400$ samples over 10 mins), excluding 5s warm-up and 3s post-seek transients. |
| **M9-PRF-04** | **Playlist Scaling (10k items)** | $\text{Median} \le 1.5\text{ s}$ | Run-level trials across $N = 5$ repeated cold/warm loads of a 10,000-item playlist: report Median, Min, Max, and Range. |

---

## 7. Risk Register & Mitigation Strategies

| Risk ID | Risk Description | Severity | Probability | Mitigation Strategy |
|---|---|---|---|---|
| **R-M9-01** | **Toolchain Sanitizer Asymmetry:** Windows MinGW-w64 GCC lacks native TSan support and has partial runtime DLL interception for ASan. | Medium | High | **Decoupled Architecture:** Enforce UBSan and Win32 heap profiling on Windows MSYS2. Execute native TSan and ASan+LSan on Linux CI and native Linux environments. |
| **R-M9-02** | **Soak Test Execution Time:** Multi-hour soak runs can block rapid developer feedback. | Medium | Medium | Strictly isolate multi-hour soak tests (`tools/run_soak_test.py`) from standard CTest. Standard CTest runs in $< 120\text{ s}$. |
| **R-M9-03** | **Hardware Decoder Instability Under Corrupt Media:** Specific GPU drivers may hang when encountering malformed bitstreams. | High | Medium | Rely on libmpv's documented `hwdec-software-fallback` behavior; verify that `hwdec-current` transitions to `"no"` and software decoding takes over cleanly. |
| **R-M9-04** | **Uninstrumented Library False Positives:** Qt6 and Mesa allocations triggering false leak alarms in LSan. | Medium | High | Maintain strictly scoped suppression regexes in `tests/sanitizers/lsan.supp` with documented upstream justifications; no blanket wildcards permitted. |
| **R-M9-05** | **Silicon Hardware Decoding Mismatch:** Attempting 4K HEVC hardware decoding on Haswell silicon where hardware support does not exist. | High | High | Segregate benchmarks: 1080p H.264 hardware decoding on Haswell Machine A; HEVC software stress test on Machine A; 4K HEVC hardware decoding on capable Machine B. |

---

## 8. Decisions Requiring User Approval Prior to Implementation

1. **Authorization for Milestone M9:** Formal approval of this refined implementation plan to unlock Milestone M9 and authorize Wave 9.1 execution.
2. **HEVC Benchmark Machine B Assignment:** Identification/allocation of a physical or self-hosted GPU runner with confirmed fixed-function HEVC hardware decoding for State 4 benchmarks.
3. **Debian KDE Wayland Verification:** Confirmation of the local Debian KDE Plasma desktop environment as the primary target for Level 2 Native Desktop testing.
4. **Soak Test Duration Standard:** Agreement on 2 hours continuous playback for automated standard soak testing, with an optional 12-hour overnight extended test.

---

*Planning Lock is active. In accordance with project instructions, no M9 implementation code has been written. Awaiting your explicit authorization to begin Milestone M9.*
