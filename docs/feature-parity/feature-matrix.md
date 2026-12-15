# PotPlayer Feature Parity Matrix

> **Application:** JonakiPlayer vs. Daum PotPlayer 64-bit  
> **Status:** M10 Completed + v0.1.2 PotPlayer Gap Audit & Phases A–D Remediation Verified (`23/23` CTest Targets Passing)  
> **Legend:**  
> - 🟢 **Full Parity:** Fully implemented and verified with tests.  
> - 🟡 **Partial Parity:** Implemented with minor gaps or in progress.  
> - ⚪ **Planned:** On roadmap, evidence gathered, pending implementation phase.  
> - 🔴 **Deferred / Unsupported:** Out of scope (e.g. proprietary Kakao broadcasts).  

---

## Comprehensive Feature Inventory & Parity Register

| ID | Category | Feature Name | Priority | Confidence | Evidence Status | Planned Milestone | Notes |
|---|---|---|---|---|---|---|---|
| **P-01** | Playback | Multi-format local playback (MKV, MP4, AVI, TS, WebM) | Must-have | High | [DIRECTLY-OBSERVED] | M2 🟢 | libmpv / FFmpeg integration verified with MP4/MP3 tests |
| **P-02** | Playback | Frame stepping forward (`F`) and reverse (`D`) | Must-have | High | [DIRECTLY-OBSERVED] | M2 🟢 | mpv `frame-step` / `frame-back-step` implemented in MpvPlaybackEngine |
| **P-03** | Playback | Playback speed control (0.2x–3.0x, 0.1x step, pitch scale) | Must-have | High | [DIRECTLY-OBSERVED] | M2 🟢 | mpv `speed` with `audio-pitch-correction` verified in CTest |
| **P-04** | Playback | A-B Repeat loop (`[`, `]`, `\`) with timeline markers | Should-have | High | [DIRECTLY-OBSERVED] | M7 🟢 | Points render on seekbar; boundary wrapping verified |
| **P-05** | Playback | Resume from last position & history store | Must-have | High | [DIRECTLY-OBSERVED] | M4 🟢 | SQLite `MediaInfo.sdb` schema, tested in CTest |
| **P-06** | Playback | Hardware acceleration (D3D11VA, DXVA2, VAAPI, NVDEC) | Must-have | High | [DIRECTLY-OBSERVED] | M2 🟢 | Configured via `hwdec=auto-safe`, verified with H.264/AV1 |
| **UI-01** | Window | Frameless skinnable main window (723 x 399 default) | Must-have | High | [DIRECTLY-OBSERVED] | M3 🟢 | Win32 aero-snap + Qt frameless |
| **UI-02** | Window | Custom title bar (31px) with menu & system buttons | Must-have | High | [DIRECTLY-OBSERVED] | M3 🟢 | Clean-room TitleBarWidget matching TopCommon.txt |
| **UI-03** | Window | Timeline seekbar with buffer range, chapter ticks & hover thumbnails | Must-have | High | [DIRECTLY-OBSERVED] | M3/v0.1.2 🟢 | `BottomControlBar` renders `demuxer-cache-duration`, `chapter-list` ticks, A-B markers, and async FFmpeg `ThumbnailExtractor` hover popup |
| **UI-04** | Window | Volume slider (70x10px) with mute button toggle | Must-have | High | [DIRECTLY-OBSERVED] | M3 🟢 | Integrated in seekbar row with mute toggle |
| **UI-05** | Window | Auto-hide controls in fullscreen mode | Must-have | High | [DIRECTLY-OBSERVED] | M8 🟢 | Fullscreen toggle implemented, mouse idle timer verified |
| **UI-06** | Window | Preferences dialog (751 x 564) with tree navigation | Must-have | High | [DIRECTLY-OBSERVED] | M7 🟢 | Matches 184 dialog hierarchy; Dialog 376 Skin & Theme subpage active |
| **UI-07** | Menu | Clean-room context menu hierarchy | Must-have | High | [DIRECTLY-OBSERVED] | M3 🟢 | Implemented in `ContextMenuBuilder` (`Open`, `Playback`, `Audio`, `Video`, `Subtitles`, `Playlist`, `Preferences`) modeled on `menu_hierarchy.json` |
| **PL-01** | Playlist | Collapsible / dockable playlist drawer (`F8`) | Must-have | High | [DIRECTLY-OBSERVED] | M4 🟢 | 280px drawer expanding window from 723 to 1003 px |
| **PL-02** | Playlist | Daum playlist format (`.dpl`) parser and serializer | Must-have | High | [DIRECTLY-OBSERVED] | M4 🟢 | Round-trip compatible, verified against reference DPLs |
| **PL-03** | Playlist | Drag-and-drop file, folder, and URL handling | Must-have | High | [DIRECTLY-OBSERVED] | M4 🟢 | Recursive directory scanning & queueing |
| **PL-04** | Playlist | Queue repeat (One/All/Stop) and shuffle playback | Must-have | High | [DIRECTLY-OBSERVED] | M4 🟢 | Controlled via PlaylistController |
| **SUB-01** | Subtitles | Embedded subtitle track auto-detection & switching | Must-have | High | [DIRECTLY-OBSERVED] | M5 🟢 | Track enumeration in engine, selectTrack("sub", id) |
| **SUB-02** | Subtitles | External subtitle matching (same-basename auto-load) | Must-have | High | [DIRECTLY-OBSERVED] | M5 🟢 | SubtitleManager findMatchingSubtitles (.srt, .ass, .vtt) |
| **SUB-03** | Subtitles | Real-time subtitle delay adjustment (`<` and `>`) | Must-have | High | [DIRECTLY-OBSERVED] | M5 🟢 | 0.5s offset increment with instant OSD confirmation |
| **SUB-04** | Subtitles | Subtitle style string parsing (`CaptionStyle`) | Should-have | High | [DIRECTLY-OBSERVED] | M5 🟢 | Configured in mpv sub-font, sub-color, sub-border |
| **AUD-01** | Audio | 10-Band graphic equalizer (31Hz to 16kHz) | Should-have | High | [DIRECTLY-OBSERVED] | M6 🟢 | mpv `af=equalizer` with 10 octave bands, -12dB to +12dB clamping |
| **AUD-02** | Audio | Volume normalization filter | Should-have | High | [DIRECTLY-OBSERVED] | M6 🟢 | mpv `dynaudnorm` (`f=500:g=31:p=0.95:m=10`), coexist with EQ |
| **AUD-03** | Audio | Real-time audio delay adjustment (`Shift+<`, `Shift+>`) | Must-have | High | [DIRECTLY-OBSERVED] | M6 🟢 | 0.05s offset increment with instant OSD confirmation |
| **VID-01** | Video | Aspect ratio modes (Default, 16:9, 4:3, 16:10, 1:1, custom) | Must-have | High | [DIRECTLY-OBSERVED] | M6 🟢 | `video-aspect-override`, hotkey `Ctrl+F6`, context submenu |
| **VID-02** | Video | Hardware & software deinterlacing (Off, Auto, On) | Should-have | High | [DIRECTLY-OBSERVED] | M6 🟢 | mpv `deinterlace`, hotkey `Ctrl+I`, verified with interlaced test asset |
| **VID-03** | Video | Frame capture to PNG/JPG (`Ctrl+E`) | Should-have | High | [DIRECTLY-OBSERVED] | M7 🟢 | Managed async ops, safe thread coordination, clipboard cleanup |
| **ADV-01** | Streaming | HTTP/HTTPS/HLS network stream playback | Should-have | High | [DIRECTLY-OBSERVED] | M7 🟢 | Stream loading via URL, TLS cert validation, URL redaction |
| **ADV-02** | Streaming | YouTube URL playback via yt-dlp integration | Nice-to-have | Medium | [INFERRED] | M7 🟢 | yt-dlp hook in libmpv |
| **SK-01** | Skins | PotPlayer DSF Archive & Layout Parser | Must-have | High | [DIRECTLY-OBSERVED] | M8 🟢 | Secure .dsf extraction, Zip Slip/bomb guards, XML parsing, ColorX/ColorY palette sampling |
| **SK-02** | Skins | Live Multi-State Sprite Blitting (Supported Controls) | Must-have | High | [DIRECTLY-OBSERVED] | M8 🟢 | 4-state button strides blitted to TitleBar and BottomControlBar via SkinButton with native QPushButton fallback |
| **SK-03** | Skins | Clean-Room Native JSON Theme Engine | Must-have | High | [DIRECTLY-OBSERVED] | M8 🟢 | JSON v1.0 schema, semantic color tokens, transactional switching with atomic rollback, 3 production themes |
| **SK-04** | Skins | Arbitrary / Complex PotPlayer Skin Directives | Nice-to-have | Medium | [DIRECTLY-OBSERVED] | M8 🟡 | Supported window controls render sprites; arbitrary layout scripts, complex composite scrollbars, and legacy dialog overlays approximated via Qt standard widgets |
| **SK-05** | Skins | Unified Skin & Theme Preferences UI | Must-have | High | [DIRECTLY-OBSERVED] | M8 🟢 | Dialog 376 layout in Preferences -> General -> Skin & Theme |
| **SK-06** | Release | Standalone Windows Distribution Bundle | Must-have | High | [DIRECTLY-OBSERVED] | M8 🟢 | 0 proprietary assets, complete DLL deployment, verified on isolated PATH |
| **NAV-01** | Navigation | Jump to Time dialog (`G`), Chapter menu & `.pbf` bookmarks | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | `JumpToTimeDialog`, `BookmarkManager` (`.pbf` I/O), and `Playback -> Chapters` submenu |
| **INFO-01** | Diagnostics | Media / System Info dialog (`Ctrl+F1`) & Copy Info | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | Tabbed `MediaInfoDialog` displaying container, video, audio, subtitle tracks, and live playback telemetry |
| **SUB-05** | Subtitles | Secondary subtitle (`secondary-sid`), Subtitle Browser (`Alt+E`) & reload (`Ctrl+Alt+Y`) | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | `MpvPlaybackEngine::selectSecondarySubtitle`, `SubtitleBrowserDialog`, extended `CaptionStyle` (bold/italic/opaque box/shadow/margins) |
| **AUD-04** | Audio | Output device enumeration, S/PDIF passthrough & external audio (`audio-add`) | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | `audio-device-list`, `audio-channels`, `audio-spdif`, and `AudioPreferencesPage` sync |
| **VID-04** | Video | Clean-room GLSL pixel shaders (`S`), flip/stretch & stream recording | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | 6 shaders under `resources/shaders/`, `hflip`/`vflip`/`video-scale-x`/`y`, `stream-record`, and sequential capture (`Ctrl+G`) |
| **PL-05** | Playlist | Multi-tab persistent `.dpl` albums, `.m3u` export, duration column & sort modes | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | Persistent tabs under `<appDataDir>/playlists/`, multi-select `Del`, Add Folder/URL, Save `.dpl`/`.m3u` |
| **INP-01** | Input/CLI | Editable ActionManager hotkeys (`[Hotkeys]`), Win32 media keys & extended `CmdLine64` flags | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.2 🟢 | 65+ actions, conflict-checked hotkey editor, `WM_APPCOMMAND`, `/current`, `/insert`, `/sort`, `/randomize`, `/aud=`, `/headers=`, `-` stdin |
| **AUD-05** | Audio | Custom EQ presets (`[AudioCustomEqPresets]`), Control Box 10-band EQ & Audio Effects (`af`) | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.3 🟢 | Crystal, Denoise, Echo, Voice Removal/Emphasis, Swap L/R, Channel Output, custom EQ save/delete |
| **VID-05** | Video | Stackable GLSL shaders (12 total), `Manage Filters...` (`Ctrl+F`) & Thumbnail Sheet (`Alt+N`) | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.3 🟢 | Dynamic shader scanning, multi-shader stack, `FilterManagerDialog`, PNG/JPG/BMP capture, 4x4 contact sheet |
| **SUB-06** | Subtitles | Embedded track browser, `.sub`/`.smi`, `.srt` export & `Copy Current Subtitle` (`Ctrl+Shift+C`) | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.3 🟢 | FFmpeg embedded subtitle extraction, active-cue highlight, inline edit, `sub-text` clipboard copy |
| **PL-06** | Playlist | Playback Queue (`Alt+Q`), album rename, file location/path & ext/size/date sorting | Should-have | High | [DIRECTLY-OBSERVED] | v0.1.3 🟢 | FIFO `m_playbackQueue` with `[Q#]` badges, nonexistent cleanup, custom window size (`0`), Compact Audio Mode (`Alt+M`), Finish/Sleep Timer (`Ctrl+Alt+A`), `src/platform/` |
| **OUT-01** | Cloud | Daum/Kakao live broadcast streaming & chat room | Out-of-scope | Low | [UNRESOLVED] | Deferred | Commercial proprietary service |
| **OUT-02** | Ads | Commercial advertising popups & banners | Out-of-scope | None | [DIRECTLY-OBSERVED] | Excluded | Adware non-goal (SPEC.md) |
