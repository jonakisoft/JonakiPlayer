#!/usr/bin/env python3
"""
tools/generate_benchmark_media.py

Generates clean-room synthetic media test fixtures for JonakiPlayer M9 Wave 9.3:
- 1080p H.264 video with stereo AAC audio
- 1080p HEVC Main profile video with stereo AAC audio
- 4K (2160p) HEVC Main profile video with stereo AAC audio
- Audio-only MP3 (for single-stream N/A telemetry testing)
- Video-only 1080p H.264 (for single-stream N/A telemetry testing)

All files are generated purely via FFmpeg lavfi filters without external copyrighted assets.
"""

import os
import sys
import subprocess
from pathlib import Path

def run_command(cmd, desc):
    print(f"  [>] {desc}...")
    res = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if res.returncode != 0:
        print(f"  [!] Failed {desc}:\n{res.stderr}")
        return False
    print(f"  [+] Completed {desc}")
    return True

def generate_benchmark_media(output_dir: Path):
    output_dir.mkdir(parents=True, exist_ok=True)
    print(f"Generating clean-room synthetic benchmark media in: {output_dir}")

    # 1. 1080p H.264 with audio (60s duration for benchmarks)
    target_1080p_h264 = output_dir / "video_1080p_h264.mp4"
    if not target_1080p_h264.exists():
        run_command([
            "ffmpeg", "-y",
            "-f", "lavfi", "-i", "testsrc=duration=60:size=1920x1080:rate=30",
            "-f", "lavfi", "-i", "sine=frequency=440:duration=60",
            "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p",
            "-c:a", "aac", "-b:a", "128k",
            str(target_1080p_h264)
        ], "1080p H.264 (60s)")

    # 2. 1080p HEVC Main with audio (60s duration for software decoding benchmarks)
    target_1080p_hevc = output_dir / "video_1080p_hevc.mp4"
    if not target_1080p_hevc.exists():
        run_command([
            "ffmpeg", "-y",
            "-f", "lavfi", "-i", "testsrc=duration=60:size=1920x1080:rate=30",
            "-f", "lavfi", "-i", "sine=frequency=440:duration=60",
            "-c:v", "libx265", "-preset", "ultrafast", "-pix_fmt", "yuv420p",
            "-c:a", "aac", "-b:a", "128k",
            str(target_1080p_hevc)
        ], "1080p HEVC (60s)")

    # 3. 4K HEVC Main with audio (30s duration for 4K software stress test)
    target_4k_hevc = output_dir / "video_4k_hevc.mp4"
    if not target_4k_hevc.exists():
        run_command([
            "ffmpeg", "-y",
            "-f", "lavfi", "-i", "testsrc=duration=30:size=3840x2160:rate=30",
            "-f", "lavfi", "-i", "sine=frequency=440:duration=30",
            "-c:v", "libx265", "-preset", "ultrafast", "-pix_fmt", "yuv420p",
            "-c:a", "aac", "-b:a", "128k",
            str(target_4k_hevc)
        ], "4K HEVC (30s)")

    # 4. Audio-only MP3 (30s)
    target_audio_only = output_dir / "audio_only.mp3"
    if not target_audio_only.exists():
        run_command([
            "ffmpeg", "-y",
            "-f", "lavfi", "-i", "sine=frequency=440:duration=30",
            "-c:a", "libmp3lame", "-b:a", "192k",
            str(target_audio_only)
        ], "Audio-only MP3 (30s)")

    # 5. Video-only 1080p H.264 (30s, no audio)
    target_video_only = output_dir / "video_only_1080p_h264.mp4"
    if not target_video_only.exists():
        run_command([
            "ffmpeg", "-y",
            "-f", "lavfi", "-i", "testsrc=duration=30:size=1920x1080:rate=30",
            "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p",
            "-an",
            str(target_video_only)
        ], "Video-only 1080p H.264 (30s)")

    print("All benchmark media fixtures generated successfully.")

if __name__ == "__main__":
    script_dir = Path(__file__).resolve().parent
    repo_root = script_dir.parent
    bench_dir = repo_root / "tests" / "test_data" / "benchmarks"
    generate_benchmark_media(bench_dir)
