# ROADMAP.md — GSD Execution Roadmap

---

## Phases

- [x] **Phase 0: Project Initialization & Environment Setup** (Milestone M0) 🟢
- [x] **Phase 1: PotPlayer Reconnaissance & Evidence Extraction** (Milestone M1) 🟢
- [x] **Phase 2: Architecture & Playback Core Foundation** (Milestone M2) 🟢
- [x] **Phase 3: Main Interface & Skin Engine Reconstruction** (Milestone M3) 🟢
- [x] **Phase 4: Playlist & Interaction Management** (Milestone M4) 🟢
- [x] **Phase 5: Subtitle Engine & Styling** (Milestone M5) 🟢
- [x] **Phase 6: Audio & Video Systems** (Milestone M6) 🟢
- [x] **Phase 7: Advanced Features (Streaming, Capture)** (Milestone M7) 🟢
- [x] **Phase 8: Skin Engine Fidelity & Complete Theming** (Milestone M8) 🟢 *(Accepted with Documented Limitations)*
- [ ] **Phase 9: Stability, Performance & Hardening** (Milestone M9) 🟡 *(Wave 9.1 Completed & Verified; Wave 9.2 Pending)*
- [ ] **Phase 10: Packaging & Cross-Platform Release** (Milestone M10) ⚪

---

## Phase 9 Breakdown: Stability, Performance & Hardening (In Progress)

- **Goal:** Harden thread safety and shutdown, eliminate memory leaks and resource growth, verify resilience on malformed media, profile performance against empirical baselines, validate Linux build/runtime, and expand edge-case coverage.
- [x] **Wave 9.1: Thread Safety, Deterministic Shutdown & Sanitizer Toolchain Setup** 🟢
  - Task 9.1.1: Multi-threaded asynchronous shutdown protocol implementation (libmpv `mpv_command_async`, event loops, timed worker joins, OpenGL render context lifecycle).
  - Task 9.1.2: Toolchain sanitizer configuration (`ENABLE_UBSAN`, `ENABLE_ASAN`, `ENABLE_TSAN`, `ENABLE_WIN32_HEAP_CHECK` in CMake).
  - Task 9.1.3: Teardown and thread lifecycle verification suite (`TeardownLifecycleTest`, 10/10 passed).
- **Wave 9.2: Corrupted, Fuzzed & Malformed Media Resilience**
  - Task 9.2.1: Clean-room synthetic corrupted container suite (truncated MP4/MKV/AVI, zero-byte files, damaged headers).
  - Task 9.2.2: Malformed streaming and subtitle error recovery (HTTP 4xx/5xx drops, broken ASS/SRT UTF encodings).
- **Wave 9.3: Long-Duration Playback & Performance Baseline Profiling**
  - Task 9.3.1: Reproducible benchmark test bench and empirical baseline establishment (idle, 1080p H.264, 4K HEVC).
  - Task 9.3.2: Dedicated multi-hour soak test harness (verifying zero memory growth slope and zero decoder stalls).
- **Wave 9.4: Linux Build, Headless CI & Platform Validation**
  - Task 9.4.1: Native Linux CMake build and dependency resolution (`src/platform/` PipeWire/PulseAudio, Wayland/X11, VAAPI).
  - Task 9.4.2: Linux headless CTest suite execution and TSan thread-race detection pass.
- **Wave 9.5: Subsystem Edge-Case Hardening & Regression Suite Expansion**
  - Task 9.5.1: Stress-testing across Subtitles, Playlist (10k items), Theme cycling, and rapid scrubbing/A-B repeats.
  - Task 9.5.2: Verification and hardening completion report.
