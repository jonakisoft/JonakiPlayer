# Wave 10.2 Completion Report — Windows Portable Refinement & Inno Setup Installer

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering  
**Wave:** Wave 10.2 — Windows Portable Refinement & Installer Engineering  
**Date:** 2026-11-23  
**Status:** **COMPLETED & EMPIRICALLY VERIFIED**  
**CTest Suite:** 23/23 targets passing (100% pass rate in 166.18s)  
**Verification Suite:** All standalone package verifications passed (zero toolchain leaks, complete portable & installer lifecycles verified)

---

## 1. Executive Summary

Wave 10.2 establishes reproducible, clean-room audited, distributable Windows release artifacts for JonakiPlayer:
1. **Third-Party License & Distribution Notices:** Authored root [`LICENSE`](file:///F:/Projects/JonakiPlayer/LICENSE) (GPL-3.0) and [`packaging/THIRD_PARTY_NOTICES.txt`](file:///F:/Projects/JonakiPlayer/packaging/THIRD_PARTY_NOTICES.txt) detailing bundled open-source components (Qt 6 LGPLv3/GPLv3, libmpv GPLv2+/LGPLv2.1+, FFmpeg/MSYS2 multimedia codecs, SQLite, zlib, OpenSSL, MinGW runtime with GCC Exception), MSYS2 source offer terms, and `TDR-011` clean-room isolation assertions.
2. **Canonical Staging Pipeline (`stage-windows-x64`):** Refactored [`tools/package_windows_release.py`](file:///F:/Projects/JonakiPlayer/tools/package_windows_release.py) to support `--mode [stage|portable|installer|all]`, `--build-dir`, and `--dist-dir`, reading the project version dynamically from `CMakeLists.txt`. It stages the executable, runs `windeployqt`, bundles `platforms/qoffscreen.dll`, copies clean-room themes into `<stage>/themes/` (eliminating redundant `resources/themes/`), copies license notices, and resolves 147 transitive non-system runtime DLLs via `objdump -p` from MSYS2 UCRT64.
3. **True Portable ZIP Package:** Generated [`dist/JonakiPlayer-0.1.0-windows-x64-portable.zip`](file:///F:/Projects/JonakiPlayer/dist/JonakiPlayer-0.1.0-windows-x64-portable.zip) (95.79 MB) containing the complete standalone runtime along with a root `portable.flag` marker.
4. **Inno Setup 6 Installer:** Authored [`packaging/windows/jonaki.iss`](file:///F:/Projects/JonakiPlayer/packaging/windows/jonaki.iss) and compiled [`dist/JonakiPlayer-0.1.0-windows-x64-setup.exe`](file:///F:/Projects/JonakiPlayer/dist/JonakiPlayer-0.1.0-windows-x64-setup.exe) (69.85 MB) via Inno Setup 6.7.3. The installer targets 64-bit Windows 10+, defaults to per-user install (`PrivilegesRequired=lowest`), provides opt-in video/audio file associations (`.mp4`, `.mkv`, `.avi`, `.mov`, `.webm`, `.mp3`, `.flac`, `.wav`, `.aac`, `.m4a`, `.ogg`), desktop icon task, and guarantees user data preservation.
5. **Cryptographic Checksums:** Generated [`dist/SHA256SUMS.txt`](file:///F:/Projects/JonakiPlayer/dist/SHA256SUMS.txt) capturing SHA-256 digests for all distribution artifacts.
6. **Automated Isolated-PATH Verification Suite:** Upgraded [`tools/verify_standalone_package.py`](file:///F:/Projects/JonakiPlayer/tools/verify_standalone_package.py) to run end-to-end testing on a strictly sanitized `PATH` (`<appDir>;C:\Windows\System32...`) with isolated fake `APPDATA`/`LOCALAPPDATA` user profiles, validating portable zero-APPDATA data routing, silent installer setup, standard APPDATA data routing, in-place upgrade sentinel file preservation, and clean uninstallation.

---

## 2. Release Artifact Inventory

| Artifact | Size | SHA-256 Digest | Description |
|---|---|---|---|
| `JonakiPlayer-0.1.0-windows-x64-portable.zip` | 95.79 MB | `9d59c4eff0189422d8957a3c5f26376e4410b32578a066eb1dc183f14ebb23ec` | Standalone portable archive with `portable.flag` marker. Zero `%APPDATA%` writes. |
| `JonakiPlayer-0.1.0-windows-x64-setup.exe` | 69.85 MB | `391dcf1ce9585a28f987ccee4865adc71a015ca8ed2ccefbbd3c910a1779dc60` | Inno Setup 6 installer. Per-user default, opt-in file associations, clean uninstall. |
| `SHA256SUMS.txt` | 178 B | — | Cryptographic integrity checksums for distribution artifacts. |

---

## 3. Files Created & Modified

| File | Status | Description |
|---|---|---|
| [`LICENSE`](file:///F:/Projects/JonakiPlayer/LICENSE) | Created | GNU General Public License v3.0 full legal text. |
| [`packaging/THIRD_PARTY_NOTICES.txt`](file:///F:/Projects/JonakiPlayer/packaging/THIRD_PARTY_NOTICES.txt) | Created | Detailed third-party open source notices, license terms, clean-room disclaimer, and MSYS2 source offer. |
| [`packaging/windows/jonaki.iss`](file:///F:/Projects/JonakiPlayer/packaging/windows/jonaki.iss) | Created | Inno Setup 6 script with parameterized preprocessor variables, x64 architecture lock, per-user privileges, and opt-in file associations. |
| [`tools/package_windows_release.py`](file:///F:/Projects/JonakiPlayer/tools/package_windows_release.py) | Modified | Refactored with CLI flags (`--mode [stage\|portable\|installer\|all]`), dynamic version extraction, canonical staging tree, 7z/zipfile compression, ISCC invocation, and SHA256SUMS generation. |
| [`tools/verify_standalone_package.py`](file:///F:/Projects/JonakiPlayer/tools/verify_standalone_package.py) | Modified | Enhanced automated verification: SHA-256 checksum audit, portable extraction and isolated execution (zero APPDATA leakage), silent installer execution, standard APPDATA routing, upgrade sentinel preservation, and clean uninstallation. |

---

## 4. Empirical Verification Results

### 4.1 Checksums Audit (`SHA256SUMS.txt`)
```
--- 1. Verifying SHA256SUMS.txt Checksums ---
  PASS: JonakiPlayer-0.1.0-windows-x64-portable.zip matches SHA-256 (9d59c4eff0189422...)
  PASS: JonakiPlayer-0.1.0-windows-x64-setup.exe matches SHA-256 (391dcf1ce9585a28...)
```

### 4.2 Portable Distribution Verification
- **Environment:** Strictly sanitized `PATH`:
  `C:\Users\User\AppData\Local\Temp\jonaki_verify_portable_...;C:\Windows\System32;C:\Windows;C:\Windows\System32\Wbem`
- **Clean-Room Audit:** Zero `.dsf`, `.bmp`, or `main.png` files found in extracted archive.
- **CLI Check:**
  ```
  $ JonakiPlayer.exe --version
  JonakiPlayer 0.1.0 (fbeba15)
  ```
- **Execution & Capture:** Offscreen headless launch captured `docs/reverse-engineering/evidence/portable_verification_run.png` (6,974 bytes).
- **Data Isolation:**
  - Files created in `<extracted>/data/`: `JonakiPlayer.log`, `MediaInfo.sdb`.
  - Files created in fake user `APPDATA`: **0** (verified empty directory).
  - Outcome: **100% portable isolation; zero host leakage.**

### 4.3 Inno Setup Installer Lifecycle Verification
- **Silent Installation:**
  Command: `JonakiPlayer-0.1.0-windows-x64-setup.exe /VERYSILENT /CURRENTUSER /DIR=<temp_dir> /NOICONS /NORESTART /SUPPRESSMSGBOXES`
  - Result: Returned exit code 0.
  - Installed layout: `JonakiPlayer.exe` and `unins000.exe` present; `portable.flag` absent.
- **Execution & Data Routing:**
  - Executed on sanitized `PATH`.
  - Confirmed `<temp_dir>/data/` was NOT created.
  - Confirmed fake `APPDATA/JonakiPlayer` created containing `JonakiPlayer.log` and `MediaInfo.sdb`.
- **In-Place Upgrade Data Preservation:**
  - Placed sentinel file: `APPDATA/JonakiPlayer/user_sentinel_database.db` (`IMPORTANT_USER_PLAYBACK_HISTORY_SENTINEL`).
  - Executed silent upgrade over existing installation.
  - Verified sentinel file preserved intact.
- **Clean Uninstallation:**
  Command: `unins000.exe /VERYSILENT /NORESTART /SUPPRESSMSGBOXES`
  - Result: Application binary `JonakiPlayer.exe` cleanly deleted.
  - User sentinel database in `APPDATA/JonakiPlayer` remained intact (user playback history preserved).

### 4.4 Full Regression Test Suite Pass (23 Targets)
```
Test project F:/Projects/JonakiPlayer/build
      Start  1: SettingsTest
 1/23 Test  #1: SettingsTest .....................   Passed    0.06 sec
...
23/23 Test #23: ReleaseReadinessTest .............   Passed    0.76 sec

100% tests passed out of 23
Total Test time (real) = 166.18 sec
```

---

## 5. Architectural & Technical Decisions (`TDR`)

- **`TDR-023` (Single Canonical Windows Staging Architecture):** Windows portable and installer artifacts are built strictly from a shared canonical staging directory (`dist/stage-windows-x64/`). Theme assets live strictly in `<stage>/themes/`, eliminating redundant nested theme copies.
- **`TDR-024` (Per-User Default Inno Setup Engineering):** The Inno Setup installer defaults to non-elevated per-user installation (`PrivilegesRequired=lowest`), allowing installation in `{autopf}\JonakiPlayer` without administrator rights. Opt-in file associations avoid hijacking user extensions. Uninstall guarantees preservation of `%APPDATA%\JonakiPlayer`.

---

## 6. Next Steps

With Wave 10.2 complete and fully verified, proceed to **Milestone M10 — Wave 10.3: Linux Release Readiness & Packaging Engineering**:
- Author Linux desktop integration assets: `packaging/linux/com.jonakiplayer.JonakiPlayer.desktop` and `packaging/linux/com.jonakiplayer.JonakiPlayer.metainfo.xml`.
- Define standard CMake `install()` targets for Linux binaries, desktop entry, AppStream metadata, themes, and scalable SVG/PNG icons.
- Configure CPack generators (`TGZ` portable tarball and `.deb` / `.rpm` packages) with proper dependencies (`libmpv2`, `qt6-base`, `qt6-svg`).
- Validate Linux CI build and packaging in `.github/workflows/linux-ci.yml`.
