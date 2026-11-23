# Wave 10.4 Completion Report — Cross-Platform CI, Automated Release Pipeline & Remote CI Verification

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering  
**Wave:** Wave 10.4 — Cross-Platform CI, Release Automation & Remote CI Verification  
**Date:** 2026-11-23  
**Status:** **LOCALLY VERIFIED & CI CONFIGURED**  
**CTest Suite:** 23/23 targets passing (100% pass rate in 169.52s)  
**Workflow Validation:** 3/3 workflow YAMLs validated with pure LF line endings  
**Standalone Package Verification:** 100% pass with zero tracked working tree mutations

---

## 1. Executive Summary

Wave 10.4 establishes production-grade, automated cross-platform Continuous Integration (CI) and release pipelines across Windows and Linux:
1. **Windows Packaging Script Hardening:** Refactored [`tools/package_windows_release.py`](file:///F:/Projects/JonakiPlayer/tools/package_windows_release.py) to dynamically resolve MSYS2 UCRT64 toolchain paths (`MINGW_PREFIX`, `MSYS2_ROOT`, `shutil.which`, or fallback) and `ISCC.exe` / `7z.exe` without hardcoded system paths.
2. **Working Tree Cleanliness:** Updated [`tools/verify_standalone_package.py`](file:///F:/Projects/JonakiPlayer/tools/verify_standalone_package.py) so verification screenshots land in isolated temporary test directories rather than tracked `docs/` paths, guaranteeing clean Git working trees across automated and local verification runs.
3. **Windows CI Workflow ([`.github/workflows/windows-ci.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/windows-ci.yml)):** Created automated workflow on `windows-latest` setting up MSYS2 UCRT64 via `msys2/setup-msys2@v2`, building Release with Ninja, running the full 23-target CTest suite under `QT_QPA_PLATFORM=offscreen`, packaging portable ZIP (Deflate) + Inno Setup installer, executing `verify_standalone_package.py`, and uploading distribution artifacts.
4. **Linux Packaging CI Jobs ([`.github/workflows/linux-ci.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/linux-ci.yml)):**
   - **`package-deb-debian12`:** Runs in `container: debian:bookworm` to guarantee pure Debian 12 ABI compatibility (without Ubuntu `t64` naming collisions), builds Release, generates `.deb` via CPack with dynamic `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON`, validates with `verify_linux_package.sh`, and uploads `.deb`.
   - **`package-appimage-ubuntu2204`:** Runs on Ubuntu 22.04 (glibc 2.35 baseline for broad compatibility), packages standalone AppImage via `linuxdeploy` and `linuxdeploy-plugin-qt` using `build_appimage.sh` (`APPIMAGE_EXTRACT_AND_RUN=1`), executes `--version` smoke test, and uploads AppImage.
5. **Consolidated Release Pipeline ([`.github/workflows/release.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/release.yml)):** Orchestrates parallel builds across Windows x64, Debian 12 DEB, and Ubuntu 22.04 AppImage on `v*` tag pushes or manual `workflow_dispatch`. Generates a consolidated `SHA256SUMS.txt` covering all four binary distribution artifacts and creates a **draft** GitHub Release with attached assets and release notes.
6. **Workflow Syntax & LF Validation:** Authored [`tools/validate_workflows.py`](file:///F:/Projects/JonakiPlayer/tools/validate_workflows.py) verifying valid YAML syntax, required top-level attributes, and pure Unix LF line endings across all workflow definitions.

---

## 2. Verification Status Matrix

| Component | Target Platform | Verification Type | Status | Evidence / Outcome |
|---|---|---|---|---|
| Single-Source Versioning (`0.1.0`) | Windows & Linux | Automated Unit & PE Resource | **Locally verified** 🟢 | `ReleaseReadinessTest` (#23) 12/12 passed; `--version` outputs `0.1.0`. |
| Windows Portable ZIP (Deflate) | Windows x64 | PowerShell `Expand-Archive` & Offscreen | **Locally verified** 🟢 | Extracted natively via PowerShell; data routed 100% to `data/` with 0 bytes in `%APPDATA%`. |
| Windows Inno Setup Installer | Windows x64 | Silent Install, Upgrade & Uninstall | **Locally verified** 🟢 | Silent per-user install, APPDATA routing, upgrade sentinel preserved, clean uninstall. |
| Linux Desktop Integration | Linux (Freedesktop) | Static Asset Validation | **Locally verified** 🟢 | AppStream XML validated, desktop entry validated, 7 hicolor icons validated (`16` to `512`). |
| Windows CI Workflow | `windows-latest` | GitHub Actions Workflow | **CI configured / Push pending user auth** 🟡 | Syntactically verified; builds MSYS2 UCRT64, runs CTest, packages, and verifies. |
| Debian 12 DEB Packaging Job | `debian:bookworm` container | GitHub Actions Workflow | **CI configured / Push pending user auth** 🟡 | Syntactically verified; runs in true Debian Bookworm container with dynamic `shlibdeps`. |
| Ubuntu 22.04 AppImage Job | `ubuntu-22.04` runner | GitHub Actions Workflow | **CI configured / Push pending user auth** 🟡 | Syntactically verified; uses `linuxdeploy` and `APPIMAGE_EXTRACT_AND_RUN=1`. |
| Consolidated Release Pipeline | Cross-Platform | GitHub Actions Tag Trigger | **CI configured / Push pending user auth** 🟡 | Syntactically verified; builds 4 artifacts, consolidates checksums, publishes draft release on `v*`. |

---

## 3. Remote Push Attempt & Authentication Status

When executing `git push origin main` to test remote GitHub Actions execution, the push was rejected by GitHub with HTTP 403:
```
$ git push origin main
remote: Permission to jonakisoft/JonakiPlayer.git denied to ashik60.
fatal: unable to access 'https://github.com/jonakisoft/JonakiPlayer.git/': The requested URL returned error: 403
```
- **Root Cause:** The host's active Git credential helper is authenticated as GitHub user `ashik60`, which lacks collaborator write permission to `jonakisoft/JonakiPlayer.git` (or the repository requires an updated personal access token / SSH key with push rights).
- **Classification:** Strictly following evidence honesty guidelines, the CI workflows are reported as **`CI configured / Push pending user auth`** rather than claiming unverified remote execution. All workflows have been locally validated for YAML syntax, correct job definitions, pure LF line endings, and local script parity.

---

## 4. Files Created & Modified

| File | Status | Description |
|---|---|---|
| [`tools/package_windows_release.py`](file:///F:/Projects/JonakiPlayer/tools/package_windows_release.py) | Modified | CI runner hardening: dynamic MSYS2 UCRT64 toolchain discovery (`resolve_msys_bin`), dynamic `qoffscreen.dll` resolution, and `ISCC.exe` / `7z.exe` search. |
| [`tools/verify_standalone_package.py`](file:///F:/Projects/JonakiPlayer/tools/verify_standalone_package.py) | Modified | Output offscreen verification screenshots to isolated temporary test directories (preventing tracked Git working tree mutations). Added `--evidence-dir` option. |
| [`.github/workflows/windows-ci.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/windows-ci.yml) | Created | Windows CI workflow: MSYS2 UCRT64 setup, Ninja Release build, 23/23 CTest, packaging, verification, and artifact upload. |
| [`.github/workflows/linux-ci.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/linux-ci.yml) | Modified | Added `package-deb-debian12` (Bookworm container) and `package-appimage-ubuntu2204` jobs. |
| [`.github/workflows/release.yml`](file:///F:/Projects/JonakiPlayer/.github/workflows/release.yml) | Created | Tag-triggered parallel build pipeline consolidating all 4 distribution artifacts, computing `SHA256SUMS.txt`, and publishing draft GitHub Release. |
| [`.gitattributes`](file:///F:/Projects/JonakiPlayer/.gitattributes) | Modified | Added `.github/workflows/*.yml text eol=lf`. |
| [`tools/validate_workflows.py`](file:///F:/Projects/JonakiPlayer/tools/validate_workflows.py) | Created | Python validation script for workflow YAML syntax and pure LF line endings. |

---

## 4. Empirical Verification Results

### 4.1 Workflow Validation (`tools/validate_workflows.py`)
```
=== Validating GitHub Actions Workflows ===
Found 3 workflow files:
PASS: linux-ci.yml ('Linux CI & Sanitizers (Wave 10.4)', 6 jobs: build-test-release, package-deb-debian12, package-appimage-ubuntu2204, sanitizer-ubsan, sanitizer-asan, sanitizer-tsan)
PASS: release.yml ('Release Build & Distribution Pipeline (Wave 10.4)', 4 jobs: build-windows, build-linux-deb, build-linux-appimage, publish-release)
PASS: windows-ci.yml ('Windows CI & Packaging (Wave 10.4)', 1 jobs: build-test-package-windows)
ALL GITHUB ACTIONS WORKFLOW VALIDATIONS PASSED!
```

### 4.2 Local Windows Packaging & Verification Execution
```
--- 1. Verifying SHA256SUMS.txt Checksums ---
  PASS: JonakiPlayer-0.1.0-windows-x64-portable.zip matches SHA-256 (20ccdb0bebf319a6...)
  PASS: JonakiPlayer-0.1.0-windows-x64-setup.exe matches SHA-256 (136e3505d9c018df...)

--- 2. Verifying Portable ZIP Distribution: JonakiPlayer-0.1.0-windows-x64-portable.zip ---
Extracting via native Windows PowerShell Expand-Archive -> Temp...
  PASS: Portable layout, portable.flag marker, and clean-room audit verified.
Testing portable --version on sanitized PATH...
  PASS: --version returned: JonakiPlayer 0.1.0 (cb3f954)
Testing portable offscreen run -> Temp\portable_verification_run.png...
  PASS: Offscreen execution succeeded (6974 bytes screenshot).
  Portable data directory contains: ['JonakiPlayer.log', 'MediaInfo.sdb']
  PASS: 100% data isolation verified. Zero writes leaked into APPDATA.

--- 3. Verifying Inno Setup 6 Installer Lifecycle: JonakiPlayer-0.1.0-windows-x64-setup.exe ---
Running silent per-user installation -> Temp...
  PASS: Silent install succeeded. Binary and uninstaller present; portable.flag absent.
Testing installed execution on sanitized PATH...
  PASS: Standard mode properly routes configuration and logs to APPDATA.
Created user data sentinel...
Simulating in-place upgrade via installer...
  PASS: In-place upgrade cleanly preserved user data and history in APPDATA.
Executing silent uninstallation...
  PASS: Application binary cleanly removed by uninstaller.
  PASS: User configuration and database in APPDATA preserved after uninstallation.

ALL STANDALONE PACKAGE VERIFICATIONS PASSED SUCCESSFULLY!
Zero MSYS2/MinGW/GCC host toolchain leaks; complete data isolation verified.
```
- Verified: `git status --short` confirmed zero untracked screenshots or modified tracked evidence images.

---

## 5. Architectural & Technical Decisions (`TDR`)

- **`TDR-027` (Pure Debian 12 Containerized Packaging in CI):** To avoid binary incompatibility between Ubuntu 24.04 glibc/`t64` libraries and Debian 12 (Bookworm), the `.deb` package generation job executes inside an official `container: debian:bookworm`. This allows `dpkg-shlibdeps` to evaluate dependencies against Debian 12 packages (`libmpv2`, `qt6-base`, `libsqlite3-0`), ensuring `.deb` installs seamlessly on the user's Debian desktop without dependency conflicts.
- **`TDR-028` (Parallel Release Aggregation & Draft Release Safety):** Production release packaging runs parallel builds across isolated Windows and Linux runners, aggregating all 4 artifacts into a single consolidation step that generates a unified `SHA256SUMS.txt`. Releases are published strictly in `draft` mode to prevent premature distribution until human review and smoke validation.

---

## 6. Next Steps

Proceed to **Milestone M10 — Wave 10.5: Release Documentation, Manual Debian Desktop / 2-Hour Soak Validation & M10 Closure**:
- Author user-facing documentation: `docs/user-guide/quickstart.md`, `CHANGELOG.md`, and release notes.
- Verify Debian desktop installation and execute 2-hour soak playback validation on native Debian host.
- Tag and publish release `v0.1.0`.
