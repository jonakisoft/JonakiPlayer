#!/usr/bin/env python3
"""
Generates standard Freedesktop hicolor PNG icons from resources/icons/icon.png.
"""

from pathlib import Path
from PIL import Image

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC_ICON = PROJECT_ROOT / "resources" / "icons" / "icon.png"
ICONS_BASE = PROJECT_ROOT / "packaging" / "linux" / "icons" / "hicolor"
SIZES = [16, 32, 48, 64, 128, 256, 512]

def main():
    if not SRC_ICON.exists():
        raise FileNotFoundError(f"Source icon not found at {SRC_ICON}")

    img = Image.open(SRC_ICON)
    print(f"Loaded source icon: {SRC_ICON} ({img.size[0]}x{img.size[1]})")

    for s in SIZES:
        dest_dir = ICONS_BASE / f"{s}x{s}" / "apps"
        dest_dir.mkdir(parents=True, exist_ok=True)
        dest_file = dest_dir / "org.jonakiplayer.JonakiPlayer.png"
        resized = img.resize((s, s), Image.Resampling.LANCZOS)
        resized.save(dest_file, "PNG", optimize=True)
        print(f"Generated: {dest_file} ({dest_file.stat().st_size} bytes, size={resized.size})")

if __name__ == "__main__":
    main()
