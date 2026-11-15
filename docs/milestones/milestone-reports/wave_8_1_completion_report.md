# Milestone M8 Wave 8.1 Completion Report
## Skin Parser Expansion, Secure DSF Archive Ingestion & Dynamic Palette Sampling

> **Milestone:** M8 — High-Fidelity Custom Skin Engine  
> **Wave:** 8.1 — Skin Parser Expansion & Palette Sampling  
> **Date:** 2026-11-15  
> **Status:** COMPLETED & EMPIRICALLY VERIFIED  
> **Test Pass Rate:** 100% (14/14 CTest suites passed; 19/19 new Wave 8.1 unit tests passed)

---

## 1. Executive Summary

Wave 8.1 has been successfully executed, delivering a robust, clean-room, security-hardened skin ingestion and parsing architecture for JonakiPlayer. The implementation strictly adheres to the finalized M8 Skin & Theme Architecture (`docs/architecture/m8_skin_and_theme_architecture.md`) and the empirical findings in `skin_directive_inventory.json` and `skin-compatibility-audit.md`.

Key achievements:
1. **Secure DSF Archive Extractor (`DsfArchiveExtractor`):** Full ZIP extraction engine with defense-in-depth mitigations against Zip Slip path traversal, absolute/drive paths, decompression bombs (50 MB total, 20 MB per file, 150 files, 100:1 ratio), and case-insensitive duplicate collisions, utilizing atomic directory staging.
2. **Expanded XML Skin Parser (`SkinParser`):** Added parsing for `<ImageReplace>`, `<Image>`, `<SubImage>`, and `<PlayPauseWidget>`, with scoped atlas inheritance stacks, macro preprocessor branching (`#if`, `#elif`, `#else`, `#endif`), and safe XML entity policies.
3. **Dynamic Palette Sampling (`PaletteSampler`):** Clean-room pixel sampling from active texture atlases (`Main.png`), supporting normal, hover, pressed, and disabled states with 64-bit coordinate caching, bounds validation, and deterministic fallbacks.
4. **Alignment & Responsive Visibility:** Implemented `Alignment='5'` centered alignment and container-aware visibility evaluation (`VisParentMinWidth`, `VisMinLeft`).
5. **AST Compilation & Indexing (`PotPlayerSkinCompiler`):** Unified AST traversal resolving palette coordinates and bidirectional command indexing supporting both primary `CmdID` and secondary `AltCmdID`.
6. **Empirical Verification:** 19 dedicated unit test cases added in `SkinDirectiveTest`, and all 14 project CTest targets passing with zero regressions.

---

## 2. Detailed Technical Breakdown

### 2.1 Secure Archive Ingestion (`DsfArchiveExtractor`)
- **Location:** `src/ui/DsfArchiveExtractor.h`, `src/ui/DsfArchiveExtractor.cpp`
- **ZIP Engine:** Implemented header parsing (Local File Headers, Central Directory Headers, End of Central Directory Record) and raw deflate decompression using `zlib` (`inflateInit2` with `-MAX_WBITS`).
- **Security Invariants & Defenses:**
  - **Zip Slip Prevention:** Enforces canonical path verification (`isPathSafe`) ensuring entries cannot escape target boundaries via `..` or relative tricks.
  - **Absolute / Drive Letter Rejection:** Strips or outright rejects entries starting with `/`, `\`, `C:`, or UNC shares (`//`, `\\`).
  - **Decompression Bomb Limits:**
    - Max total uncompressed size: **50 MB**
    - Max individual file size: **20 MB**
    - Max file count: **150 files**
    - Max expansion ratio: **100:1** (checked before and during streaming inflation)
  - **Duplicate Entry Detection:** Case-insensitive canonical hash set prevents duplicate collisions and zip overwrite exploits.
  - **Atomic Promotion:** Extracts into an isolated `QTemporaryDir` on the same filesystem, and moves/promotes to target directory only upon complete validation.

### 2.2 XML Skin Parser Expansion (`SkinParser`)
- **Location:** `src/ui/SkinParser.h`, `src/ui/SkinParser.cpp`
- **Newly Implemented Directives:**
  - `<ImageReplace Image='...' AlphaMode='...'>`: Sets active texture atlas for nested child nodes via a scoped inheritance stack (`AtlasScope`).
  - `<Image>` & `<SubImage>`: Captures static visual elements, alignments, and sprite coordinates.
  - `<PlayPauseWidget>`: Captures play and pause sprite coordinates for centered overlay animation.
- **Enhanced Attributes:**
  - `Alignment`: Evaluated via `contentAlignment()`. `Alignment='5'` mapped to `Qt::AlignCenter` (`DT_CENTER | DT_VCENTER`).
  - `VisParentMinWidth` & `VisMinLeft`: Evaluated via `isVisibleAt(parentWidth, currentLeft)`.
  - `AltCmdID`: Captured on buttons for secondary right-click action mappings.
- **Robustness & Entity Security:**
  - Configured `QXmlStreamReader` to reject DTD/external entity resolution.
  - Malformed XML or duplicate attributes generate structured diagnostic warnings without crashing or throwing unhandled exceptions.

### 2.3 Dynamic Atlas Palette Sampling (`PaletteSampler`)
- **Location:** `src/ui/PaletteSampler.h`, `src/ui/PaletteSampler.cpp`
- **Coordinate Lookups:** Samples 24-bit/32-bit RGB values directly from loaded PNG/BMP atlases.
- **State Offsets:**
  - Normal: `(colorX, colorY)`
  - Hover: `overColorX/Y` if specified; otherwise samples normal.
  - Pressed: `pushColorX/Y` if specified; otherwise samples normal.
  - Disabled: `dimColorX/Y` if specified; otherwise samples normal.
- **Performance & Safety:**
  - Fast 64-bit packed key `(uint64_t(x) << 32) | uint32_t(y)` LRU/hash cache avoids repetitive QImage pixel lookups.
  - Transparent or out-of-bounds pixels fall back to deterministic default colors (`#E0E0E0`).
  - Validated against reference pixels in `Main.png`:
    - Primary Text: `(1052, 74)` -> `#FFFFFF`
    - Accent: `(864, 127)` -> `#FF3217`
    - Inactive / Total Time: `(875, 528)` -> `#777777`

### 2.4 AST Compilation (`PotPlayerSkinCompiler`)
- **Location:** `src/ui/PotPlayerSkinCompiler.h`, `src/ui/PotPlayerSkinCompiler.cpp`
- Sequentially parses skin layout definitions (`Common.txt`, `VideoSkin.xml`, `TopCommon.txt`, `BottomVideo.txt`, `Popup.txt`, etc.).
- Recursively resolves palette coordinates across all AST nodes, assigning concrete `QColor` values to `resolvedTextColor`, `resolvedOverColor`, etc.
- Indexes all elements into `m_elementsByCmdId` by both primary `CmdID` and secondary `AltCmdID`.

---

## 3. Test Verification & Empirical Evidence

### 3.1 SkinDirectiveTest Suite Results (19/19 Passed)
Command: `.\build\tests\SkinDirectiveTest.exe`
```
********* Start testing of TestSkinDirectives *********
Config: Using QtTest library 6.12.0, Qt 6.12.0 (x86_64-little_endian-llp64 shared (dynamic) release build; by GCC 16.2.0), windows 10
PASS   : TestSkinDirectives::initTestCase()
PASS   : TestSkinDirectives::testArchiveExtractorValidArchive()
PASS   : TestSkinDirectives::testArchiveExtractorZipSlipTraversalRejected()
PASS   : TestSkinDirectives::testArchiveExtractorAbsoluteAndDrivePathRejected()
PASS   : TestSkinDirectives::testArchiveExtractorDecompressionBombRejected()
PASS   : TestSkinDirectives::testArchiveExtractorDuplicateEntriesRejected()
PASS   : TestSkinDirectives::testArchiveExtractorMalformedArchive()
PASS   : TestSkinDirectives::testNewlySupportedDirectivesParsed()
PASS   : TestSkinDirectives::testNestedLayoutAndImageReplaceScope()
PASS   : TestSkinDirectives::testMacroPreprocessingConditions()
PASS   : TestSkinDirectives::testMalformedXmlDiagnosticsNoCrash()
PASS   : TestSkinDirectives::testUnsupportedAttributeAudit()
PASS   : TestSkinDirectives::testPaletteSamplerBasicLookupAndCache()
PASS   : TestSkinDirectives::testPaletteSamplerStateColorVariants()
PASS   : TestSkinDirectives::testPaletteSamplerOutOfBoundsAndTransparentFallback()
PASS   : TestSkinDirectives::testAlignmentMapping()
PASS   : TestSkinDirectives::testResponsiveVisibilityRules()
PASS   : TestSkinDirectives::testPotPlayerSkinCompilerReferenceSkin()
PASS   : TestSkinDirectives::cleanupTestCase()
Totals: 19 passed, 0 failed, 0 skipped, 0 blacklisted, 905ms
********* Finished testing of TestSkinDirectives *********
```

### 3.2 Full Project Regression Test Run (14/14 Passed)
Command: `ctest --test-dir build --output-on-failure`
```
Test project F:/Projects/JonakiPlayer/build
      Start  1: SettingsTest
 1/14 Test  #1: SettingsTest .....................   Passed    0.10 sec
      Start  2: PlaybackEngineMockTest
 2/14 Test  #2: PlaybackEngineMockTest ...........   Passed    0.08 sec
      Start  3: MpvPlaybackIntegrationTest
 3/14 Test  #3: MpvPlaybackIntegrationTest .......   Passed    3.03 sec
      Start  4: SkinParserTest
 4/14 Test  #4: SkinParserTest ...................   Passed    0.34 sec
      Start  5: PlaylistTest
 5/14 Test  #5: PlaylistTest .....................   Passed    0.32 sec
      Start  6: SubtitleTest
 6/14 Test  #6: SubtitleTest .....................   Passed    4.35 sec
      Start  7: AudioVideoFilterTest
 7/14 Test  #7: AudioVideoFilterTest .............   Passed    1.83 sec
      Start  8: PreferencesDialogTest
 8/14 Test  #8: PreferencesDialogTest ............   Passed    0.56 sec
      Start  9: FrameCaptureTest
 9/14 Test  #9: FrameCaptureTest .................   Passed   10.40 sec
      Start 10: OpenUrlDialogTest
10/14 Test #10: OpenUrlDialogTest ................   Passed    0.54 sec
      Start 11: NetworkStreamingTest
11/14 Test #11: NetworkStreamingTest .............   Passed    7.68 sec
      Start 12: HwdecProfileTest
12/14 Test #12: HwdecProfileTest .................   Passed    7.56 sec
      Start 13: ABRepeatTest
13/14 Test #13: ABRepeatTest .....................   Passed    4.35 sec
      Start 14: SkinDirectiveTest
14/14 Test #14: SkinDirectiveTest ................   Passed    0.42 sec

100% tests passed out of 14

Total Test time (real) =  41.61 sec
```

---

## 4. Clean-Room & Security Verification

1. **No Binary Code Ingestion:** No proprietary PotPlayer `.exe` or `.dll` binaries, decompiled source, or copyrighted code was used or added to the codebase. All logic was clean-room engineered from reverse-engineered specifications.
2. **Packaging Isolation:** Reference skin files in `resources/reference/` are explicitly excluded from distribution installer packaging rules.
3. **Security Audits:**
   - Path sanitization prevents directory traversal attacks via malicious `.dsf` skins.
   - Decompression bounds prevent memory exhaustion and disk exhaustion denial-of-service.
   - Restrictive XML entity rules prevent external XML entity injection (XXE).

---

## 5. Next Steps

With Wave 8.1 fully completed, verified, and locked:
- **Wave 8.2 (Skin Rendering & Frame Blitting):**
  - Implement 4-frame button sprite extraction and rendering.
  - Implement 3-patch and 9-patch slice rendering for `<Static>` borders and window frames.
  - Implement `<PlayPauseWidget>` animation overlay (150ms in, 350ms hold, 250ms out).
  - Implement custom composite `<ScrollBar>` rendering from `ScrollBar.bmp`.
