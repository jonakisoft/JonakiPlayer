---
updated: 2026-11-19T10:35:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M9 — Stability, Performance & Hardening (ACTIVE)
**Phase:** Phase 9 - Stability, Performance & Hardening
**Wave:** Wave 9.2 — Malformed Media Resilience & Hardware Decoder Fallback (COMPLETED & VERIFIED)
**Status:** wave-completed (Wave 9.2 completed and verified; 20/20 CTest targets passing 100%; ready for Wave 9.3 authorization)
**Plan:** Milestone M9 Implementation Plan (`docs/milestones/milestone-reports/milestone_M9_implementation_plan.md`)

## Last Action

- Completed and empirically verified **Wave 9.2: Malformed Media Resilience & Hardware Decoder Fallback**:
  1. **Clean-Room Synthetic Fuzzed Corpus (`tools/generate_fuzzed_media.py`):** Authored deterministic fuzzer generating:
     - Zero-byte (`zero_byte.mp4`), one-byte (`one_byte.mp4`), and 1MB all-zeros (`all_zeros_1mb.mp4`) assets.
     - Truncated MP4 containers (5%, 25%, 50%, 90%), truncated MKV (50%), and truncated AVI (50%).
     - Damaged container headers: bit-flipped/scrambled `ftyp`, `moov`, `EBML` signature, and `RIFF`.
     - Corrupted bitstreams: mid-stream NAL corruptions in H.264 and corrupted HEVC payloads.
     - Unsupported codecs: video-only container with unknown FourCC (`XXXX`).
     - Malformed subtitle files: corrupted UTF-8 sequences, truncated ASS style blocks, and inverted/negative timestamps.
  2. **Context-Aware Error Classification & Playback Termination (`MpvPlaybackEngine.cpp`):**
     - Extended `enum class PlaybackError` with `UnsupportedFormat`, `CorruptedMedia`, and `PrematureEof`.
     - Implemented context-aware EOF evaluation: media with known duration terminating with > 1.0s remaining triggers `PlaybackError::PrematureEof`.
     - Handled `MPV_END_FILE_REASON_REDIRECT (5)` safely without interrupting playback or corrupting state.
     - Mapped `MPV_END_FILE_REASON_ERROR (4)` and exact negative libmpv constants (`-10`, `-13`, `-14`, `-15`, `-16`, `-17`, `-18`) combined with local/remote URI checks to accurately classify `FileNotFound`, `NetworkError`, `CorruptedMedia`, `UnsupportedFormat`, and `DecoderInitializationFailed`.
     - Guaranteed clean transition to `PlaybackState::Stopped` with zero process crashes or hangs.
  3. **Hardware Decoder Fallback & Property Introspection Verification:**
     - Verified explicit software decoding (`hwdec=no` -> `hwdec-current == "no"`).
     - Verified hardware initialization on supported codecs (`hwdec=auto` on H.264).
     - Verified unavailable backend fallback (`hwdec=vaapi` on Windows falls back cleanly to software `hwdec-current == "no"`).
     - Verified unsupported profile takeover (HEVC on Haswell HD 4400 falls back to software `hwdec-current == "no"` without claiming unsupported hardware acceleration).
     - Verified corrupted bitstream error handling independent of decoder context failure.
  4. **Comprehensive Test Suite (`tests/unit/test_corrupted_media.cpp`):**
     - Authored 23 automated test cases covering all corrupted inputs, network fault injection (HTTP 404, HTTP 500, socket drops mid-chunk, invalid TLS), subtitle resilience, and hardware fallback.
     - Implemented `verifyRecovery()` asserting immediate, flawless playback of valid media after every failure scenario.
     - 23/23 tests passed 100%.
  5. **Full Regression Verification:**
     - Verified full CTest suite: all 20/20 targets passed 100% in 160.68 seconds.

## Next Steps

1. Present Wave 9.2 completion and empirical verification report to the user.
2. Await authorization before proceeding to **Wave 9.3: Long-Duration Playback, Empirical Performance Baselines & A/V Synchronization**.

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
