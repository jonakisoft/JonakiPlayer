#!/usr/bin/env python3
"""
tools/generate_fuzzed_media.py

Generates clean-room synthetic corrupted, fuzzed, truncated, and malformed media
and subtitle test fixtures for JonakiPlayer M9 Wave 9.2 resilience testing.
"""

import os
import sys
import subprocess
import shutil
from pathlib import Path

def run_command(cmd, desc):
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if res.returncode != 0:
        print(f"[ERROR] Failed {desc}: {res.stderr}")
        return False
    return True

def generate_fuzzed_media(output_dir: Path, base_video_path: Path):
    output_dir.mkdir(parents=True, exist_ok=True)
    print(f"Generating fuzzed media fixtures in: {output_dir}")

    # 1. Zero-byte, one-byte, and all-zeros files
    (output_dir / "zero_byte.mp4").write_bytes(b"")
    (output_dir / "one_byte.mp4").write_bytes(b"\x00")
    (output_dir / "all_zeros_1mb.mp4").write_bytes(b"\x00" * (1024 * 1024))
    print("  [+] Generated zero_byte.mp4, one_byte.mp4, all_zeros_1mb.mp4")

    # 2. Truncated MP4 files from base video
    if not base_video_path.exists():
        print(f"[WARN] Base video {base_video_path} not found, generating temporary baseline...")
        run_command([
            "ffmpeg", "-y",
            "-f", "lavfi", "-i", "testsrc=duration=2:size=320x240:rate=30",
            "-f", "lavfi", "-i", "sine=frequency=1000:duration=2",
            "-c:v", "libx264", "-c:a", "aac",
            str(base_video_path)
        ], "generate fallback base mp4")

    base_mp4_bytes = base_video_path.read_bytes()
    mp4_len = len(base_mp4_bytes)

    (output_dir / "truncated_5pct.mp4").write_bytes(base_mp4_bytes[: max(1, int(mp4_len * 0.05))])
    (output_dir / "truncated_25pct.mp4").write_bytes(base_mp4_bytes[: max(1, int(mp4_len * 0.25))])
    (output_dir / "truncated_50pct.mp4").write_bytes(base_mp4_bytes[: max(1, int(mp4_len * 0.50))])
    (output_dir / "truncated_90pct.mp4").write_bytes(base_mp4_bytes[: max(1, int(mp4_len * 0.90))])
    print("  [+] Generated truncated MP4s (5%, 25%, 50%, 90%)")

    # 3. Damaged MP4 Headers (ftyp, moov)
    # Corrupt ftyp: replace box header with invalid bytes
    ftyp_corrupted = bytearray(base_mp4_bytes)
    ftyp_idx = ftyp_corrupted.find(b"ftyp")
    if ftyp_idx != -1:
        ftyp_corrupted[ftyp_idx:ftyp_idx+4] = b"ZZZZ"
        if ftyp_idx >= 4:
            ftyp_corrupted[ftyp_idx-4:ftyp_idx] = b"\xFF\xFF\xFF\xFF"
    (output_dir / "damaged_ftyp.mp4").write_bytes(ftyp_corrupted)

    # Corrupt moov: replace moov box header with zeroes
    moov_corrupted = bytearray(base_mp4_bytes)
    moov_idx = moov_corrupted.find(b"moov")
    if moov_idx != -1:
        moov_corrupted[moov_idx:moov_idx+4] = b"\x00\x00\x00\x00"
    (output_dir / "damaged_moov.mp4").write_bytes(moov_corrupted)
    print("  [+] Generated damaged_ftyp.mp4, damaged_moov.mp4")

    # 4. Corrupted NAL units (H.264 bitstream error)
    nal_corrupted = bytearray(base_mp4_bytes)
    mdat_idx = nal_corrupted.find(b"mdat")
    if mdat_idx != -1:
        start_corrupt = mdat_idx + 64
        end_corrupt = min(len(nal_corrupted) - 1, start_corrupt + 4096)
        for i in range(start_corrupt, end_corrupt, 8):
            nal_corrupted[i] = (nal_corrupted[i] ^ 0xFF)
    (output_dir / "corrupted_nal_h264.mp4").write_bytes(nal_corrupted)
    print("  [+] Generated corrupted_nal_h264.mp4")

    # 5. Base AVI & MKV generation via ffmpeg
    base_avi_path = output_dir / "base.avi"
    base_mkv_path = output_dir / "base.mkv"
    base_hevc_path = output_dir / "base_hevc.mp4"
    base_video_only_avi = output_dir / "base_video_only.avi"

    run_command([
        "ffmpeg", "-y",
        "-f", "lavfi", "-i", "testsrc=duration=1:size=320x240:rate=30",
        "-f", "lavfi", "-i", "sine=frequency=1000:duration=1",
        "-c:v", "mpeg4", "-c:a", "mp3",
        str(base_avi_path)
    ], "generate base.avi")

    run_command([
        "ffmpeg", "-y",
        "-f", "lavfi", "-i", "testsrc=duration=1:size=320x240:rate=30",
        "-an",
        "-c:v", "mpeg4",
        str(base_video_only_avi)
    ], "generate base_video_only.avi")

    run_command([
        "ffmpeg", "-y",
        "-f", "lavfi", "-i", "testsrc=duration=1:size=320x240:rate=30",
        "-f", "lavfi", "-i", "sine=frequency=1000:duration=1",
        "-c:v", "libx264", "-c:a", "aac",
        str(base_mkv_path)
    ], "generate base.mkv")

    run_command([
        "ffmpeg", "-y",
        "-f", "lavfi", "-i", "testsrc=duration=1:size=320x240:rate=30",
        "-f", "lavfi", "-i", "sine=frequency=1000:duration=1",
        "-c:v", "libx265", "-c:a", "aac",
        str(base_hevc_path)
    ], "generate base_hevc.mp4")

    # Truncated & damaged AVI
    if base_avi_path.exists():
        avi_bytes = base_avi_path.read_bytes()
        (output_dir / "truncated_50pct.avi").write_bytes(avi_bytes[: len(avi_bytes) // 2])
        
        damaged_riff = bytearray(avi_bytes)
        if damaged_riff.startswith(b"RIFF"):
            damaged_riff[0:4] = b"XXXX"
        (output_dir / "damaged_riff.avi").write_bytes(damaged_riff)

    # Unsupported video-only AVI (no audio stream, unknown video FourCC)
    if base_video_only_avi.exists():
        unsupported_avi = base_video_only_avi.read_bytes()
        for fcc in [b"FMP4", b"XVID", b"DIVX", b"mp4v"]:
            unsupported_avi = unsupported_avi.replace(fcc, b"XXXX")
        (output_dir / "unsupported_fourcc.avi").write_bytes(unsupported_avi)
        print("  [+] Generated truncated_50pct.avi, damaged_riff.avi, unsupported_fourcc.avi")

    # Truncated & damaged MKV
    if base_mkv_path.exists():
        mkv_bytes = base_mkv_path.read_bytes()
        (output_dir / "truncated_50pct.mkv").write_bytes(mkv_bytes[: len(mkv_bytes) // 2])
        
        damaged_ebml = bytearray(mkv_bytes)
        # EBML signature is \x1a\x45\xdf\xa3
        pos = damaged_ebml.find(b"\x1a\x45\xdf\xa3")
        if pos != -1:
            damaged_ebml[pos:pos+4] = b"\x00\x00\x00\x00"
        (output_dir / "damaged_ebml.mkv").write_bytes(damaged_ebml)
        print("  [+] Generated truncated_50pct.mkv, damaged_ebml.mkv")

    # Corrupted HEVC bitstream
    if base_hevc_path.exists():
        hevc_bytes = bytearray(base_hevc_path.read_bytes())
        mdat_idx = hevc_bytes.find(b"mdat")
        if mdat_idx != -1:
            start_corrupt = mdat_idx + 64
            end_corrupt = min(len(hevc_bytes) - 1, start_corrupt + 4096)
            for i in range(start_corrupt, end_corrupt, 6):
                hevc_bytes[i] = (hevc_bytes[i] ^ 0xAA)
        (output_dir / "corrupted_hevc.mp4").write_bytes(hevc_bytes)
        print("  [+] Generated corrupted_hevc.mp4")

    # 6. Malformed Subtitle Files
    # Corrupted UTF-8
    bad_utf8 = (
        b"1\r\n"
        b"00:00:01,000 --> 00:00:03,000\r\n"
        b"Valid text before bad bytes: \xff\xfe\xc0\xaf invalid sequence\r\n\r\n"
        b"2\r\n"
        b"00:00:04,000 --> 00:00:06,000\r\n"
        b"Another line after bad bytes\r\n"
    )
    (output_dir / "corrupted_utf8.srt").write_bytes(bad_utf8)

    # Truncated ASS styles
    bad_ass = (
        "[Script Info]\r\n"
        "Title: Truncated Style Block\r\n"
        "ScriptType: v4.00+\r\n\r\n"
        "[V4+ Styles]\r\n"
        "Format: Name, Fontname, Fontsize\r\n"
        "Style: Default, Arial, \r\n"  # incomplete style definition truncated mid-line
    )
    (output_dir / "truncated_styles.ass").write_text(bad_ass, encoding="utf-8")

    # Inverted timestamps SRT
    bad_timestamps = (
        "1\r\n"
        "00:05:00,000 --> 00:01:00,000\r\n"
        "Inverted timestamp: start is after end\r\n\r\n"
        "2\r\n"
        "-00:00:10,000 --> 00:00:05,000\r\n"
        "Negative start time\r\n"
    )
    (output_dir / "invalid_timestamps.srt").write_text(bad_timestamps, encoding="utf-8")
    print("  [+] Generated corrupted_utf8.srt, truncated_styles.ass, invalid_timestamps.srt")

    print(f"\nSuccessfully generated fuzzed fixtures in {output_dir}")

def main():
    repo_root = Path(__file__).resolve().parent.parent
    output_dir = repo_root / "tests" / "test_data" / "fuzzed"
    base_video = repo_root / "tests" / "test_data" / "test_video_aac.mp4"

    if len(sys.argv) > 1:
        output_dir = Path(sys.argv[1]).resolve()

    generate_fuzzed_media(output_dir, base_video)

if __name__ == "__main__":
    main()
