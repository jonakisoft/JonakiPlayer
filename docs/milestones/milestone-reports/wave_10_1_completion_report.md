# Wave 10.1 Completion Report — Application Release Readiness (Cross-Platform Core)

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering  
**Wave:** Wave 10.1 — Application Release Readiness  
**Date:** 2026-11-23  
**Status:** **COMPLETED & EMPIRICALLY VERIFIED**  
**CTest Suite:** 23/23 targets passing (100% pass rate in 163.75s)

---

## 1. Executive Summary

Wave 10.1 eliminates core application-level packaging blockers across Windows and Linux, preparing JonakiPlayer for distribution packaging and installer engineering in subsequent M10 waves:
1. **Single-Source Versioning (`0.1.0`):** Established `project(JonakiPlayer VERSION 0.1.0)` in `CMakeLists.txt` as the sole version source of truth, synchronizing C++, Qt, Win32 PE resource metadata, and CLI flags.
2. **Centralized Path Resolution & Portable Mode (`AppPaths`):** Created `AppPaths` supporting 3-tier user data routing (`portable.flag` -> `<appDir>/data`, local INI -> `<appDir>`, standard -> `AppDataLocation`).
3. **Hardcoded Developer Path Elimination:** Completely purged `"F:/Projects/JonakiPlayer/resources/themes"` from `ThemeManager.cpp`, verifying 0 occurrences of local absolute drive paths remain anywhere in `src/`.
4. **Windows Application Manifest:** Embedded `jonaki.manifest` declaring `PerMonitorV2` DPI awareness, Windows 10/11 compatibility (`{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}`), Common Controls v6, `asInvoker`, and `longPathAware`.
5. **Cross-Platform Single-Instance IPC (`SingleInstanceGuard`):** Built local IPC forwarding via `QLocalServer`/`QLocalSocket` with automated test bypass and stale socket recovery.
6. **Automated Test Target:** Registered and verified `ReleaseReadinessTest` (#23 in CTest) passing 12/12 scenarios.

---

## 2. Changes Made & Files Modified/Created

| File | Status | Description |
|---|---|---|
| [`CMakeLists.txt`](file:///F:/Projects/JonakiPlayer/CMakeLists.txt) | Modified | Added Git commit short-SHA detection, configured `Version.h.in` and `jonaki.rc.in`, added `AppPaths` and `SingleInstanceGuard` sources, copied themes to build output. |
| [`src/core/Version.h.in`](file:///F:/Projects/JonakiPlayer/src/core/Version.h.in) | Created | CMake version header template exposing macros and `std::string_view` version/commit constants. |
| [`src/core/Constants.h`](file:///F:/Projects/JonakiPlayer/src/core/Constants.h) | Modified | Derived `APP_VERSION` from `Jonaki::VERSION_STRING`. |
| [`resources/icons/jonaki.manifest`](file:///F:/Projects/JonakiPlayer/resources/icons/jonaki.manifest) | Created | Windows application manifest (UTF-8) with Common Controls v6, `PerMonitorV2`, OS compatibility, and `asInvoker`. |
| [`resources/icons/jonaki.rc.in`](file:///F:/Projects/JonakiPlayer/resources/icons/jonaki.rc.in) | Created | CMake template generating `jonaki.rc` with synchronized version numbers and manifest embedding (`1 24`). |
| [`src/core/AppPaths.h`](file:///F:/Projects/JonakiPlayer/src/core/AppPaths.h) | Created | Centralized path resolution header and pure injectable routing methods. |
| [`src/core/AppPaths.cpp`](file:///F:/Projects/JonakiPlayer/src/core/AppPaths.cpp) | Created | 3-tier data routing implementation (`portable.flag`, `JonakiPlayer.ini`, `AppDataLocation`). |
| [`src/application/SingleInstanceGuard.h`](file:///F:/Projects/JonakiPlayer/src/application/SingleInstanceGuard.h) | Created | Header for user-scoped single-instance IPC coordinator. |
| [`src/application/SingleInstanceGuard.cpp`](file:///F:/Projects/JonakiPlayer/src/application/SingleInstanceGuard.cpp) | Created | IPC argument transmission, ACK handshake, stale socket cleanup, and bypass rules. |
| [`src/application/main.cpp`](file:///F:/Projects/JonakiPlayer/src/application/main.cpp) | Modified | Early `--version` / `-v` CLI handler printing version string without constructing GUI; exit code forwarding. |
| [`src/application/JonakiApplication.h`](file:///F:/Projects/JonakiPlayer/src/application/JonakiApplication.h) | Modified | Registered `init(int* exitCode)` and `handleForwardedArguments` slot. |
| [`src/application/JonakiApplication.cpp`](file:///F:/Projects/JonakiPlayer/src/application/JonakiApplication.cpp) | Modified | Integrated `AppPaths` for logging/settings, wired single-instance guard, and window activation on argument receipt. |
| [`src/theme/ThemeManager.h`](file:///F:/Projects/JonakiPlayer/src/theme/ThemeManager.h) | Modified | Declared `addSearchPath(const QString& path)`. |
| [`src/theme/ThemeManager.cpp`](file:///F:/Projects/JonakiPlayer/src/theme/ThemeManager.cpp) | Modified | Removed `"F:/Projects/..."` hardcoded path; integrated `AppPaths::userThemesDir()`, `JONAKI_THEMES_DIR`, and `addSearchPath`. |
| [`src/ui/MainWindow.cpp`](file:///F:/Projects/JonakiPlayer/src/ui/MainWindow.cpp) | Modified | Replaced hardcoded `AppDataLocation` resume database resolution with `AppPaths::resumeDbPath()`. |
| [`tests/unit/test_theme_manager.cpp`](file:///F:/Projects/JonakiPlayer/tests/unit/test_theme_manager.cpp) | Modified | Removed fallback `"F:/Projects/..."` hardcoded path; uses `themes/`, `resources/themes/`, and `JONAKI_THEMES_DIR`. |
| [`tests/unit/test_release_readiness.cpp`](file:///F:/Projects/JonakiPlayer/tests/unit/test_release_readiness.cpp) | Created | 12 automated unit test scenarios validating versioning, `AppPaths`, theme discovery, single-instance IPC, and bypass rules. |
| [`tests/CMakeLists.txt`](file:///F:/Projects/JonakiPlayer/tests/CMakeLists.txt) | Modified | Added `ReleaseReadinessTest` target (#23) and updated tests with `AppPaths.cpp` and `JONAKI_THEMES_DIR` environment. |
| [`.gsd/STATE.md`](file:///F:/Projects/JonakiPlayer/.gsd/STATE.md) | Modified | Updated project state with Wave 10.1 completion and active architectural decisions TDR-020 to TDR-022. |
| [`docs/memory/next-actions.md`](file:///F:/Projects/JonakiPlayer/docs/memory/next-actions.md) | Modified | Recorded Wave 10.1 completion; set Wave 10.2 as next action. |

---

## 3. Empirical Verification Results

### 3.1 CLI Version Output
```
$ cmd /c "set PATH=C:\msys64\ucrt64\bin;%PATH% & build\JonakiPlayer.exe --version"
JonakiPlayer 0.1.0 (fbeba15)

$ cmd /c "set PATH=C:\msys64\ucrt64\bin;%PATH% & build\JonakiPlayer.exe -v"
JonakiPlayer 0.1.0 (fbeba15)
```
- Exit code: `0` (exits cleanly without opening GUI window or touching single-instance IPC).

### 3.2 Embedded Windows Application Manifest Verification
Inspected `build/JonakiPlayer.exe` for embedded XML tokens:
```python
PerMonitorV2 found: True
asInvoker found: True
supportedOS found: True
Common-Controls found: True
```
- Verified: Manifest successfully embedded by `windres` as resource `1 24`.

### 3.3 Zero Hardcoded Local Paths in `src/`
```powershell
Select-String -Path src\*.cpp, src\*.h, src\*\*.cpp, src\*\*.h -Pattern "F:/Projects|F:\\Projects"
# Output: (zero results)
```
- Verified: All local drive paths completely eliminated from production source code.

### 3.4 ReleaseReadinessTest Unit Suite (#23)
```
********* Start testing of ReleaseReadinessTest *********
Config: Using QtTest library 6.12.0, Qt 6.12.0
PASS   : ReleaseReadinessTest::initTestCase()
PASS   : ReleaseReadinessTest::testVersionConsistency()
PASS   : ReleaseReadinessTest::testAppPathsStandardMode()
PASS   : ReleaseReadinessTest::testAppPathsPortableFlagMode()
PASS   : ReleaseReadinessTest::testAppPathsPortableIniMode()
PASS   : ReleaseReadinessTest::testAppPathsLiveOverride()
PASS   : ReleaseReadinessTest::testThemeDiscoveryWithoutHardcodedPath()
PASS   : ReleaseReadinessTest::testUserThemesDiscovery()
PASS   : ReleaseReadinessTest::testSingleInstancePrimaryAndSecondary()
PASS   : ReleaseReadinessTest::testSingleInstanceStaleSocketRecovery()
PASS   : ReleaseReadinessTest::testSingleInstanceBypassRules()
PASS   : ReleaseReadinessTest::cleanupTestCase()
Totals: 12 passed, 0 failed, 0 skipped, 0 blacklisted, 594ms
********* Finished testing of ReleaseReadinessTest *********
```

### 3.5 Full CTest Regression Pass (23 Targets)
Command: `ctest --test-dir build --output-on-failure`
```
100% tests passed out of 23
Total Test time (real) = 163.75 sec
```

---

## 4. Platform Verification Status

| Subsystem / Capability | Windows 10 Host | Linux Status | Evidence / Notes |
|---|---|---|---|
| Single-source versioning (`Version.h`) | **Verified** | **Portable** | Clean C++20 standard header generated via CMake `configure_file`. |
| Windows manifest (`PerMonitorV2`) | **Verified** | N/A (Windows-only) | Embedded via `jonaki.rc.in` resource `1 24`. |
| `AppPaths` 3-tier portable routing | **Verified** | **Portable** | Uses Qt `QStandardPaths` and file checks (`portable.flag`/`JonakiPlayer.ini`). |
| Theme discovery without hardcoded path | **Verified** | **Portable** | Standard Linux prefix `/usr/share/jonaki/themes` and `AppPaths::userThemesDir()`. |
| Single-instance IPC (`QLocalServer`) | **Verified** | **Portable** | Uses Qt Network `QLocalServer`/`QLocalSocket` (named pipe on Win, domain socket on Linux). |
| 23/23 CTest Regression Suite | **Verified (163.75s)** | **Pending CI Push** | All existing M0–M9 tests passing 100% with zero regressions. |
