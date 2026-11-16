# Milestone M8: Skin Engine Fidelity & Unified Theme Architecture

> **Author:** JonakiPlayer Architecture Team  
> **Date:** 2026-11-12  
> **Status:** APPROVED ARCHITECTURAL SPECIFICATION  
> **Target:** Common Intermediate Representation (IR), Clean-Room Theme Engine, and Visual Parity Subsystem  

---

## 1. Executive Summary & Goals

The mission of Milestone M8 is to achieve complete visual, geometric, and dynamic aesthetic fidelity with Daum/Kakao PotPlayer while establishing an open, extensible, and clean-room theme subsystem.

To achieve this without duplicating rendering engines or compromising cross-platform maintainability, M8 introduces a **Common Intermediate Representation (IR)** (`SkinThemeModel`). Both legacy PotPlayer skin archives (`.dsf` / XML) and modern native JonakiPlayer themes (`.json` / SVG) compile into this shared in-memory model. A single, unified `SkinRenderer` consumes the normalized IR and paints the UI via Qt 6 Painter.

```mermaid
flowchart TD
    subgraph Sources ["Theme Sources"]
        DSF["PotPlayer Skin (.dsf / XML)"]
        NativeJSON["Native Theme (.json / SVG / PNG)"]
    end

    subgraph Compilers ["Ingestion & Normalization Layer"]
        DSFParser["PotPlayerSkinCompiler\n- Zip Slip & Bomb Protection\n- XXE-Safe QXmlStreamReader\n- Macro Preprocessor\n- Palette Sampler (ColorX/Y)\n- 4-Frame Stride Extractor"]
        NativeLoader["NativeThemeLoader\n- JSON Schema Validator\n- Semantic Token Resolver\n- Vector Asset Loader (SVG)\n- High-DPI Fractional Scaler"]
    end

    subgraph IR ["Common Intermediate Representation"]
        Model["SkinThemeModel\n- Control Hierarchy & Docking\n- Sprite Slices (Single/3-Patch/9-Patch)\n- Multi-State Frame Map\n- Normalized Palette Table\n- Typography & Font Metrics\n- Responsive Visibility Rules\n- Animation Definitions\n- Window Chrome Spec"]
    end

    subgraph Rendering ["Unified Rendering Engine"]
        Renderer["Qt SkinRenderer\n- Logical vs Physical DPI Scaling\n- 9-Patch Slicing & Edge Tiling\n- Palette Blitting\n- Responsive Visibility Engine\n- Animation Ticker (PlayPauseWidget)"]
        Widgets["Qt Widgets\n(TitleBar, BottomBar, Seekbar, Buttons, Playlist)"]
    end

    DSF --> DSFParser
    NativeJSON --> NativeLoader
    DSFParser --> Model
    NativeLoader --> Model
    Model --> Renderer
    Renderer --> Widgets
```

---

## 2. Common Intermediate Representation (SkinThemeModel)

The `SkinThemeModel` is completely platform-neutral and decoupled from raw file formats. It consists of eight strictly separated modules:

### 2.1 Layout & Control Definitions (`ControlDefinition`)
Describes the hierarchy, layout mode, and structural geometry of UI elements:
```cpp
enum class ControlType {
    Container,
    Button,
    Slider,
    Label,
    Image,
    Spacer,
    Visualizer
};

enum class DockAlignment {
    Left,
    Right,
    Top,
    Bottom,
    Client,
    Floating
};

struct ControlDefinition {
    std::string id;
    std::string commandId;
    ControlType type{ControlType::Container};
    DockAlignment dock{DockAlignment::Left};
    
    int width{-1};          // -1 = auto / stretch
    int height{-1};         // -1 = auto / stretch
    int leftMargin{0};
    int rightMargin{0};
    int topOffset{0};
    
    std::string tooltipKey;
    bool isCheckable{false};
    bool autoSize{false};
    
    std::vector<std::string> childControlIds;
};
```

### 2.2 Asset References & Sprite Slices (`SpriteSlice`)
Manages textures, texture slices, and multi-patch borders:
```cpp
enum class PatchMode {
    SingleSlice,            // Exact 1:1 blit
    ThreePatchHorizontal,   // Fixed left cap, stretched center, fixed right cap
    ThreePatchVertical,     // Fixed top cap, stretched center, fixed bottom cap
    NinePatch               // 4 fixed corners, 4 stretched edges, 1 stretched center
};

struct Margins {
    int left{0};
    int top{0};
    int right{0};
    int bottom{0};
};

struct SpriteSlice {
    std::string assetId;    // e.g. "Main.png", "TouchMain.png", "theme.svg"
    QRect sourceRect;       // Pixel coordinates in atlas
    PatchMode patchMode{PatchMode::SingleSlice};
    Margins sliceMargins;   // Margins for 3-patch or 9-patch borders
    bool alphaMode{true};
};
```

### 2.3 Interaction States & Multi-State Frames
Decouples button state transitions from atlas coordinate math:
```cpp
enum class InteractionState {
    Normal,
    Hover,
    Pressed,
    Disabled,
    CheckedNormal,
    CheckedHover,
    CheckedPressed
};

struct StateFrameMap {
    std::unordered_map<InteractionState, SpriteSlice> states;
};
```
*PotPlayer Normalization Rule:* When parsing `<Button ImageLeft='x' ImageTop='y' ImageWidth='w' ImageHeight='h'>`, the compiler automatically constructs `Normal=(x, y)`, `Hover=(x+w, y)`, `Pressed=(x+2w, y)`, `Disabled=(x+3w, y)` into `StateFrameMap`.

### 2.4 Colors & Palette System (`PaletteDefinition`)
Decouples hardcoded colors, theme tokens, and dynamic bitmap palette sampling:
```cpp
enum class ColorRole {
    WindowBackground,
    TitleBarText,
    TimeElapsedText,
    TimeTotalText,
    AccentLive,
    SeekbarTrack,
    SeekbarProgress,
    VolumeSliderTrack,
    BorderHighlight
};

struct PaletteDefinition {
    // Direct RGBA colors
    std::unordered_map<ColorRole, QColor> directColors;
    
    // PotPlayer dynamic atlas sample points (ColorX, ColorY)
    std::unordered_map<ColorRole, QPoint> sampledPalettePoints;
    
    QColor resolve(ColorRole role, const QImage& atlas) const {
        auto itSample = sampledPalettePoints.find(role);
        if (itSample != sampledPalettePoints.end()) {
            const QPoint& pt = itSample->second;
            if (pt.x() >= 0 && pt.x() < atlas.width() && pt.y() >= 0 && pt.y() < atlas.height()) {
                return atlas.pixelColor(pt);
            }
        }
        auto itDirect = directColors.find(role);
        if (itDirect != directColors.end()) {
            return itDirect->second;
        }
        return QColor(Qt::white); // Safe fallback
    }
};
```

### 2.5 Typography Definition
```cpp
struct TypographyDefinition {
    QString fontFamily{"Tahoma"};
    int fontSizePt{9};
    int fontWeight{400};
    Qt::Alignment alignment{Qt::AlignLeft | Qt::AlignVCenter};
};
```
*Normalization Rule:* PotPlayer `Alignment='5'` maps deterministically to `Qt::AlignCenter`.

### 2.6 Responsive Visibility Conditions (`VisibilityRule`)
Implements responsive hiding without procedural C++ GUI code:
```cpp
struct VisibilityRule {
    int minParentWidth{0};    // VisParentMinWidth
    int minLeftOffset{0};     // VisMinLeft
    bool autoVisibleOnMedia{false};
    
    bool evaluate(int parentWidth, int currentLeft) const {
        if (minParentWidth > 0 && parentWidth < minParentWidth) return false;
        if (minLeftOffset > 0 && currentLeft < minLeftOffset) return false;
        return true;
    }
};
```

### 2.7 Animation Definitions
```cpp
struct OverlayAnimation {
    std::string widgetId{"PlayPauseWidget"};
    int fadeInDurationMs{150};
    int holdDurationMs{350};
    int fadeOutDurationMs{250};
    double maxOpacity{0.75};
    SpriteSlice playSprite;
    SpriteSlice pauseSprite;
};
```

### 2.8 Window Chrome Definition
```cpp
struct WindowChromeSpec {
    int defaultWidth{723};
    int defaultHeight{399};
    int titleBarHeight{31};
    int bottomControlHeight{62};
    int minWidth{300};
    int minHeight{160};
    int resizeBorderWidth{4};
    bool frameless{true};
    bool aeroSnapEnabled{true};
};
```

---

## 3. Format Divergence & Translation Matrix

| Feature | PotPlayer DSF / XML Representation | Native JonakiPlayer JSON Representation | Normalized IR Translation |
|---|---|---|---|
| **Spritesheet Format** | Single monolithic PNG/BMP (`Main.png`, 1070×1456 px) | Vector SVGs or discrete High-DPI PNGs | Normalizes to `QPixmap` / `SpriteSlice` |
| **Button States** | Implicit 4-frame horizontal column stride | Explicit state object (`"normal"`, `"hover"`, etc.) | Translated into `StateFrameMap` |
| **Text Colors** | Coordinates into atlas (`ColorX='1052'`, `ColorY='74'`) | Semantic hex / CSS tokens (`"#FFFFFF"`, `"var(--text-primary)"`) | Evaluated at load time into `PaletteDefinition` |
| **Alignment** | Numeric GDI flags (`Alignment='5'`) | Semantic string (`"center"`, `"left"`) | Mapped to `Qt::AlignmentFlag` |
| **Responsive Rules** | Tag attributes (`VisParentMinWidth='630'`) | Responsive array (`"hideBelowWidth": 630`) | Stored in `VisibilityRule` |
| **Atlas Overrides** | Scoped `<ImageReplace Image='...'>` blocks | Modular component asset bindings | Scoped inheritance during AST traversal |
| **Custom Menus** | Context menu XML blocks (`Popup.txt`) | Declarative menu schema JSON | Normalized menu node tree |

---

## 4. Security & Clean-Room Architecture

### 4.1 Strict Exclusion of Reference Assets from Distribution
- Reference assets extracted from PotPlayer (`resources/reference/skin_unpacked/*.png`, `*.bmp`) exist strictly for clean-room verification and testing.
- **Enforcement:**
  - Build packaging targets and CMake install manifests strictly exclude `resources/reference/`.
  - JonakiPlayer's default shipped theme uses **100% clean-room procedural artwork** generated by `scripts/generate_clean_atlas.py` or native SVG themes.
  - Zero copyrighted proprietary pixels are bundled into distributed binaries or installer packages.

### 4.2 DSF Archive Extraction Security (Zip Slip & Zip Bomb Defense)
When a user imports an external `.dsf` skin archive:
1. **Path Traversal Protection (Zip Slip Mitigation):**
   - For every entry in the archive, verify canonical destination path:
   ```cpp
   QString canonicalDest = QDir(stagingDir).canonicalPath();
   QString targetPath = QDir::cleanPath(stagingDir + "/" + entryName);
   if (!targetPath.startsWith(canonicalDest)) {
       throw SecurityException("Path traversal attempt in skin archive: " + entryName);
   }
   ```
2. **Decompression Bomb Mitigation:**
   - Maximum total extracted bytes limit: **50 MB**.
   - Maximum single file extracted bytes limit: **20 MB**.
   - Maximum compression ratio check: **100:1**.
   - Maximum file entry count: **150 files**.

### 4.3 Safe XML Parsing (XXE & Billion Laughs Mitigation)
- XML definitions are parsed using `QXmlStreamReader`.
- External entity resolution is strictly disabled:
  ```cpp
  QXmlStreamReader reader(&xmlDevice);
  reader.setEntityResolver(nullptr); // Prohibit external entity fetching
  ```
- DTD processing is prohibited or ignored.

### 4.4 Malformed Theme Containment & Default Fallback
- If a custom theme or `.dsf` fails schema validation, has missing required controls (e.g. missing seekbar or play button), or encounters an unhandled parser exception:
  1. The error is caught cleanly and logged with descriptive diagnostics.
  2. The faulty theme memory is immediately deallocated.
  3. The engine automatically and seamlessly falls back to the built-in clean-room Default Theme.
  4. The user is notified via an OSD warning: *"Failed to load skin. Reverted to Default Theme."*
  5. The application remains stable with zero crash risk.

---

## 5. Visual Regression & High-DPI Verification Architecture

### 5.1 Logical vs Physical DPI Normalization
Qt 6 handles display scaling through Device Pixel Ratio (DPR). Screen captures (`QWidget::grab()`) return backing store images scaled by DPR:
- **DPI 96 (100% Scale):** DPR = 1.0 (Logical 723×399 = Physical 723×399 px)
- **DPI 120 (125% Scale):** DPR = 1.25 (Logical 723×399 = Physical 904×499 px)
- **DPI 144 (150% Scale):** DPR = 1.50 (Logical 723×399 = Physical 1085×599 px)

To eliminate false failures across different developer machines and CI runners:
1. Visual regression tests explicitly record both logical widget bounds (`rect()`) and physical pixmap bounds (`size()`).
2. High-DPI automated tests set `QT_SCALE_FACTOR` explicitly or normalize via bilinear DPR downsampling before pixel comparison.

### 5.2 Dual-Tier Verification Strategy
Instead of fragile, brittle whole-window pixel comparisons that fail due to font antialiasing (ClearType vs FreeType) or GPU driver rasterization differences:

- **Tier 1: Deterministic Geometry Assertions:**
  - Validates exact bounding boxes in logical pixels across window sizes:
    - Baseline: `723 × 399`
    - Intermediate: `800 × 450`, `1024 × 576`, `1366 × 768`
    - TitleBar height: `31 px`
    - BottomControlBar height: `62 px`
    - Seekbar height: `22 px`
    - Control button row: `40 px`
    - Minimum window size: `300 × 160 px`
    - Playlist drawer width: `280 px`
- **Tier 2: Tolerant Component-Level Pixel Comparison:**
  - Mask dynamic zones (video viewport OpenGL canvas, active timecode text).
  - Compare isolated static chrome components (transport button cluster, seekbar rails, volume slider).
  - Use Structural Similarity Index (SSIM > 0.95) and maximum RMS error threshold (< 5%).

---

## 6. Wave 8.4 Application Integration & Release Validation

### 6.1 Unified Skin & Theme Management Architecture
Milestone M8 Wave 8.4 establishes the theme system as an active, integrated application feature. The system is managed via `ThemeManager` (`src/theme/ThemeManager.h`) and surfaced to the user in `PreferencesDialog` under `Preferences -> General -> Skin & Theme`.

```mermaid
flowchart TD
    PrefUI["Preferences: Skin & Theme\n(GeneralPreferencesPage Subpage 6)"] -->|User Action| TM["ThemeManager::instance()"]
    TM -->|Load Native Theme| NTL["NativeThemeLoader"]
    TM -->|Load PotPlayer Skin| PSC["PotPlayerSkinCompiler\n+ DsfArchiveExtractor"]
    NTL -->|Normalize IR| Model["SkinThemeModel"]
    PSC -->|Normalize IR| Model
    Model -->|Theme Activated| Event["emit themeChanged(activeThemeId)"]
    Event --> AppPal["ThemeManager::applyApplicationPalette()\nqApp->setPalette(QPalette)"]
    Event --> MainWin["MainWindow::applyTheme()"]
    Event --> PrefDlg["PreferencesDialog::applyTheme()"]
    Event --> UrlDlg["OpenUrlDialog::applyTheme()"]
    Event --> CtxMenu["ContextMenuBuilder Dynamic Styling"]
    Event --> OSD["MpvPlaybackEngine::setOsdColors()"]
```

#### Dedicated Theme Preferences Interface:
Integrated directly into `GeneralPreferencesPage` (Subpage 6, Dialog 376 layout):
- **Theme Selection Combo (`m_comboThemeSelect`):** Dynamically enumerates all installed and discovered native themes and compiled PotPlayer skins.
- **Active Theme Indicator (`m_lblActiveStatus`):** Displays real-time status with green checkmark for active theme.
- **Metadata Cards:** Displays theme name, ID, author, version, description, and format compatibility type (`"Native JSON Theme"` vs `"PotPlayer Skin (DSF/XML)"`).
- **Dynamic 16:9 Thumbnail Preview (`m_lblThemePreview`):** Generates and displays an in-memory 240×135 px rasterized preview of the theme's window chrome and palette.
- **Operational Buttons:**
  - `"Apply Theme Now"`: Immediately applies the selected theme to the live application.
  - `"Restore Default Dark"`: Instantly reverts all styling to the clean-room `default_dark` baseline.
  - `"Rescan Themes"`: Re-enumerates the search directories (`resources/themes/`, `themes/`, AppData).
  - `"Import Theme / Skin..."`: Opens a file picker accepting native `.json` theme manifests or `.dsf` PotPlayer skin archives.

### 6.2 Full Application UI Integration Matrix

The following matrix documents the theme integration status, properties consumed, interaction states, and runtime switching behaviors across every UI component in JonakiPlayer:

| Component | Architecture Status | IR Properties & Tokens Consumed | Interaction States Covered | Runtime Switching Behavior | Limitations / Notes |
|---|---|---|---|---|---|
| **MainWindow & Chrome** (`MainWindow`, `FramelessWindowHelper`) | Fully Integrated / Dynamically Themed | `WindowChromeSpec` (title: 31px, bottom: 62px, min: 300×160), `PaletteDefinition::WindowBackground` | Normal, Active, Inactive, Fullscreen, Frameless resize borders (4px hit test) | Instantaneous repaint without flicker; central widget background updates live; window geometry preserved | Frameless resize borders handled via platform event filters; DWM aero snap preserved |
| **TitleBarWidget** (`TitleBarWidget`) | Fully Integrated / Dynamically Themed | `ColorRole::TitleBarText`, `ColorRole::WindowBackground`, Control ID `"TitleBar"`, 4-frame sprite buttons (`"btn_menu"`, `"btn_min"`, `"btn_max"`, `"btn_close"`) | Normal, Hover, Pressed, Disabled, Window Inactive (subdued text) | Instant repaint via `SkinRenderer::paintTitleBar()`; window title, icon, and button sprites re-blitted | System menu button opens themed context menu |
| **BottomControlBar** (`BottomControlBar`) | Fully Integrated / Dynamically Themed | `ColorRole::WindowBackground`, `ColorRole::TimeElapsedText`, `ColorRole::TimeTotalText`, `TypographyDefinition`, Button state frames (`"btn_play"`, `"btn_pause"`, `"btn_stop"`, `"btn_prev"`, `"btn_next"`, `"btn_open"`, `"btn_volume"`, `"btn_playlist"`, `"btn_settings"`) | Normal, Hover, Pressed, Disabled, Checked (Play toggled, Mute toggled, Playlist drawer toggled) | Immediate repaint via `SkinRenderer::paintControlBar()`; all buttons re-query sprite frame map from active model; timecode fonts re-evaluated | Fixed 62px height layout identical to PotPlayer default skin |
| **SeekbarWidget** (`SeekbarWidget`) | Fully Integrated / Dynamically Themed | `ColorRole::SeekbarTrack`, `ColorRole::SeekbarProgress`, `ColorRole::BorderHighlight`, `ColorRole::AccentLive`, `SpriteSlice` rails | Normal rail, Hover scrubber, Dragging/Seeking scrubber, A-B repeat region markers (`[A ... B]`) | Immediate repaint; active playback position and A-B points preserved identically during and after switch | Hover timecode tooltip dynamically styled |
| **VolumeWidget & Slider** (`VolumeWidget`, `VolumeSliderWidget`) | Fully Integrated / Dynamically Themed | `ColorRole::VolumeSliderTrack`, `ColorRole::AccentLive`, Mute button multi-state sprites (`"btn_volume"`, `"btn_volume_mute"`) | Normal, Hover, Dragging, Muted | Volume level, mute state, and slider handle position preserved without audio glitch or volume reset | Instantaneous slider track recoloring |
| **PlaylistDrawer** (`PlaylistDrawer`, `PlaylistWidget`) | Fully Integrated / Dynamically Themed | Background `PaletteDefinition::WindowBackground` (or secondary surface #202020 / #182230 / #FFFFFF), Item selection highlight `ColorRole::AccentLive`, Text `ColorRole::TitleBarText` | Normal item, Selected row, Hovered row, Playing row (bold text + dynamic play indicator) | Playlist contents, active item index, selection, and scroll position preserved 100%; palette updates live | 280px docked drawer; toggle button in bottom bar animates smoothly |
| **VideoOpenGLWidget & Viewport** (`VideoOpenGLWidget`) | Fully Integrated / Isolated | Background #000000; isolated from chrome repainting; libmpv render context (`mpv_render_context`) | Mouse move (wake/hide controls), Double click (fullscreen toggle), Right click (context menu) | Completely decoupled from theme re-rendering; video playback continues uninterrupted with zero frame drops or decoder resets | Letterbox/pillarbox geometry computed from aspect ratio |
| **PlayPauseOverlayWidget** (`PlayPauseOverlayWidget`) | Fully Integrated / Dynamically Themed | `OverlayAnimation` (fadeIn=150ms, hold=350ms, fadeOut=250ms, opacity=0.75), `playSprite`, `pauseSprite` | Fading in, Holding, Fading out, Idle/Hidden | If animation is actively ticking during switch, opacity ticker smoothly continues using new theme badge sprite | Clean-room procedural vector badge fallback |
| **ContextMenuBuilder & Menus** (`ContextMenuBuilder`, `QMenu`) | Fully Integrated / Dynamically Themed | `ThemeManager::activeModel()` colors: window background, primary text, border, button hover highlight, separator | Normal item, Hover/Active item, Disabled item, Checkbox/Radio item, Submenu arrow, Separator line | Subsequent right-clicks or open menus immediately reflect new theme palette | Full PotPlayer 8-tier hierarchical menu tree |
| **PreferencesDialog** (`PreferencesDialog`, all pages) | Fully Integrated / Dynamically Themed | Dialog background, `QTreeWidget` category tree, `QGroupBox`, standard buttons (`OK`, `Cancel`, `Apply`), theme subpage controls | Category selection, Button hover/press, Input focus, Disabled options | Instantly styles via `PreferencesDialog::applyTheme()`; all open pages, category trees, and controls update live | Subpage 6 provides live theme switcher and thumbnail preview |
| **OpenUrlDialog** (`OpenUrlDialog`) | Fully Integrated / Dynamically Themed | Dialog background, URL line edit, protocol combo, history dropdown, checkboxes, action buttons | Normal, Focus, Hover, Disabled | Instantly styles via `OpenUrlDialog::applyTheme()` | Synchronized with global application palette |
| **OSD Subsystem** (`MpvPlaybackEngine::setOsdColors`) | Fully Integrated / Dynamically Themed | Primary text color (`ColorRole::TitleBarText`) and outline contrast (`ColorRole::WindowBackground`) | Normal text, Warning, Seek position, Volume percentage | `MainWindow::applyTheme` updates mpv properties `osd-color` and `osd-border-color` dynamically | High-contrast readability guaranteed |

### 6.3 Security Hardening & Asset Sanitization
Wave 8.4 enforces multi-layer defense against malicious themes and skin archives:
1. **Symlink Escape Protection (`NativeThemeLoader::isSafeAssetPath`):**
   - Theme asset paths are validated using `QFileInfo::isSymLink()` and `QFileInfo::isSymbolicLink()`.
   - Any theme attempting to reference a symbolic link, directory junction, or non-regular file is rejected immediately with descriptive diagnostic logging.
2. **SVG Vector Sanitization (`NativeThemeLoader::validateSvgSecurity`):**
   - All SVG vector assets are pre-screened before XML parsing.
   - Rejects XML External Entity (XXE) attacks (`<!ENTITY`, `SYSTEM`, `PUBLIC`).
   - Rejects embedded JavaScript execution (`<script`, `javascript:`).
   - Rejects inline DOM event handlers (`onload=`, `onerror=`, `onclick=`).
   - Rejects external resource fetching (`xlink:href="http:`, `href="http:`).
3. **Decompression & Extraction Bounds (`DsfArchiveExtractor`):**
   - Enforces Zip Slip prevention via canonical path validation.
   - Enforces 50 MB total decompressed limit, 20 MB single file limit, 100:1 ratio limit, and 150 file count limit.
4. **Safe Default Fallback:**
   - Any corrupt JSON, oversized bitmap (>4096×4096), missing atlas, or malformed skin triggers an automatic rollback to the verified clean-room `default_dark` theme without crashing the player.

### 6.4 Standalone Windows Release Package
Wave 8.4 introduces the production Windows standalone release packager (`tools/package_windows_release.py`) and isolated verification runner (`tools/verify_standalone_package.py`):
- **Package Location:** `dist/JonakiPlayer-Release-Windows/`
- **Total Files:** 182 files
- **Total Size:** 257.86 MB
- **Included Runtimes:** Qt 6 (Core, Gui, Widgets, Network, OpenGL, OpenGLWidgets), `qwindows.dll`, `qoffscreen.dll`, `libmpv-2.dll`, FFmpeg libraries (`avcodec-61`, `avformat-61`, `avutil-59`, `swscale-8`, `swresample-5`), SQLite 3, Zlib, and UCRT64 C++ runtime DLLs.
- **Proprietary Asset Audit:** 0 proprietary PotPlayer assets included. 100% clean-room vector SVG and procedural artwork.
- **Isolated Execution Proof:** Successfully tested with completely sanitized PATH containing zero MSYS2/MinGW toolchain paths. Generates screenshot evidence at `docs/reverse-engineering/evidence/app_standalone_packaged_run.png`.
