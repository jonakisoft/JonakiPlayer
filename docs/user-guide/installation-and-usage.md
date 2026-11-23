# JonakiPlayer — Installation and User Guide

This guide covers installing, configuring, and using **JonakiPlayer 0.1.0** across Windows and Linux.

---

## 1. System Requirements

### Windows
- **Operating System:** Windows 10 (Version 21H2 or later) or Windows 11 (64-bit x86_64).
- **Graphics / Display:** DirectX 11 or OpenGL 3.3 compatible GPU for hardware-accelerated video rendering.
- **Memory:** Minimum 2 GB RAM (4 GB recommended for 4K video playback).

### Linux
- **Operating System:** Any modern 64-bit Linux distribution (Debian 12+, Ubuntu 22.04 LTS+, Fedora 39+, Arch Linux).
- **Display Server:** Wayland or X11.
- **Audio System:** PipeWire or PulseAudio.
- **Graphics:** OpenGL 3.3 / Mesa drivers with hardware decode support (VAAPI or NVDEC).

---

## 2. Windows Installation & Portable Usage

JonakiPlayer offers two distribution options for Windows: a modern **Inno Setup Installer** and a zero-dependency **Portable ZIP**.

### Option A: Inno Setup Installer (`JonakiPlayer-0.1.0-windows-x64-setup.exe`)

The Windows installer provides standard OS integration and automatic file associations.

1. Download `JonakiPlayer-0.1.0-windows-x64-setup.exe` from the GitHub release.
2. Double-click the installer to launch the setup wizard.
3. **Choose Installation Type:**
   - **Per-User (Default):** Installs into `%LOCALAPPDATA%\Programs\JonakiPlayer`. Requires **no administrator privileges** (no UAC prompt). Recommended for standard single-user desktops.
   - **All-Users:** Choose the custom install option to install into `C:\Program Files\JonakiPlayer` for all users on the machine (triggers standard Windows UAC elevation).
4. **Select Optional Tasks:**
   - Create a desktop shortcut.
   - Associate common media files (`.mp4`, `.mkv`, `.avi`, `.webm`, `.mp3`, `.flac`) with JonakiPlayer.
5. **Upgrading:** Running a newer installer over an existing installation safely preserves your settings and playback resume database.
6. **Uninstallation:** JonakiPlayer can be completely uninstalled at any time via **Windows Settings → Apps → Installed apps** or by running `unins000.exe` in the installation directory.

### Option B: Standalone Portable Package (`JonakiPlayer-0.1.0-windows-x64-portable.zip`)

The portable package requires no installation and leaves zero traces in the Windows registry or `%APPDATA%`.

1. Download `JonakiPlayer-0.1.0-windows-x64-portable.zip`.
2. Extract the archive using native Windows Explorer (right-click → **Extract All...**) or PowerShell:
   ```powershell
   Expand-Archive -Path JonakiPlayer-0.1.0-windows-x64-portable.zip -DestinationPath C:\Tools\JonakiPlayer
   ```
3. Open the extracted folder and double-click `JonakiPlayer.exe`.

#### How Portable Mode Works
The portable package includes an empty marker file named `portable.flag` adjacent to `JonakiPlayer.exe`.
- When `portable.flag` is detected, JonakiPlayer routes all application data, settings (`jonaki_settings.ini`), resume history (`MediaInfo.sdb`), custom themes, and logs into a local `data/` directory inside the player folder.
- You can move the entire folder to another machine or a USB flash drive without losing your configurations or leaving files in `%APPDATA%`.
- To switch a portable folder to standard system-integrated storage, simply delete or rename `portable.flag`.

### Microsoft Defender SmartScreen Notice
Because JonakiPlayer 0.1.0 is an independent open-source release without a commercial Authenticode code-signing certificate, Windows Defender SmartScreen may display an informational warning on first launch:
> *"Windows protected your PC — Microsoft Defender SmartScreen prevented an unrecognized app from starting."*

To run the application:
1. Click **More info**.
2. Click **Run anyway**.

#### Verifying Package Integrity
You can verify the authenticity and integrity of your downloaded files using Windows built-in `certutil`:
```cmd
certutil -hashfile JonakiPlayer-0.1.0-windows-x64-setup.exe SHA256
certutil -hashfile JonakiPlayer-0.1.0-windows-x64-portable.zip SHA256
```
Compare the resulting hash against `dist/SHA256SUMS.txt` published with the release.

---

## 3. Linux Installation & Usage

### Option A: Debian / Ubuntu Package (`jonakiplayer_0.1.0_amd64.deb`)

Designed for Debian 12 (Bookworm) and compatible Debian-based distributions (including Ubuntu 22.04 LTS+):

```bash
# Install the package and automatically resolve system dependencies
sudo apt update
sudo apt install ./jonakiplayer_0.1.0_amd64.deb
```

To remove:
```bash
sudo apt remove jonakiplayer
```

### Option B: Linux AppImage (`JonakiPlayer-0.1.0-x86_64.AppImage`)

The AppImage is a self-contained, single-file executable that runs on almost any modern 64-bit Linux distribution:

```bash
# Make the AppImage executable
chmod +x JonakiPlayer-0.1.0-x86_64.AppImage

# Run the player
./JonakiPlayer-0.1.0-x86_64.AppImage [optional_media_file_or_url]
```

### Desktop & Wayland Integration
When installed via `.deb`, JonakiPlayer registers:
- Desktop launcher in the applications menu (`/usr/share/applications/org.jonakiplayer.JonakiPlayer.desktop`).
- Scalable and raster icons across 7 hicolor directories (16x16 through 512x512).
- Native Wayland application ID (`org.jonakiplayer.JonakiPlayer`) ensuring correct taskbar grouping, app icons, and window title matching under GNOME Shell and KDE Plasma Wayland sessions.

---

## 4. Command-Line Interface (CLI)

JonakiPlayer supports standard command-line flags for file launching, instance control, hardware decoding, and automation:

```text
Usage: JonakiPlayer [options] [file_or_url]
```

| Flag | Description |
|---|---|
| `-v`, `--version` | Display application version, Git commit SHA, and exit. |
| `--new-instance` | Bypass single-instance lock and launch an independent player window. |
| `--hwdec <api>` | Force specific hardware decoding backend (`auto-safe`, `d3d11va`, `dxva2`, `vaapi`, `nvdec`, `no`). |
| `--start-muted` | Launch playback with audio muted. |
| `--loop` | Enable continuous playlist looping. |
| `--telemetry-file <path>` | Write real-time playback telemetry metrics to the specified JSON file. |
| `--telemetry-interval-ms <ms>` | Set telemetry polling interval in milliseconds (default: `5000`). |
| `--exit-after <seconds>` | Automatically terminate the player after specified seconds (useful for headless/smoke tests). |

### Single-Instance Behavior
By default, running `JonakiPlayer <file>` when an instance is already running will forward the file to the existing window via cross-platform IPC (`QLocalSocket`), bringing the existing window to the foreground without launching redundant processes. To intentionally open multiple windows, pass `--new-instance`.

### Environment Variables
- `JONAKI_THEMES_DIR`: Specify a custom directory path for loading additional themes.
- `QT_QPA_PLATFORM`: Force specific display platform on Linux (`wayland` or `xcb`).

---

## 5. Keyboard Shortcuts & Controls

JonakiPlayer faithfully matches PotPlayer's classic keyboard navigation model:

### Playback & Seeking
| Shortcut | Action |
|---|---|
| `Space` | Play / Pause toggle |
| `Left` / `Right` | Seek backward / forward 5 seconds |
| `Ctrl + Left` / `Ctrl + Right` | Seek backward / forward 30 seconds |
| `Shift + Left` / `Shift + Right` | Seek backward / forward 1 minute |
| `F` | Step forward one frame |
| `D` | Step backward one frame |
| `[` | Set A-B repeat start point (A) |
| `]` | Set A-B repeat end point (B) |
| `\` | Clear A-B repeat loop |
| `C` | Increase playback speed by +0.1x (up to 3.0x) |
| `X` | Decrease playback speed by -0.1x (down to 0.2x) |
| `Z` | Reset playback speed to 1.0x |

### Audio & Volume
| Shortcut | Action |
|---|---|
| `Up` / `Down` | Volume up / down by 5% (boosts up to 200%) |
| `M` | Mute / Unmute audio |
| `Shift + <` / `Shift + >` | Adjust audio delay (-0.05s / +0.05s) |

### Subtitles
| Shortcut | Action |
|---|---|
| `Alt + H` | Toggle subtitle visibility |
| `<` / `>` | Adjust subtitle sync delay (-0.5s / +0.5s) |

### Window & Display
| Shortcut | Action |
|---|---|
| `Enter` | Toggle Fullscreen mode |
| `F8` | Toggle Playlist drawer |
| `Ctrl + I` | Toggle video deinterlacing |
| `Ctrl + E` | Capture video frame snapshot (PNG/JPG) |
| `Ctrl + O` | Open file dialog |
| `Ctrl + U` | Open URL dialog for network streaming |
| `F5` | Open Preferences dialog |
