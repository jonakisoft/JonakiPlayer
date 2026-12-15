#!/usr/bin/env python3
"""
Validates Linux desktop integration assets, AppStream XML, hicolor icon dimensions,
and LF line endings for bash scripts.
"""

import xml.etree.ElementTree as ET
from pathlib import Path
from PIL import Image

PROJECT_ROOT = Path(__file__).resolve().parent.parent

def main():
    print("=== Validating Linux Desktop Integration Assets ===")

    # 1. AppStream XML
    metainfo = PROJECT_ROOT / "build" / "packaging" / "linux" / "org.jonakiplayer.JonakiPlayer.metainfo.xml"
    assert metainfo.exists(), f"Missing configured AppStream metadata at {metainfo}"
    tree = ET.parse(metainfo)
    xml_root = tree.getroot()
    assert xml_root.tag == "component", f"Expected component tag, got {xml_root.tag}"
    assert xml_root.find("id").text == "org.jonakiplayer.JonakiPlayer"
    import re
    cmake_txt = (PROJECT_ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    m_ver = re.search(r"project\s*\(\s*JonakiPlayer\s+VERSION\s+([0-9.]+)", cmake_txt)
    expected_ver = m_ver.group(1) if m_ver else "0.1.4"
    rel = xml_root.find("releases").find("release")
    ver = rel.attrib.get("version")
    assert ver == expected_ver, f"Expected {expected_ver}, got {ver}"
    print(f"PASS: AppStream XML parse and version '{ver}' verified.")

    # 2. Desktop Entry
    desktop_path = PROJECT_ROOT / "packaging" / "linux" / "org.jonakiplayer.JonakiPlayer.desktop"
    desktop = desktop_path.read_text(encoding="utf-8")
    assert "[Desktop Entry]" in desktop
    assert "Exec=JonakiPlayer %U" in desktop
    assert "Icon=org.jonakiplayer.JonakiPlayer" in desktop
    assert "Type=Application" in desktop
    assert "Categories=" in desktop
    for line in desktop.splitlines():
        if line.startswith("MimeType="):
            assert line.endswith(";"), f"MimeType missing trailing semicolon: {line}"
    print(f"PASS: Desktop entry validated at {desktop_path.name}")

    # 3. Hicolor Icons
    sizes = [16, 32, 48, 64, 128, 256, 512]
    for s in sizes:
        p = PROJECT_ROOT / "packaging" / "linux" / "icons" / "hicolor" / f"{s}x{s}" / "apps" / "org.jonakiplayer.JonakiPlayer.png"
        assert p.exists(), f"Missing icon: {p}"
        im = Image.open(p)
        assert im.size == (s, s), f"Expected size ({s}, {s}), got {im.size}"
        assert p.stat().st_size > 0, f"Empty icon file: {p}"
    print("PASS: All 7 hicolor icons validated with exact dimensions.")

    # 4. Pure LF line endings on Linux shell scripts
    for sh in (PROJECT_ROOT / "packaging" / "linux").glob("*.sh"):
        raw = sh.read_bytes()
        assert b"\r\n" not in raw, f"CRLF line endings detected in {sh.name}!"
        assert b"\n" in raw, f"Missing LF line endings in {sh.name}!"
        print(f"PASS: Pure LF line endings verified for {sh.name}")

    print("ALL LINUX ASSET STATIC VALIDATIONS PASSED!")

if __name__ == "__main__":
    main()
