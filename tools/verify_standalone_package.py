import os
import sys
import subprocess
import time
from pathlib import Path

DIST_DIR = Path(r"F:\Projects\JonakiPlayer\dist\JonakiPlayer-Release-Windows")
EXE_PATH = DIST_DIR / "JonakiPlayer.exe"
OUTPUT_PNG = Path(r"F:\Projects\JonakiPlayer\docs\reverse-engineering\evidence\app_standalone_packaged_run.png")

def main():
    print("=== Verifying Standalone Windows Package Execution ===")
    if not EXE_PATH.exists():
        print(f"Error: {EXE_PATH} does not exist.")
        sys.exit(1)

    # Completely sanitize PATH to ensure NO MSYS2, MinGW, or external dev tools are accessible
    clean_env = {
        "SYSTEMROOT": os.environ.get("SYSTEMROOT", r"C:\Windows"),
        "WINDIR": os.environ.get("WINDIR", r"C:\Windows"),
        "COMSPEC": r"C:\Windows\System32\cmd.exe",
        "PATHEXT": ".COM;.EXE;.BAT;.CMD",
        "TMP": os.environ.get("TMP", r"C:\Temp"),
        "TEMP": os.environ.get("TEMP", r"C:\Temp"),
        "LOCALAPPDATA": os.environ.get("LOCALAPPDATA", ""),
        "APPDATA": os.environ.get("APPDATA", ""),
        "USERPROFILE": os.environ.get("USERPROFILE", ""),
        # Strictly the packaged application directory and standard Windows system directories ONLY
        "PATH": str(DIST_DIR) + r";C:\Windows\System32;C:\Windows;C:\Windows\System32\Wbem"
    }

    if OUTPUT_PNG.exists():
        OUTPUT_PNG.unlink()

    print(f"Launching {EXE_PATH} with isolated environment (PATH={clean_env['PATH']})...")
    cmd = [
        str(EXE_PATH),
        "-platform", "offscreen",
        "--capture", str(OUTPUT_PNG)
    ]

    try:
        proc = subprocess.run(cmd, env=clean_env, capture_output=True, text=True, timeout=15)
        print(f"Process exited with code: {proc.returncode}")
        if proc.stdout:
            print("STDOUT:", proc.stdout)
        if proc.stderr:
            print("STDERR:", proc.stderr)
    except subprocess.TimeoutExpired:
        print("Process timed out after 15 seconds.")
        sys.exit(1)

    if proc.returncode != 0:
        print(f"FAILED: Standalone executable exited with non-zero code {proc.returncode}")
        sys.exit(proc.returncode)

    if not OUTPUT_PNG.exists() or OUTPUT_PNG.stat().st_size == 0:
        print(f"FAILED: Expected screenshot {OUTPUT_PNG} was not generated or is empty.")
        sys.exit(1)

    print(f"SUCCESS: Screenshot captured successfully at {OUTPUT_PNG} ({OUTPUT_PNG.stat().st_size} bytes).")
    print("Standalone Windows Release package runs cleanly with zero MSYS2/GCC dependencies!")

if __name__ == "__main__":
    main()
