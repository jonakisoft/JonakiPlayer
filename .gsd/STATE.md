---
updated: 2026-11-19T09:45:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M9 — Stability, Performance & Hardening (ACTIVE)
**Phase:** Phase 9 - Stability, Performance & Hardening
**Wave:** Wave 9.1 — Thread Safety, Asynchronous Teardown & Callback Synchronization (COMPLETED & VERIFIED)
**Status:** wave-completed (Wave 9.1 completed and verified; 19/19 CTest targets passing 100%; ready for Wave 9.2 authorization)
**Plan:** Milestone M9 Implementation Plan (`docs/milestones/milestone-reports/milestone_M9_implementation_plan.md`)

## Last Action

- Completed and empirically verified **Wave 9.1: Thread Safety, Asynchronous Teardown & Callback Synchronization**:
  1. **Asynchronous libmpv Teardown:** Replaced synchronous blocking stop with `mpv_command_async("stop", CMD_REPLY_SHUTDOWN_STOP)`. Coordinated reply reception, end-file events, and safe event loop drain.
  2. **Callback Lifetime Execution Gate:** Implemented `RenderUpdateGate` with atomic in-flight tracking, explicit deregistration, and drainage barrier. Purged pending posted Qt update events using `QCoreApplication::removePostedEvents()`, eliminating use-after-free and dangling lambda executions.
  3. **Timed Worker-Join Protocol:** Implemented cooperative cancellation (`m_stopRequested`) and condition-variable completion signaling (`m_workerCv.wait_for()`), ensuring threads are joined without unbounded blocking. Added diagnostic logging on 500ms timeout and fail-fast abort path on 3000ms.
  4. **OpenGL Context Invariant Enforcement:** Enforced `m_renderAllowed` guard preventing post-shutdown render calls. Verified `cleanupRenderContext()` frees `mpv_render_context` strictly before `mpv_terminate_destroy(m_mpv)`.
  5. **Frame Capture Abort Integration:** Updated `cancelPendingCaptures()` to abort in-flight commands using `mpv_abort_async_command()`.
  6. **Sanitizer Build Configurations:** Configured `ENABLE_UBSAN`, `ENABLE_ASAN`, `ENABLE_TSAN`, and `ENABLE_WIN32_HEAP_CHECK` in `CMakeLists.txt` with mutual-exclusivity validation and documented toolchain boundary guards.
  7. **Comprehensive Teardown Test Suite:** Authored `TeardownLifecycleTest` (`tests/unit/test_teardown_lifecycle.cpp`) covering all 10 mandated scenarios (normal shutdown, playback shutdown, async stop shutdown, pending capture, 50 open/close cycles, callback suppression, render context ordering, timed worker join, timeout diagnostics, abnormal classification). 10/10 test functions passed 100%.
  8. **Full Regression Verification:** Verified entire test suite via CTest: all 19/19 targets passed 100% in 82.15 seconds.

## Next Steps

1. Present Wave 9.1 verification and implementation completion report to the user.
2. Await authorization before proceeding to **Wave 9.2: Corrupted, Fuzzed & Malformed Media Resilience**.

## Next Steps

1. Present Milestone M8 formal closure and Milestone M9 Planning Package to user.
2. Await explicit user authorization before commencing **Milestone M9: Stability, Performance & Hardening** implementation.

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
