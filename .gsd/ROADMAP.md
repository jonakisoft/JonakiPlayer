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
- [x] **Phase 9: Stability, Performance & Hardening** (Milestone M9) 🟢
- [ ] **Phase 10: Packaging & Cross-Platform Release** (Milestone M10) 🟡 *(Waves 10.1–10.4 Completed; Wave 10.5 Pending)*

---

## Phase 10 Breakdown: Packaging & Cross-Platform Release (In Progress)

- **Goal:** Build production releases, cross-platform installers, portable packages, and release CI workflows across Windows and Linux.
- [x] **Wave 10.1: Application Release Readiness (Cross-Platform Core)** 🟢
  - Single-source versioning (`0.1.0`), embedded Windows application manifest (`PerMonitorV2`), cross-platform single-instance IPC (`SingleInstanceGuard`), centralized path resolution & portable mode (`AppPaths`), developer path elimination, and `ReleaseReadinessTest` (#23 in CTest).
- [x] **Wave 10.2: Windows Portable Refinement & Inno Setup Installer** 🟢
  - Root `LICENSE` (GPL-3.0), `THIRD_PARTY_NOTICES.txt`, canonical staging pipeline (`stage-windows-x64`), portable ZIP distribution with standard Deflate compression (`JonakiPlayer-0.1.0-windows-x64-portable.zip`), Inno Setup 6 installer (`JonakiPlayer-0.1.0-windows-x64-setup.exe`), `SHA256SUMS.txt`, and automated isolated-PATH lifecycle verification (`tools/verify_standalone_package.py`).
- [x] **Wave 10.3: Linux Release Readiness & Packaging Engineering** 🟢
  - Linux desktop integration (`org.jonakiplayer.JonakiPlayer.desktop`, AppStream metadata, 7 hicolor icon sizes), CMake `GNUInstallDirs`, Linux RPATH hygiene, CPack DEB configuration with dynamic `shlibdeps`, AppImage build recipe, and package verification script.
- [x] **Wave 10.4: Cross-Platform CI, Automated Release Pipeline & Remote CI Verification** 🟢
  - Hardened Windows packaging scripts for dynamic CI runners, created `.github/workflows/windows-ci.yml`, added Debian 12 Bookworm container and Ubuntu 22.04 AppImage jobs to `linux-ci.yml`, authored `release.yml` draft release pipeline, and validated workflow YAML syntax/LF.
- [ ] **Wave 10.5: Release Documentation, Manual Debian Desktop / 2-Hour Soak Validation & M10 Closure** ⚪
  - User documentation, changelog, Debian desktop validation, 2-hour soak verification, and release tagging.
