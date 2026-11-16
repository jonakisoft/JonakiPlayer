import os
import sys
import shutil
import subprocess
import re
from pathlib import Path

MSYS_BIN = Path(r"C:\msys64\ucrt64\bin")
PROJECT_ROOT = Path(r"F:\Projects\JonakiPlayer")
DIST_DIR = PROJECT_ROOT / "dist" / "JonakiPlayer-Release-Windows"
BUILD_EXE = PROJECT_ROOT / "build" / "JonakiPlayer.exe"

def get_pe_dependencies(pe_path):
    """Uses objdump -p to extract DLL Name imports from a PE binary."""
    objdump = MSYS_BIN / "objdump.exe"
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

def main():
    print("=== JonakiPlayer Windows Standalone Release Packaging ===")
    if not BUILD_EXE.exists():
        print(f"Error: {BUILD_EXE} does not exist. Build it first.")
        sys.exit(1)

    if DIST_DIR.exists():
        print(f"Cleaning existing dist directory: {DIST_DIR}")
        shutil.rmtree(DIST_DIR)
    DIST_DIR.mkdir(parents=True, exist_ok=True)

    target_exe = DIST_DIR / "JonakiPlayer.exe"
    print(f"Copying {BUILD_EXE} -> {target_exe}")
    shutil.copy2(BUILD_EXE, target_exe)

    # 1. Run windeployqt
    windeployqt = MSYS_BIN / "windeployqt.exe"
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

    # Ensure qoffscreen.dll is included in platforms/ for headless/CI/verification runs
    qoffscreen_src = Path(r"C:\msys64\ucrt64\share\qt6\plugins\platforms\qoffscreen.dll")
    if qoffscreen_src.exists():
        (DIST_DIR / "platforms").mkdir(parents=True, exist_ok=True)
        shutil.copy2(qoffscreen_src, DIST_DIR / "platforms" / "qoffscreen.dll")

    # 2. Copy native clean-room themes
    themes_src = PROJECT_ROOT / "resources" / "themes"
    themes_dest = DIST_DIR / "themes"
    print(f"Copying themes from {themes_src} -> {themes_dest}")
    shutil.copytree(themes_src, themes_dest)

    # Also copy to resources/themes inside dist so both search paths work
    shutil.copytree(themes_src, DIST_DIR / "resources" / "themes")

    # 3. Recursively copy non-system DLL dependencies from MSYS2 ucrt64/bin
    copied_dlls = set()
    processed_binaries = set()

    # Known Windows system DLLs to ignore
    SYSTEM_DLLS = {
        "kernel32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "ole32.dll",
        "oleaut32.dll", "advapi32.dll", "imm32.dll", "comdlg32.dll", "ws2_32.dll",
        "ntdll.dll", "d3d11.dll", "dxgi.dll", "uxtheme.dll", "version.dll",
        "dwmapi.dll", "shcore.dll", "winmm.dll", "avrt.dll", "opengl32.dll",
        "d3d9.dll", "bcrypt.dll", "crypt32.dll", "secur32.dll", "wldap32.dll",
        "setupapi.dll", "cfgmgr32.dll", "hid.dll", "iphlpapi.dll", "dnsapi.dll",
        "mpr.dll", "userenv.dll", "netapi32.dll", "dwrite.dll"
    }

    print("Resolving transitive DLL dependencies...")
    while True:
        current_binaries = list(DIST_DIR.glob("**/*.exe")) + list(DIST_DIR.glob("**/*.dll"))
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

                dest_dll = DIST_DIR / dll_name
                if not dest_dll.exists():
                    src_dll = MSYS_BIN / dll_name
                    if src_dll.exists():
                        shutil.copy2(src_dll, dest_dll)
                        copied_dlls.add(dll_name)
                    else:
                        print(f"Warning: Could not locate required DLL: {dll_name} (needed by {bin_file.name})")

    print(f"Successfully copied {len(copied_dlls)} runtime DLL dependencies into package.")

    # 4. Strict audit: check for proprietary PotPlayer files
    print("Auditing release package for proprietary assets...")
    violations = []
    for f in DIST_DIR.glob("**/*"):
        if f.is_file():
            name_lower = f.name.lower()
            if name_lower.endswith(".dsf") or name_lower == "main.png" or name_lower.endswith(".bmp"):
                violations.append(str(f))

    if violations:
        print(f"CRITICAL AUDIT FAILURE: Proprietary or reference assets found in package:\n{violations}")
        sys.exit(2)
    else:
        print("Audit PASS: Zero proprietary PotPlayer assets found in release bundle.")

    # 5. Summary of package contents
    total_size = sum(f.stat().st_size for f in DIST_DIR.glob("**/*") if f.is_file())
    file_count = sum(1 for f in DIST_DIR.glob("**/*") if f.is_file())
    print(f"Release package generated at: {DIST_DIR}")
    print(f"Total files: {file_count}, Total size: {total_size / (1024*1024):.2f} MB")
    print("Packaging complete.")

if __name__ == "__main__":
    main()
