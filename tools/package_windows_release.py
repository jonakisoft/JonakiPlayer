#!/usr/bin/env python3
"""
JonakiPlayer - Windows Release Packaging Script
Supports staging, portable ZIP packaging, Inno Setup installer compilation,
and SHA-256 checksum generation.
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

def resolve_msys_bin() -> Path:
    """Dynamically discover MSYS2 UCRT64/MinGW bin directory."""
    if "MINGW_PREFIX" in os.environ:
        p = Path(os.environ["MINGW_PREFIX"]) / "bin"
        if p.is_dir():
            return p

    if "MSYS2_ROOT" in os.environ:
        p = Path(os.environ["MSYS2_ROOT"]) / "ucrt64" / "bin"
        if p.is_dir():
            return p

    for tool in ("objdump.exe", "objdump", "windeployqt.exe", "windeployqt"):
        which = shutil.which(tool)
        if which:
            p = Path(which).resolve().parent
            if (p / "objdump.exe").exists() or (p / "objdump").exists():
                return p

    standard = Path(r"C:\msys64\ucrt64\bin")
    if standard.is_dir():
        return standard

    return standard

MSYS_BIN = resolve_msys_bin()
PROJECT_ROOT = Path(__file__).resolve().parent.parent

# Known Windows system DLLs to ignore during dependency resolution
SYSTEM_DLLS = {
    "kernel32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "ole32.dll",
    "oleaut32.dll", "advapi32.dll", "imm32.dll", "comdlg32.dll", "ws2_32.dll",
    "ntdll.dll", "d3d11.dll", "dxgi.dll", "uxtheme.dll", "version.dll",
    "dwmapi.dll", "shcore.dll", "winmm.dll", "avrt.dll", "opengl32.dll",
    "d3d9.dll", "bcrypt.dll", "crypt32.dll", "secur32.dll", "wldap32.dll",
    "setupapi.dll", "cfgmgr32.dll", "hid.dll", "iphlpapi.dll", "dnsapi.dll",
    "mpr.dll", "userenv.dll", "netapi32.dll", "dwrite.dll", "mscms.dll"
}

def get_project_version(project_root: Path) -> str:
    """Extract project version from CMakeLists.txt."""
    cmake_path = project_root / "CMakeLists.txt"
    if not cmake_path.exists():
        return "0.1.3"
    content = cmake_path.read_text(encoding="utf-8")
    m = re.search(r"project\s*\(\s*JonakiPlayer\s+VERSION\s+([0-9.]+)", content, re.MULTILINE)
    if m:
        return m.group(1)
    return "0.1.3"

def get_pe_dependencies(pe_path: Path) -> set:
    """Uses objdump -p to extract DLL Name imports from a PE binary."""
    objdump = MSYS_BIN / "objdump.exe"
    if not objdump.exists():
        objdump_which = shutil.which("objdump")
        if objdump_which:
            objdump = Path(objdump_which)
        else:
            return set()
    try:
        res = subprocess.run([str(objdump), "-p", str(pe_path)], capture_output=True, text=True, check=True)
    except Exception:
        return set()
    dlls = set()
    for line in res.stdout.splitlines():
        m = re.search(r"DLL Name:\s+([^\s]+)", line)
        if m:
            dlls.add(m.group(1))
    return dlls

def find_iscc() -> Path | None:
    """Locate Inno Setup 6 ISCC.exe compiler."""
    candidates = [
        shutil.which("iscc"),
        shutil.which("ISCC"),
        Path(os.environ.get("LOCALAPPDATA", "")) / "Programs" / "Inno Setup 6" / "ISCC.exe",
        Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Inno Setup 6" / "ISCC.exe",
        Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "Inno Setup 6" / "ISCC.exe",
    ]
    for c in candidates:
        if c:
            p = Path(c)
            if p.is_file() and os.access(p, os.X_OK):
                return p
    return None

def find_7z() -> Path | None:
    """Locate 7-Zip 7z.exe."""
    candidates = [
        shutil.which("7z"),
        shutil.which("7za"),
        Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "7-Zip" / "7z.exe",
        Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "7-Zip" / "7z.exe",
    ]
    for c in candidates:
        if c:
            p = Path(c)
            if p.is_file() and os.access(p, os.X_OK):
                return p
    return None

def calculate_sha256(file_path: Path) -> str:
    """Compute hex SHA-256 digest of a file."""
    h = hashlib.sha256()
    with open(file_path, "rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()

def audit_clean_room(directory: Path) -> None:
    """Verify clean-room integrity (TDR-011): fail if proprietary or reference assets exist."""
    print(f"Auditing directory for proprietary assets: {directory}")
    violations = []
    for f in directory.rglob("*"):
        if f.is_file():
            name_lower = f.name.lower()
            if name_lower.endswith(".dsf") or name_lower == "main.png" or name_lower.endswith(".bmp"):
                violations.append(str(f))
            elif "reference" in str(f.parent).lower() and ("skin" in str(f.parent).lower() or "pot" in str(f.parent).lower()):
                violations.append(str(f))

    if violations:
        print(f"CRITICAL AUDIT FAILURE (TDR-011): Forbidden reference assets found in package:\n{violations}")
        sys.exit(2)
    print("Audit PASS: Zero proprietary PotPlayer assets found (TDR-011 compliant).")

def stage_package(build_dir: Path, dist_dir: Path, version: str) -> Path:
    """Assemble canonical staging tree at dist_dir/stage-windows-x64."""
    build_exe = build_dir / "JonakiPlayer.exe"
    if not build_exe.exists():
        print(f"Error: {build_exe} does not exist. Build JonakiPlayer first.")
        sys.exit(1)

    stage_dir = dist_dir / "stage-windows-x64"
    print(f"\n--- 1. Creating Canonical Staging Directory: {stage_dir} ---")
    if stage_dir.exists():
        print(f"Cleaning existing staging directory: {stage_dir}")
        shutil.rmtree(stage_dir)
    stage_dir.mkdir(parents=True, exist_ok=True)

    target_exe = stage_dir / "JonakiPlayer.exe"
    print(f"Copying {build_exe} -> {target_exe}")
    shutil.copy2(build_exe, target_exe)

    # 1. Run windeployqt
    windeployqt = MSYS_BIN / "windeployqt.exe"
    if not windeployqt.exists():
        which_wdq = shutil.which("windeployqt")
        if which_wdq:
            windeployqt = Path(which_wdq)
    env = os.environ.copy()
    env["PATH"] = str(MSYS_BIN) + os.pathsep + env.get("PATH", "")

    print(f"Running windeployqt on {target_exe}...")
    cmd = [
        str(windeployqt),
        "--no-translations",
        "--compiler-runtime",
        str(target_exe)
    ]
    subprocess.run(cmd, env=env, check=True)

    # Ensure qoffscreen.dll and qwindows.dll are present in platforms/
    platforms_dir = stage_dir / "platforms"
    platforms_dir.mkdir(parents=True, exist_ok=True)
    qoffscreen_candidates = [
        MSYS_BIN.parent / "share" / "qt6" / "plugins" / "platforms" / "qoffscreen.dll",
        MSYS_BIN.parent / "plugins" / "platforms" / "qoffscreen.dll",
        MSYS_BIN / "platforms" / "qoffscreen.dll",
        Path(r"C:\msys64\ucrt64\share\qt6\plugins\platforms\qoffscreen.dll")
    ]
    qoffscreen_src = None
    for cand in qoffscreen_candidates:
        if cand.exists():
            qoffscreen_src = cand
            break

    if qoffscreen_src and not (platforms_dir / "qoffscreen.dll").exists():
        print(f"Bundling platforms/qoffscreen.dll from {qoffscreen_src}...")
        shutil.copy2(qoffscreen_src, platforms_dir / "qoffscreen.dll")

    # 2. Copy clean-room themes & shaders into stage/
    themes_src = PROJECT_ROOT / "resources" / "themes"
    themes_dest = stage_dir / "themes"
    if themes_src.exists():
        print(f"Copying themes from {themes_src} -> {themes_dest}")
        shutil.copytree(themes_src, themes_dest)

    shaders_src = PROJECT_ROOT / "resources" / "shaders"
    shaders_dest = stage_dir / "shaders"
    if shaders_src.exists():
        print(f"Copying shaders from {shaders_src} -> {shaders_dest}")
        shutil.copytree(shaders_src, shaders_dest)

    # 3. Copy license notices
    notices_src = PROJECT_ROOT / "packaging" / "THIRD_PARTY_NOTICES.txt"
    if notices_src.exists():
        shutil.copy2(notices_src, stage_dir / "THIRD_PARTY_NOTICES.txt")
    license_src = PROJECT_ROOT / "LICENSE"
    if license_src.exists():
        shutil.copy2(license_src, stage_dir / "LICENSE")

    # 4. Transitive non-system DLL dependencies from MSYS2 UCRT64
    print("Resolving transitive DLL dependencies via objdump...")
    copied_dlls = set()
    processed_binaries = set()

    while True:
        current_binaries = list(stage_dir.glob("**/*.exe")) + list(stage_dir.glob("**/*.dll"))
        unprocessed = [b for b in current_binaries if b not in processed_binaries]
        if not unprocessed:
            break

        for bin_file in unprocessed:
            processed_binaries.add(bin_file)
            needed_dlls = get_pe_dependencies(bin_file)
            for dll_name in needed_dlls:
                dll_lower = dll_name.lower()
                if dll_lower in SYSTEM_DLLS or dll_lower.startswith("api-ms-win-") or dll_lower.startswith("ext-ms-win-"):
                    continue

                dest_dll = stage_dir / dll_name
                if not dest_dll.exists():
                    src_dll = MSYS_BIN / dll_name
                    if src_dll.exists():
                        shutil.copy2(src_dll, dest_dll)
                        copied_dlls.add(dll_name)
                    else:
                        print(f"Warning: Could not locate required DLL: {dll_name} (needed by {bin_file.name})")

    print(f"Successfully copied {len(copied_dlls)} runtime DLL dependencies into staging.")

    # 5. Clean-room audit
    audit_clean_room(stage_dir)

    # Verify portable.flag is NOT in staging
    if (stage_dir / "portable.flag").exists():
        (stage_dir / "portable.flag").unlink()

    print(f"Staging tree ready at: {stage_dir}")
    return stage_dir

def create_portable_zip(stage_dir: Path, dist_dir: Path, version: str) -> Path:
    """Produce JonakiPlayer-<version>-windows-x64-portable.zip containing portable.flag."""
    print(f"\n--- 2. Creating Portable ZIP Distribution ---")
    portable_root = dist_dir / f"JonakiPlayer-{version}-windows-x64-portable"
    if portable_root.exists():
        shutil.rmtree(portable_root)
    
    print(f"Copying staging files -> {portable_root}")
    shutil.copytree(stage_dir, portable_root)

    # Place empty portable.flag marker
    portable_flag = portable_root / "portable.flag"
    print(f"Placing portable marker: {portable_flag}")
    portable_flag.touch()

    # Re-verify audit on portable directory
    audit_clean_room(portable_root)

    zip_file = dist_dir / f"JonakiPlayer-{version}-windows-x64-portable.zip"
    if zip_file.exists():
        zip_file.unlink()

    seven_zip = find_7z()
    if seven_zip:
        print(f"Using 7-Zip ({seven_zip}) with standard Deflate compression (-mm=Deflate -mx=9)...")
        cmd = [
            str(seven_zip),
            "a",
            "-tzip",
            "-mm=Deflate",
            "-mx=9",
            str(zip_file),
            "*"
        ]
        subprocess.run(cmd, cwd=str(portable_root), check=True)
    else:
        print("7-Zip not found; falling back to Python zipfile (ZIP_DEFLATED)...")
        with zipfile.ZipFile(zip_file, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
            for item in portable_root.rglob("*"):
                if item.is_file():
                    arcname = item.relative_to(portable_root)
                    zf.write(item, arcname)

    # Clean up intermediate portable uncompressed directory
    shutil.rmtree(portable_root)

    zip_size_mb = zip_file.stat().st_size / (1024 * 1024)
    print(f"Portable ZIP successfully generated: {zip_file} ({zip_size_mb:.2f} MB)")
    return zip_file

def compile_installer(stage_dir: Path, dist_dir: Path, version: str) -> Path | None:
    """Compile Inno Setup 6 installer executable."""
    print(f"\n--- 3. Compiling Inno Setup 6 Installer ---")
    iscc = find_iscc()
    if not iscc:
        print("ERROR: Inno Setup 6 compiler (ISCC.exe) not found.")
        return None

    iss_script = PROJECT_ROOT / "packaging" / "windows" / "jonaki.iss"
    icon_file = PROJECT_ROOT / "resources" / "icons" / "icon.ico"
    notice_file = PROJECT_ROOT / "packaging" / "THIRD_PARTY_NOTICES.txt"

    if not iss_script.exists():
        print(f"ERROR: Inno Setup script {iss_script} not found.")
        return None

    setup_exe = dist_dir / f"JonakiPlayer-{version}-windows-x64-setup.exe"
    if setup_exe.exists():
        setup_exe.unlink()

    cmd = [
        str(iscc),
        f"/DAppVersion={version}",
        f"/DStagingDir={stage_dir}",
        f"/DOutputDir={dist_dir}",
        f"/DIconFile={icon_file}",
        f"/DNoticeFile={notice_file}",
        str(iss_script)
    ]
    print(f"Running ISCC: {' '.join(cmd)}")
    res = subprocess.run(cmd, check=True)

    if setup_exe.exists():
        exe_size_mb = setup_exe.stat().st_size / (1024 * 1024)
        print(f"Installer successfully generated: {setup_exe} ({exe_size_mb:.2f} MB)")
        return setup_exe
    else:
        print(f"ERROR: Expected installer {setup_exe} was not produced.")
        return None

def write_checksums(dist_dir: Path, artifacts: list[Path] | None = None) -> Path:
    """Compute and record SHA-256 hashes in dist/SHA256SUMS.txt."""
    print(f"\n--- 4. Generating SHA256SUMS.txt ---")
    checksum_file = dist_dir / "SHA256SUMS.txt"
    target_artifacts = set(artifacts) if artifacts else set()
    for pattern in ("JonakiPlayer-*-windows-x64-portable.zip", "JonakiPlayer-*-windows-x64-setup.exe"):
        for f in dist_dir.glob(pattern):
            target_artifacts.add(f)

    lines = []
    for art in sorted(target_artifacts, key=lambda p: p.name):
        if art.exists() and art.is_file():
            digest = calculate_sha256(art)
            lines.append(f"{digest}  {art.name}")
            print(f"  {digest}  {art.name}")

    checksum_file.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote checksums to: {checksum_file}")
    return checksum_file

def main():
    parser = argparse.ArgumentParser(description="JonakiPlayer Windows Release Packaging")
    parser.add_argument("--mode", choices=["stage", "portable", "installer", "all"], default="all",
                        help="Packaging mode to execute (default: all)")
    parser.add_argument("--build-dir", type=Path, default=PROJECT_ROOT / "build",
                        help="Path to CMake build directory containing JonakiPlayer.exe")
    parser.add_argument("--dist-dir", type=Path, default=PROJECT_ROOT / "dist",
                        help="Path to distribution output directory")
    args = parser.parse_args()

    version = get_project_version(PROJECT_ROOT)
    print("================================================================================")
    print(f"JonakiPlayer Windows Release Packaging (v{version})")
    print(f"Mode: {args.mode}")
    print(f"Build directory: {args.build_dir}")
    print(f"Dist directory:  {args.dist_dir}")
    print("================================================================================")

    args.dist_dir.mkdir(parents=True, exist_ok=True)
    artifacts = []

    # Always ensure staging is up-to-date
    stage_dir = stage_package(args.build_dir, args.dist_dir, version)

    if args.mode in ("portable", "all"):
        zip_artifact = create_portable_zip(stage_dir, args.dist_dir, version)
        artifacts.append(zip_artifact)

    if args.mode in ("installer", "all"):
        installer_artifact = compile_installer(stage_dir, args.dist_dir, version)
        if installer_artifact:
            artifacts.append(installer_artifact)

    if artifacts:
        write_checksums(args.dist_dir, artifacts)

    print("\n================================================================================")
    print(f"Packaging Complete! Output directory: {args.dist_dir}")
    for art in artifacts:
        print(f"  Artifact: {art.name} ({art.stat().st_size / (1024*1024):.2f} MB)")
    print("================================================================================")

if __name__ == "__main__":
    main()
