#!/usr/bin/env python3
"""
JonakiPlayer - Standalone Release Package Verification Suite
Performs automated lifecycle verification of portable ZIP and Inno Setup installer
under a strictly sanitized PATH (zero external build/compiler dependencies)
and isolated fake APPDATA environments.
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent

def resolve_long_path(path: Path) -> Path:
    """Resolve symlinks and Windows 8.3 short paths (e.g. RUNNER~1) to canonical long paths."""
    resolved = path.resolve()
    if sys.platform == "win32":
        try:
            import ctypes
            buf_len = ctypes.windll.kernel32.GetLongPathNameW(str(resolved), None, 0)
            if buf_len > 0:
                buf = ctypes.create_unicode_buffer(buf_len)
                if ctypes.windll.kernel32.GetLongPathNameW(str(resolved), buf, buf_len) > 0:
                    return Path(buf.value)
        except Exception:
            pass
    return resolved

def calculate_sha256(file_path: Path) -> str:
    """Compute hex SHA-256 digest of a file."""
    h = hashlib.sha256()
    with open(file_path, "rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()

def get_sanitized_env(app_dir: Path, fake_user_root: Path) -> dict:
    """Construct an isolated environment with NO MSYS2, MinGW, or developer tooling in PATH."""
    fake_appdata = fake_user_root / "AppData" / "Roaming"
    fake_localappdata = fake_user_root / "AppData" / "Local"
    fake_temp = fake_user_root / "AppData" / "Local" / "Temp"
    fake_appdata.mkdir(parents=True, exist_ok=True)
    fake_localappdata.mkdir(parents=True, exist_ok=True)
    fake_temp.mkdir(parents=True, exist_ok=True)

    # Strictly the target application directory and standard Windows system directories ONLY
    sanitized_path = (
        f"{str(app_dir)};"
        r"C:\Windows\System32;"
        r"C:\Windows;"
        r"C:\Windows\System32\Wbem"
    )

    env = {
        "SYSTEMROOT": os.environ.get("SYSTEMROOT", r"C:\Windows"),
        "SYSTEMDRIVE": os.environ.get("SYSTEMDRIVE", "C:"),
        "WINDIR": os.environ.get("WINDIR", r"C:\Windows"),
        "PROGRAMDATA": os.environ.get("PROGRAMDATA", r"C:\ProgramData"),
        "COMSPEC": r"C:\Windows\System32\cmd.exe",
        "PATHEXT": ".COM;.EXE;.BAT;.CMD",
        "USERPROFILE": str(fake_user_root),
        "HOMEDRIVE": "C:",
        "HOMEPATH": str(fake_user_root),
        "APPDATA": str(fake_appdata),
        "LOCALAPPDATA": str(fake_localappdata),
        "TMP": str(fake_temp),
        "TEMP": str(fake_temp),
        "PATH": sanitized_path
    }
    return env

def audit_clean_room(directory: Path) -> None:
    """Fail if proprietary or reference assets exist in directory."""
    violations = []
    for f in directory.rglob("*"):
        if f.is_file():
            name_lower = f.name.lower()
            if name_lower.endswith(".dsf") or name_lower == "main.png" or name_lower.endswith(".bmp"):
                violations.append(str(f))
            elif "reference" in str(f.parent).lower() and ("skin" in str(f.parent).lower() or "pot" in str(f.parent).lower()):
                violations.append(str(f))
    if violations:
        raise RuntimeError(f"TDR-011 Clean-room violation! Forbidden assets found:\n{violations}")

def verify_checksums(dist_dir: Path) -> dict:
    """Verify SHA256SUMS.txt integrity."""
    print("\n--- 1. Verifying SHA256SUMS.txt Checksums ---")
    checksum_file = dist_dir / "SHA256SUMS.txt"
    if not checksum_file.exists():
        raise FileNotFoundError(f"Missing {checksum_file}")

    records = {}
    for line in checksum_file.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(maxsplit=1)
        if len(parts) == 2:
            expected_hash, fname = parts[0].strip(), parts[1].strip()
            records[fname] = expected_hash

    for fname, expected_hash in records.items():
        fpath = dist_dir / fname
        if not fpath.exists():
            raise FileNotFoundError(f"Listed artifact {fname} does not exist in {dist_dir}")
        actual_hash = calculate_sha256(fpath)
        if actual_hash.lower() != expected_hash.lower():
            raise ValueError(f"Checksum mismatch for {fname}!\nExpected: {expected_hash}\nActual:   {actual_hash}")
        print(f"  PASS: {fname} matches SHA-256 ({actual_hash[:16]}...)")

    return records

def verify_portable_zip(zip_path: Path, evidence_dir: Path | None = None) -> None:
    """Verify extraction, standalone execution, and data isolation of portable ZIP."""
    print(f"\n--- 2. Verifying Portable ZIP Distribution: {zip_path.name} ---")
    zip_path = resolve_long_path(zip_path)
    temp_extract = resolve_long_path(Path(tempfile.mkdtemp(prefix="jonaki_verify_portable_")))
    fake_user = resolve_long_path(Path(tempfile.mkdtemp(prefix="jonaki_verify_fake_user_")))

    try:
        print(f"Extracting {zip_path} via native Windows PowerShell Expand-Archive -> {temp_extract}...")
        ps_env = os.environ.copy()
        ps_env.pop("PSModulePath", None)
        ps_cmd = [
            "powershell",
            "-NoProfile",
            "-Command",
            (
                "$ErrorActionPreference = 'Stop'; "
                "$env:PSModulePath = Join-Path $PSHOME 'Modules'; "
                "Import-Module (Join-Path $PSHOME 'Modules\\Microsoft.PowerShell.Archive\\Microsoft.PowerShell.Archive.psd1') -Force; "
                f"Expand-Archive -LiteralPath '{zip_path}' -DestinationPath '{temp_extract}' -Force -ErrorAction Stop"
            ),
        ]
        ps_res = subprocess.run(ps_cmd, env=ps_env, capture_output=True, text=True)
        if ps_res.returncode != 0 or ps_res.stderr.strip():
            raise RuntimeError(
                f"Native Expand-Archive failed to extract portable ZIP (rc={ps_res.returncode}):\n"
                f"STDOUT:\n{ps_res.stdout}\nSTDERR:\n{ps_res.stderr}"
            )

        # 1. Structure checks
        exe_path = temp_extract / "JonakiPlayer.exe"
        flag_path = temp_extract / "portable.flag"
        themes_dir = temp_extract / "themes"
        notices_path = temp_extract / "THIRD_PARTY_NOTICES.txt"
        license_path = temp_extract / "LICENSE"
        qoffscreen = temp_extract / "platforms" / "qoffscreen.dll"

        if not exe_path.exists():
            entries = sorted(p.name for p in temp_extract.iterdir()) if temp_extract.exists() else []
            raise AssertionError(
                f"Missing {exe_path} (extracted entries={entries[:20]}, "
                f"stdout={ps_res.stdout!r}, stderr={ps_res.stderr!r})"
            )
        assert flag_path.exists(), f"Missing portable.flag marker in {temp_extract}"
        assert themes_dir.exists() and any(themes_dir.iterdir()), f"Missing themes in {themes_dir}"
        assert notices_path.exists(), f"Missing THIRD_PARTY_NOTICES.txt"
        assert license_path.exists(), f"Missing LICENSE"
        assert qoffscreen.exists(), f"Missing platforms/qoffscreen.dll"

        # 2. Clean-room audit
        audit_clean_room(temp_extract)
        print("  PASS: Portable layout, portable.flag marker, and clean-room audit verified.")

        # 3. Execution under sanitized PATH
        env = get_sanitized_env(temp_extract, fake_user)

        # Test A: --version
        print("Testing portable --version on sanitized PATH...")
        res = subprocess.run([str(exe_path), "--version"], env=env, capture_output=True, text=True, timeout=10)
        assert res.returncode == 0, f"--version failed with code {res.returncode}: {res.stderr}"
        import re
        cmake_txt = (PROJECT_ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        m_ver = re.search(r"project\s*\(\s*JonakiPlayer\s+VERSION\s+([0-9.]+)", cmake_txt)
        expected_ver = m_ver.group(1) if m_ver else "0.1.4"
        assert "JonakiPlayer" in res.stdout and expected_ver in res.stdout, f"Unexpected --version output: {res.stdout}"
        print(f"  PASS: --version returned: {res.stdout.strip()}")

        # Test B: Offscreen run with screen capture (saved to temporary test directory by default)
        evidence_png = (evidence_dir / "portable_verification_run.png") if evidence_dir else (temp_extract / "portable_verification_run.png")
        if evidence_png.exists():
            evidence_png.unlink()

        print(f"Testing portable offscreen run -> {evidence_png}...")
        cmd = [str(exe_path), "-platform", "offscreen", "--new-instance", "--capture", str(evidence_png)]
        res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30)
        assert res.returncode == 0, f"Offscreen run failed with code {res.returncode}: {res.stderr}"
        assert evidence_png.exists() and evidence_png.stat().st_size > 0, "Screenshot capture failed or is empty"
        print(f"  PASS: Offscreen execution succeeded ({evidence_png.stat().st_size} bytes screenshot).")

        # 4. Verify portable data routing isolation
        portable_data_dir = temp_extract / "data"
        assert portable_data_dir.exists(), f"Expected portable data directory {portable_data_dir} was not created!"
        data_files = list(portable_data_dir.glob("*"))
        print(f"  Portable data directory contains: {[f.name for f in data_files]}")
        assert len(data_files) > 0, "Portable data directory is empty!"

        fake_appdata = fake_user / "AppData" / "Roaming" / "JonakiPlayer"
        if fake_appdata.exists():
            appdata_files = list(fake_appdata.rglob("*"))
            assert len(appdata_files) == 0, f"LEAKAGE DETECTED: Files found in APPDATA during portable run: {appdata_files}"
        print("  PASS: 100% data isolation verified. Zero writes leaked into APPDATA.")

    finally:
        shutil.rmtree(temp_extract, ignore_errors=True)
        shutil.rmtree(fake_user, ignore_errors=True)

def verify_installer_lifecycle(setup_exe: Path, evidence_dir: Path | None = None) -> None:
    """Verify Inno Setup silent install, non-portable data routing, upgrade preservation, and uninstall."""
    print(f"\n--- 3. Verifying Inno Setup 6 Installer Lifecycle: {setup_exe.name} ---")
    setup_exe = resolve_long_path(setup_exe)
    temp_install = resolve_long_path(Path(tempfile.mkdtemp(prefix="jonaki_verify_install_")))
    fake_user = resolve_long_path(Path(tempfile.mkdtemp(prefix="jonaki_verify_inst_user_")))

    try:
        # 1. Silent per-user installation
        print(f"Running silent per-user installation to {temp_install}...")
        install_cmd = [
            str(setup_exe),
            "/VERYSILENT",
            "/CURRENTUSER",
            f"/DIR={temp_install}",
            "/NOICONS",
            "/NORESTART",
            "/SUPPRESSMSGBOXES"
        ]
        res = subprocess.run(install_cmd, timeout=60)
        assert res.returncode == 0, f"Installer failed with returncode {res.returncode}"

        installed_exe = temp_install / "JonakiPlayer.exe"
        uninstaller_exe = temp_install / "unins000.exe"
        installed_flag = temp_install / "portable.flag"

        assert installed_exe.exists(), f"Missing installed binary: {installed_exe}"
        assert uninstaller_exe.exists(), f"Missing uninstaller binary: {uninstaller_exe}"
        assert not installed_flag.exists(), f"ERROR: portable.flag unexpectedly found in installed directory!"
        print("  PASS: Silent install succeeded. Binary and uninstaller present; portable.flag absent.")

        # 2. Execution and Standard APPDATA routing check
        env = get_sanitized_env(temp_install, fake_user)
        inst_evidence_png = (evidence_dir / "installer_verification_run.png") if evidence_dir else (temp_install / "installer_verification_run.png")
        if inst_evidence_png.exists():
            inst_evidence_png.unlink()

        print("Testing installed execution on sanitized PATH...")
        cmd = [str(installed_exe), "-platform", "offscreen", "--new-instance", "--capture", str(inst_evidence_png)]
        res = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=30)
        assert res.returncode == 0, f"Installed execution failed with code {res.returncode}: {res.stderr}"

        # Standard installation must NOT create <appDir>/data
        assert not (temp_install / "data").exists(), f"Unexpected <appDir>/data created in standard install!"

        fake_appdata = fake_user / "AppData" / "Roaming" / "JonakiPlayer"
        assert fake_appdata.exists(), f"Expected APPDATA/JonakiPlayer was not created at {fake_appdata}"
        appdata_files = list(fake_appdata.glob("*"))
        print(f"  Standard install APPDATA contains: {[f.name for f in appdata_files]}")
        assert len(appdata_files) > 0, "No configuration or logs written to APPDATA!"
        print("  PASS: Standard mode properly routes configuration and logs to APPDATA.")

        # 3. Sentinel file test for in-place upgrade preservation
        sentinel_file = fake_appdata / "user_sentinel_database.db"
        sentinel_file.write_text("IMPORTANT_USER_PLAYBACK_HISTORY_SENTINEL", encoding="utf-8")
        print(f"Created user data sentinel at {sentinel_file}")

        print("Simulating in-place upgrade via installer...")
        res = subprocess.run(install_cmd, timeout=60)
        assert res.returncode == 0, f"In-place upgrade failed with code {res.returncode}"

        assert sentinel_file.exists(), "CRITICAL: Sentinel user file was deleted during upgrade!"
        assert sentinel_file.read_text(encoding="utf-8") == "IMPORTANT_USER_PLAYBACK_HISTORY_SENTINEL"
        print("  PASS: In-place upgrade cleanly preserved user data and history in APPDATA.")

        # 4. Silent uninstallation
        print("Executing silent uninstallation...")
        uninstall_cmd = [
            str(uninstaller_exe),
            "/VERYSILENT",
            "/NORESTART",
            "/SUPPRESSMSGBOXES"
        ]
        res = subprocess.run(uninstall_cmd, timeout=30)

        # Poll for up to 15s for uninstallation to remove installed_exe
        t0 = time.time()
        while installed_exe.exists() and time.time() - t0 < 15:
            time.sleep(0.5)

        assert not installed_exe.exists(), f"JonakiPlayer.exe still exists after uninstall in {temp_install}"
        print("  PASS: Application binary cleanly removed by uninstaller.")

        # Verify user data in APPDATA was preserved even after uninstall
        assert sentinel_file.exists(), "CRITICAL: User data in APPDATA was wiped by uninstaller!"
        print("  PASS: User configuration and database in APPDATA preserved after uninstallation.")

    finally:
        shutil.rmtree(temp_install, ignore_errors=True)
        shutil.rmtree(fake_user, ignore_errors=True)

def main():
    parser = argparse.ArgumentParser(description="JonakiPlayer Standalone Package Verifier")
    parser.add_argument("--dist-dir", type=Path, default=PROJECT_ROOT / "dist",
                        help="Distribution directory containing release packages")
    parser.add_argument("--skip-installer", action="store_true",
                        help="Skip installer lifecycle verification")
    parser.add_argument("--evidence-dir", type=Path, default=None,
                        help="Optional directory to save verification screenshots (defaults to temporary directory)")
    args = parser.parse_args()

    if args.evidence_dir:
        args.evidence_dir.mkdir(parents=True, exist_ok=True)

    print("================================================================================")
    print("JonakiPlayer - Windows Release Package Verification Suite")
    print(f"Dist directory: {args.dist_dir}")
    print("================================================================================")

    # 1. Verify Checksums
    checksum_records = verify_checksums(args.dist_dir)

    # 2. Locate artifacts
    portable_zips = list(args.dist_dir.glob("JonakiPlayer-*-windows-x64-portable.zip"))
    if not portable_zips:
        raise FileNotFoundError("No portable ZIP package found in dist/")
    portable_zip = portable_zips[0]

    # 3. Verify Portable ZIP
    verify_portable_zip(portable_zip, args.evidence_dir)

    # 4. Verify Installer (if present and not skipped)
    if not args.skip_installer:
        setup_exes = list(args.dist_dir.glob("JonakiPlayer-*-windows-x64-setup.exe"))
        if setup_exes:
            verify_installer_lifecycle(setup_exes[0], args.evidence_dir)
        else:
            print("\nNotice: No setup installer found in dist/; skipping installer lifecycle.")

    print("\n================================================================================")
    print("ALL STANDALONE PACKAGE VERIFICATIONS PASSED SUCCESSFULLY!")
    print("Zero MSYS2/MinGW/GCC host toolchain leaks; complete data isolation verified.")
    print("================================================================================")

if __name__ == "__main__":
    main()
