# Milestone M9 Implementation Plan: Stability, Performance & Hardening

> **Milestone:** M9 — Stability, Performance & Hardening  
> **Status:** PLANNING LOCKED — AUDITED & REFINED SPECIFICATION (Awaiting Implementation Authorization)  
> **Date:** November 19, 2026  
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
To ensure technical accuracy as of the late-2026 planning date, the operating system support policy is divided into three distinct classifications:

| Operating System | Intended Compatibility Target | Currently Serviced OS Release Status | Actually Verified Project Environment |
|---|---|---|---|
| **Windows 10 (64-bit)** | Yes (Desktop multimedia target) | **End of Servicing for Home/Pro:** Version 22H2 reached Microsoft end of servicing in October 2025. Enterprise/IoT LTSC releases (21H2/22H2) maintain servicing through 2027/2032. Retained as an intentional legacy desktop target. | **Verified:** Windows 10 Pro 64-bit (Version 22H2 / Build 19045) on reference test bench Machine A. |
| **Windows 11 (64-bit)** | Yes (Primary modern target) | **Currently Serviced Releases:** Version 23H2 reached end of servicing for Home/Pro in November 2025; Version 24H2 is nearing end of servicing in late 2026. **Currently serviced active releases:** Version 25H2 and Version 26H2. Validated for modern D3D11/12 presentation and HDR. | **Scheduled for M9/M10:** Validation on physical Windows 11 desktop machines. |
| **Linux (Wayland)** | Yes (First-class desktop target) | **Currently Serviced Releases:** Debian 12 (Bookworm, active stable/LTS); Ubuntu LTS (Ubuntu 22.04 LTS serviced to April 2027, Ubuntu 24.04 LTS serviced to April 2029, Ubuntu 26.04 LTS active); Fedora supported releases: Fedora 43, 44+ (Note: Fedora 39 [EOL Nov 2024], Fedora 40 [EOL May 2025], and Fedora 41 [EOL Nov 2025] are end-of-life and excluded). | **Targeted for Wave 9.4:** Debian KDE Plasma (Wayland) as primary Level 2 native validation target. *(Not claimed as verified until tests pass).* |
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
Frame-drop and presentation timing analysis requires inspecting documented telemetry properties alongside the configured `--framedrop` and `--video-sync` options:

#### Documented Telemetry Properties
1. **`frame-drop-count` (`int64`):** Cumulative count of video output (VO) frames dropped before presentation. Active when `--framedrop=vo` is configured.
2. **`decoder-frame-drop-count` (`int64`):** Cumulative count of frames dropped directly by the video decoder (`libavcodec`). Active when `--framedrop=decoder` is configured (decoder drops non-reference / B-frames to catch up to real-time presentation).
3. **`vo-delayed-frame-count` (`int64`):** Estimated count of frames delayed due to external circumstances (such as GPU driver stalls, desktop compositor contention, or OS thread scheduling jitter) in display-sync mode (`--video-sync=display-...`). **Note:** This metric is a heuristic estimate derived by mpv's display-sync logic, not an exact hardware counter.
4. **`mistimed-frame-count` (`int64`):** Cumulative count of frames that could not be displayed at the intended display refresh cycle in display-sync mode. Useful for diagnosing presentation timing jitter.

#### Telemetry Governance & Configuration Coupling
- **Documented `framedrop` Modes:** libmpv documents three exact mode values: `"no"`, `"vo"`, and `"decoder"`.
  - With `--framedrop=no`: Frame dropping is disabled. Both `frame-drop-count` and `decoder-frame-drop-count` will remain strictly `0` even if decoding throughput is insufficient or presentation stalls.
  - With `--framedrop=vo`: The video output pipeline drops late frames. `frame-drop-count` increments.
  - With `--framedrop=decoder`: The decoder drops frames before VO delivery. `decoder-frame-drop-count` increments.
- **Availability Matrix:**
  - `frame-drop-count` and `decoder-frame-drop-count` are available during active video playback.
  - `vo-delayed-frame-count` and `mistimed-frame-count` are available only when a display-sync mode is active (`--video-sync=display-resample`, `--video-sync=display-vdrop`, etc.); under default audio-clock synchronization (`--video-sync=audio`), they are inactive or return `0`.
- **Counter Invariant Rule:** A zero drop counter **does not independently prove uninterrupted visual playback**. When `--framedrop=no` is configured, stalled frames are presented late, causing severe visual stutter and escalating `avsync` presentation timestamp desynchronization while counters remain zero. Playback smoothness must always be evaluated by inspecting drop counters, `avsync`, `total-avsync-change`, and decoder thread diagnostics concurrently.

### 4.3 Context-Aware Playback Error & Termination Classification
Rather than relying on vague or deprecated properties like `playback-abort`, playback termination is evaluated using `MPV_EVENT_END_FILE`, its payload structure `mpv_event_end_file` (`reason` and `error`), and playback context diagnostics.

#### Bundled Header Error Constants (`mpv/client.h`)
The bundled `libmpv 2.6.0` installation defines the following exact error constants:

| Error Constant | Value | Definition & Expected Handling |
|---|---|---|
| `MPV_ERROR_PROPERTY_UNAVAILABLE` | `-10` | The property exists, but the associated subsystem is inactive (e.g. querying `avsync` on single-stream audio or before playback starts). |
| `MPV_ERROR_PROPERTY_ERROR` | `-11` | Error setting or getting property value. |
| `MPV_ERROR_COMMAND` | `-12` | General error running an mpv command. |
| `MPV_ERROR_LOADING_FAILED` | `-13` | Generic loading failure: file corrupted, truncated, unreadable, zero-byte, or missing container header. |
| `MPV_ERROR_AO_INIT_FAILED` | `-14` | Audio output initialization failed (e.g. audio device busy, invalid WASAPI / PipeWire format). |
| `MPV_ERROR_VO_INIT_FAILED` | `-15` | Video output initialization failed (e.g. OpenGL context loss, incompatible FBO format). |
| `MPV_ERROR_NOTHING_TO_PLAY` | `-16` | Container recognized, but contains no audio or video data, or no streams were selected. |
| `MPV_ERROR_UNKNOWN_FORMAT` | `-17` | File format could not be determined, or container is too broken to open. |
| `MPV_ERROR_UNSUPPORTED` | `-18` | System requirements not fulfilled (e.g. hardware decoder capability missing, unsupported codec profile). |
| `MPV_ERROR_NOT_IMPLEMENTED` | `-19` | API function called is a stub only. |
| `MPV_ERROR_GENERIC` | `-20` | Unspecified error. |

#### Context-Aware Playback Termination Evaluator
As explicitly documented in `mpv/client.h`:
> *"Some kind of error happened that lead to playback abort. Does not necessarily happen on incomplete or broken files (in these cases, both MPV_END_FILE_REASON_ERROR or MPV_END_FILE_REASON_EOF are possible)."*

Because demuxers (such as FFmpeg MPEG-TS or raw stream parsers) return `AVERROR_EOF` when an input stream ends unexpectedly, **an end-file event with `reason == MPV_END_FILE_REASON_EOF` cannot alone distinguish normal completion from truncated or malformed files**.

JonakiPlayer implements a multi-factor **Context-Aware Playback Termination Evaluator**:

```
                                  [MPV_EVENT_END_FILE Received]
                                                │
       ┌────────────────────────┬───────────────┴──────────────┬────────────────────────┐
       ▼                        ▼                              ▼                        ▼
[reason == REDIRECT (5)] [reason == STOP (2)]        [reason == QUIT (3)]    [reason == ERROR (4)]
       │                        │                              │                        │
  Playlist/URL             User/Command                   Application              Unambiguous Error:
  Redirection;             Stop; Reset                    Teardown; Clean          Inspect error code
  Continue core            playback state                 exit                     (-13, -14, -15, -16, -17, -18);
                                                                                   Emit user error & reset UI
                                                │
                                                ▼
                                      [reason == EOF (0)]
                                                │
                       ┌────────────────────────┴────────────────────────┐
                       ▼                                                 ▼
          [Expected Boundary Check]                          [Unexpected Truncation]
      time-pos within ε of duration?                   (duration - time-pos) > 1.0s?
                       │                                                 │
            YES ───────┴─────── NO                            YES ───────┴─────── NO
             │                  │                              │                  │
             ▼                  ▼                              ▼                  ▼
     [Normal Completion] [Stream / Log Check]           [Truncated Media]  [Diagnostic Review]
     Advance playlist    Remote stream dropped?         Premature cutoff;  Demuxer packet error
     or stop cleanly     or demuxer read error?         Log warning;       in log? -> Flag Error
                         -> Flag Malformed File         Do not auto-next   else -> Normal EOF
```

#### Detailed Evaluator Rules
1. **`MPV_END_FILE_REASON_REDIRECT` (5):** The current entry was a playlist or stream redirect. Libmpv automatically inserts playlist entries and continues playback. Application does not treat this as playback termination.
2. **`MPV_END_FILE_REASON_ERROR` (4):** Unambiguous playback failure. The application reads `mpv_event_end_file.error` to classify the issue:
   - `-13` (`LOADING_FAILED`): Unreadable file or missing header. Emit error banner; reset to stopped.
   - `-14` (`AO_INIT_FAILED`): Audio sink failure. Fall back to alternative audio device or mute.
   - `-15` (`VO_INIT_FAILED`): Video rendering failure. Fall back to software VO or notify user.
   - `-16` (`NOTHING_TO_PLAY`): Empty container or disabled streams. Log diagnostic; stop.
   - `-17` (`UNKNOWN_FORMAT`): Unrecognized format or corrupted container. Emit error banner; stop.
   - `-18` (`UNSUPPORTED`): Codec or profile unsupported. Attempt software decode fallback or log diagnostic.
3. **`MPV_END_FILE_REASON_STOP` (2):** Explicit stop requested by user or playlist navigation. Reset playback state.
4. **`MPV_END_FILE_REASON_QUIT` (3):** Core shutdown active. Teardown handles cleanup.
5. **`MPV_END_FILE_REASON_EOF` (0) Contextual Evaluation:**
   - *Duration Boundary Check:* Compare last observed `time-pos` with container `duration`. If `duration > 0.0` and $( \text{duration} - \text{time-pos} ) > 1.0\text{ s}$ (and no user seek occurred immediately prior), classify as **Premature / Truncated EOF**. Do not advance playlist.
   - *Network Stream Context:* For remote media (`http://`, `https://`, `hls`), check whether EOF arrived without standard stream completion markers (e.g. `#EXT-X-ENDLIST` in HLS) or after I/O stall. Classify as **Network Disconnection / Premature Cutoff**.
   - *Demuxer / Decoder Diagnostic Log Check:* Inspect recent log messages (`MPV_EVENT_LOG_MESSAGE`) emitted immediately prior to EOF for demuxer read faults or packet corruption errors. If errors preceded EOF, classify as **Corrupted File Abort**.
   - *Normal Completion:* Only when `time-pos` is within acceptable delta ($\le 1.0\text{ s}$) of `duration` (or end of file is reached with zero demuxer errors) is playback classified as a **Normal End-of-File**, enabling automatic playlist advancement.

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

**Goal:** Implement provably safe, deterministic multi-threaded teardown and object lifetime management across all threads, replacing synchronous blocking stop calls with asynchronous commands (`mpv_command_async`), implementing cooperative condition-variable timed worker joins, establishing an execution-gated callback lifetime protocol, and configuring separated sanitizer toolchains.

#### 1. Asynchronous libmpv Teardown API Specification
The libmpv client documentation establishes that synchronous calls (`mpv_command`, `mpv_command_string`) can block indefinitely if demuxer, codec, or network I/O threads stall. Teardown utilizes asynchronous command submission via the exact C API:

```c
int mpv_command_async(mpv_handle *ctx, uint64_t reply_userdata, const char **args);
```

##### Invocation & Submission Error Handling
```cpp
// NULL-terminated command argument array
const char *cmdArgs[] = {"stop", nullptr};
const uint64_t replyUserData = CMD_REPLY_SHUTDOWN_STOP;

int ret = mpv_command_async(m_mpv, replyUserData, cmdArgs);
if (ret < 0) {
    // IMMEDIATE SUBMISSION FAILURE:
    // When ret < 0, validation or queuing failed immediately (e.g. MPV_ERROR_INVALID_PARAMETER,
    // MPV_ERROR_NOMEM, MPV_ERROR_EVENT_QUEUE_FULL). libmpv WILL NOT enqueue an MPV_EVENT_COMMAND_REPLY.
    qWarning() << "[SHUTDOWN] mpv_command_async('stop') submission failed:" << mpv_error_string(ret);
    // Fall back immediately to direct callback detachment and unblock event loop teardown
    m_shutdownStopAcknowledged.store(true, std::memory_order_release);
    m_shutdownCv.notify_all();
} else {
    // Submission succeeded (ret >= 0). An MPV_EVENT_COMMAND_REPLY will be dispatched
    // to the event loop with matching event->reply_userdata == replyUserData.
}
```

##### Event Loop Processing of Command Reply & End-File
The event loop thread (`m_eventThread`) remains active and continues calling `mpv_wait_event()` during teardown to process:
1. **`MPV_EVENT_COMMAND_REPLY`:**
   - Match `event->reply_userdata == CMD_REPLY_SHUTDOWN_STOP`.
   - Inspect `event->error`: if `>= 0`, the command executed cleanly; if `< 0`, log `mpv_error_string(event->error)`.
   - Mark stop command acknowledged (`m_shutdownStopAcknowledged.store(true)`).
2. **`MPV_EVENT_END_FILE`:**
   - Confirm playback unloaded (`reason == MPV_END_FILE_REASON_STOP` or `MPV_END_FILE_REASON_EOF`).
3. **Shutdown Progression:**
   - GUI thread waits cooperatively for `m_shutdownStopAcknowledged` or timeout before detaching callbacks and signaling event loop exit.

#### 2. Cooperative Timed Worker-Join Protocol
Because C++20 `std::thread::join()` does not provide a timed wait and blocks indefinitely, worker thread joining is managed through a cooperative completion-signal protocol:

```
[Shutdown Initiated]
        │
        ▼ (Step 1: Request Cooperative Cancellation)
Set workerStopRequested = true ──► Wake worker (e.g. mpv_wakeup() or cv.notify_one())
        │
        ▼ (Step 2: Timed Wait for Completion Signal)
Wait on workerCv.wait_for(timeout) for workerFinished == true
        │
        ├───────────────────────────────────────────────────────┐
        ▼ (Worker signaled completion within timeout)           ▼ (Timeout Expired: Worker Hung)
[Step 3: Safe Join]                                    [Step 4: Diagnostic Collection]
workerThread.join() returns immediately                Capture thread ID, last event, elapsed time
        │                                                       │
        ▼ (Step 5: Resource Deallocation)              [Step 5: Lifetime Preservation Invariant]
Safe to destroy worker resources & contexts            NEVER destroy worker memory while thread runs!
                                                                │
                                                       [Step 6: Fail-Fast Abnormal Termination]
                                                       If extended fail-fast threshold (3000ms) expires:
                                                       Classify as ABNORMAL SHUTDOWN FAILURE
                                                       Capture crash dump / backtrace
                                                       Abort via std::terminate()
```

##### Formal Thread Termination Invariants
1. **No Detached Owning Threads:** Calling `std::thread::detach()` on any worker accessing engine or buffer resources is strictly forbidden.
2. **Worker Completion Construct:** Each worker thread maintains:
   ```cpp
   std::atomic<bool> m_stopRequested{false};
   std::atomic<bool> m_workerFinished{false};
   std::mutex m_workerMutex;
   std::condition_variable m_workerCv;
   ```
   Upon exiting its run loop, the worker executes:
   ```cpp
   m_workerFinished.store(true, std::memory_order_release);
   m_workerCv.notify_all();
   ```
3. **Timed Join Execution:** The caller waits on `m_workerCv` with a defined timeout (500 ms diagnostic, 3000 ms fail-fast limit). Only when `m_workerFinished.load() == true` is `workerThread.join()` called, guaranteeing zero blocking.
4. **Preservation Invariant on Timeout:** If the worker fails to signal completion within the timeout, **worker-owned buffers, contexts, and handles MUST NOT be freed**. Freeing memory while a thread is executing causes heap corruption and use-after-free.
5. **Fail-Fast Classification:** If the fail-fast limit is reached, process termination is classified as an **Abnormal Failure** (a test failure, never a clean exit).
6. **Empirical Stability vs. Mathematical Proof:** Passing 50 rapid open/close test cycles validates empirical stability and absence of observed race conditions under tested workloads, but does **not** constitute a formal mathematical proof of deadlock freedom.

#### 3. Provable Callback-Lifetime & Qt Event Synchronization Protocol
Nested event processing (`qApp->processEvents()`) does not provide a valid thread synchronization guarantee and can introduce re-entrancy hazards. A provable callback-lifetime protocol is enforced:

##### Bundled Header Callback Restrictions
- **Wakeup Callback (`mpv_set_wakeup_callback`):** May be called from arbitrary internal mpv threads. As documented in `mpv/client.h`, it must not call blocking mpv functions and must only notify the event processing loop.
- **Render-Update Callback (`mpv_render_context_set_update_callback`):** May be called from internal VO/render threads. As documented in `mpv/render.h`, `mpv_render_*` functions cannot be called from within the callback, and the OpenGL context must be current on the rendering thread.

##### Four-Stage Callback Lifetime Protocol
1. **Stable Context Ownership:** Callback user-data is encapsulated in an immutable, heap-allocated `EngineCallbackContext` managed via `std::shared_ptr<EngineCallbackContext>`:
   ```cpp
   struct EngineCallbackContext {
       std::atomic<bool> active{true};
       std::atomic<int> inFlightCallbacks{0};
       std::mutex drainMutex;
       std::condition_variable drainCv;
       QPointer<MpvPlaybackEngine> engineQPtr;
   };
   ```
2. **Execution Gate Pattern:** Every C-style callback must check the execution gate:
   ```cpp
   void on_mpv_wakeup(void *ctx) {
       auto gate = static_cast<EngineCallbackContext*>(ctx);
       if (!gate->active.load(std::memory_order_acquire)) return;
       gate->inFlightCallbacks.fetch_add(1, std::memory_order_acq_rel);
       if (!gate->active.load(std::memory_order_acquire)) {
           gate->inFlightCallbacks.fetch_sub(1, std::memory_order_acq_rel);
           gate->drainCv.notify_all();
           return;
       }
       // Dispatch safe wake token to Qt event queue
       ...
       gate->inFlightCallbacks.fetch_sub(1, std::memory_order_acq_rel);
       gate->drainCv.notify_all();
   }
   ```
3. **Shutdown Barrier & Deregistration:**
   - *Deactivation Barrier:* Set `gate->active.store(false, std::memory_order_release)`. Any callback firing after this barrier returns immediately without scheduling or accessing engine objects.
   - *libmpv Deregistration:*
     ```cpp
     mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
     mpv_render_context_set_update_callback(m_mpvRenderContext, nullptr, nullptr);
     ```
     Setting NULL guarantees libmpv will dispatch no further callbacks.
   - *In-Flight Drain Wait:* Wait on `gate->drainCv` until `gate->inFlightCallbacks.load() == 0`. Once zero, it is mathematically proven that no callback is running on any thread.
4. **Qt Event Queue Hygiene (No Nested Event Loops):**
   - Slots dispatched to Qt check `gate->active` and verify `gate->engineQPtr.isNull()` before dereferencing members.
   - Pending posted events for the engine and video widget are directly purged from Qt's thread-safe event queue using:
     ```cpp
     QCoreApplication::removePostedEvents(m_glWidget);
     QCoreApplication::removePostedEvents(this);
     ```
   - Nested event loop calls (`processEvents`) are strictly prohibited during shutdown.

#### 4. OpenGL Context & Render Teardown Sequence
In accordance with `mpv/render.h`:
1. Acquire OpenGL context on the GUI thread: `m_glWidget->makeCurrent()`.
2. Free the mpv render context: `mpv_render_context_free(m_mpvRenderContext)`.
3. Release OpenGL context: `m_glWidget->doneCurrent()`.
4. `mpv_render_context` is freed **strictly before** `mpv_terminate_destroy(m_mpv)` is called, satisfying libmpv render API lifecycle invariants.
5. Join `m_eventThread` using the cooperative timed-join protocol.
6. Destroy mpv core: `mpv_terminate_destroy(m_mpv)`.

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
| **M9-INV-01** | **Deterministic Safe Teardown** | 50 rapid open/close cycles during active media playback & frame capture | 100% clean exits, 0 hangs, 0 use-after-free; all worker threads safely joined prior to resource destruction. **Any fail-fast timeout or abnormal abort is classified as an ABNORMAL SHUTDOWN FAILURE**, resulting in test failure (never accepted as a passing clean shutdown). 50 clean cycles validate high empirical stability under tested workloads, but do not constitute mathematical formal proof of deadlock freedom. |
| **M9-INV-02** | **Undefined Behavior Free** | Full CTest suite compiled under `Preset-UBSan` (`-fsanitize=undefined`) | 0 UBSan diagnostics across all targets on Windows and Linux using compiler-specific suppression configs. |
| **M9-INV-03** | **Memory Safety & Leak-Free (Linux CI)** | Full CTest suite compiled under `Preset-ASan` (`-fsanitize=address`) | 0 memory safety violations (buffer overflow, use-after-free) and 0 unsuppressed memory leaks under ASan/LSan. |
| **M9-INV-04** | **Thread Safety (Linux CI)** | Full CTest suite compiled under `Preset-TSan` (`-fsanitize=thread`) | 0 unsuppressed data race reports between GUI, mpv event thread, and audio callbacks under TSan. *(Note: TSan verifies absence of data races along executed code paths; it does not evaluate or prove deadlock freedom).* |
| **M9-INV-05** | **Malformed Media Resilience** | `CorruptedMediaTest` suite (truncated, bit-flipped, zero-byte assets) | 100% graceful handling across the defined clean-room fixture corpus (`tools/generate_fuzzed_media.py`); 0 crashes, 0 unhandled exceptions; player reports appropriate playback error or premature EOF and resets to idle/stopped. *(Evaluated strictly against the defined test corpus, not claimed as immunity against every conceivable corrupted file in existence).* |
| **M9-INV-06** | **Hardware Decoder Fallback** | Automated decoder state test with unsupported profiles & simulated driver failure | `hwdec-current` transitions to `"no"` without crashing; software playback resumes where supported. Mock/simulated driver failures are cataloged explicitly as simulated evidence, distinct from physical GPU-driver verification. |
| **M9-INV-07** | **Linux CI Verification** | Level 1 GitHub Actions automated CI workflow | 100% of headless CTest targets pass on Ubuntu 22.04 / 24.04 under GCC and Clang. |
| **M9-INV-08** | **Native Linux Runtime Validation** | Level 2 interactive desktop session checklist | Successful execution on Debian KDE Wayland/X11 with PipeWire and VAAPI where hardware exposes capabilities. If hardware or drivers lack VAAPI or PipeWire, capabilities are marked Not Tested or N/A (never marked Passed). |

### 6.2 Provisional Performance Targets (Subject to Baseline Calibration)

> [!NOTE]
> All numerical values below represent initial provisional engineering targets. In Task 9.3.1, baseline values ($B_0$) will be measured on reference hardware. Final acceptance criteria will be formally locked as $\text{Metric} \le B_0 \times (1 + \epsilon)$.

| ID | Metric | Provisional Target | Statistical Metric & Calibration Protocol |
|---|---|---|---|
| **M9-PRF-01** | **Process Termination Time** | $p_{95} \le 1.0\text{ s}$ | Sampled across $N \ge 20$ runs: report Median, Min, Max, and $p_{95}$ end-to-end from `closeEvent` to process exit code 0. Provisional target subject to baseline measurement. |
| **M9-PRF-02** | **Memory Growth Plateau (Soak)** | $d(\text{RAM})/dt \approx 0$ ($< 5\%$ variance post-warmup) | Time-series sampling: private commit charge sampled every 30s over 2-hour soak test ($N \approx 240$ samples) post 5-min warm-up. Provisional target subject to baseline measurement. |
| **M9-PRF-03** | **A/V Sync Offset** | $p_{95} \lvert \text{avsync} \rvert \le 15\text{ ms}$ | Time-series sampling: sampled every 250ms during 1080p playback ($N \approx 2400$ samples over 10 mins), excluding 5s warm-up and 3s post-seek transients. Provisional target subject to baseline measurement. |
| **M9-PRF-04** | **Playlist Scaling (10k items)** | $\text{Median} \le 1.5\text{ s}$ | Run-level trials across $N = 5$ repeated cold/warm loads of a 10,000-item playlist: report Median, Min, Max, and Range. Provisional target subject to baseline measurement. |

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

1. **Authorization for Milestone M9:** Formal approval of this audited implementation plan to unlock Milestone M9 and authorize Wave 9.1 execution.
2. **HEVC Benchmark Machine B Assignment:** Identification/allocation of a physical or self-hosted GPU runner with confirmed fixed-function HEVC hardware decoding for State 4 benchmarks. *(Note: Machine B allocation is an external dependency for the Wave 9.3 4K HEVC benchmark; Wave 9.1 implementation is completely independent and is not blocked by or dependent on Machine B).*
3. **Debian KDE Wayland Verification:** Confirmation of the local Debian KDE Plasma desktop environment as the primary target for Level 2 Native Desktop testing.
4. **Soak Test Duration Standard:** Agreement on 2 hours continuous playback for automated standard soak testing, with an optional 12-hour overnight extended test.

---

*Planning Lock is active. In accordance with project instructions, no M9 implementation code has been written. Awaiting your explicit authorization to begin Milestone M9.*
