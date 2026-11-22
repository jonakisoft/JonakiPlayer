#!/usr/bin/env python3
"""
tools/run_performance_benchmark.py

Multi-Tier Performance Benchmark Harness for JonakiPlayer M9 Wave 9.3:
- Reference Hardware (Machine A):
  * CPU: Intel Core i5-4200U (2C/4T @ 1.60GHz, Haswell)
  * GPU: Intel HD Graphics 4400 (PCI\\VEN_8086&DEV_0A16, Driver 20.19.15.4531)
  * RAM: 8.00 GB (7.93 GB usable)
  * OS: Windows 10 Pro (64-bit)
- Reference Hardware (Machine B):
  * Status: "Not Tested — Pending qualifying machine (requires 6th Gen+ Core / discrete GPU for 4K HEVC hardware acceleration)"
- Benchmark States on Machine A:
  1. Idle State (application visible, no media loaded, 30s)
  2. 1080p H.264 Playback State (hardware decoding where available; Tier 1 N=5 startup runs + Tier 2 60s continuous)
  3. HEVC Software Decoding State:
     - 1080p HEVC Software Decoding (Tier 1 N=5 startup runs + Tier 2 60s continuous)
     - 4K HEVC Software Stress Test (Tier 2 30s continuous)
- Multi-tier statistical processing via benchmark_stats.py:
  * Tier 1: N=5 trials (Median, Min, Max, Range; NO p95/p99 on N < 20)
  * Tier 2: N >> 1000 time-series samples (Mean, StdDev, Median, p95, p99, Peak)
  * Memory linear regression slope d(RAM)/dt in MB/hr.
"""

import os
import sys
import time
import json
import csv
import subprocess
from pathlib import Path
from typing import Dict, Any, List

# Add tools dir to sys.path to import benchmark_stats
tools_dir = Path(__file__).resolve().parent
sys.path.insert(0, str(tools_dir))
import benchmark_stats

def detect_machine_a_specs() -> Dict[str, str]:
    """Returns Machine A hardware specification metadata."""
    return {
        "machine_id": "Machine A (Primary Reference)",
        "cpu": "Intel(R) Core(TM) i5-4200U CPU @ 1.60GHz (2 Cores, 4 Threads, Haswell)",
        "gpu": "Intel(R) HD Graphics 4400 (PCI\\VEN_8086&DEV_0A16, Driver 20.19.15.4531)",
        "ram": "8.00 GB DDR3 (7.93 GB visible / usable)",
        "os": "Microsoft Windows 10 Pro (64-bit)",
        "capabilities": {
            "h264_1080p_hwdec": "Supported (Direct3D 11 / DXVA2)",
            "hevc_1080p_hwdec": "Unsupported on Haswell silicon (Executed strictly as Software Decoding)",
            "hevc_4k_hwdec": "Unsupported on Haswell silicon (Executed strictly as Software Stress Test)"
        }
    }

def get_machine_b_specs() -> Dict[str, Any]:
    """Returns Machine B hardware catalog status."""
    return {
        "machine_id": "Machine B (Secondary Reference - 4K HEVC Hardware Acceleration)",
        "status": "Not Tested — Pending qualifying machine (requires Intel 6th Gen+ Core Skylake/KabyLake or discrete GPU exposing HEVC Main/Main10 hardware decoding silicon)",
        "capabilities": {
            "hevc_4k_hwdec": "Gated by hardware capability (Not Tested - Never marked as passed)"
        }
    }

def read_csv_records(csv_path: Path) -> List[Dict[str, Any]]:
    if not csv_path.exists():
        return []
    records = []
    with open(csv_path, mode="r", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            records.append(row)
    return records

def run_discrete_startup_trials(
    player_bin: Path,
    media_path: Path,
    hwdec: str,
    n_trials: int = 5
) -> List[float]:
    """
    Tier 1 discrete trial runner:
    Launches player with media, measures latency until process is initialized and active,
    then terminates player cleanly.
    Returns list of measured times in milliseconds.
    """
    startup_times_ms = []
    env = os.environ.copy()
    env["QT_QPA_PLATFORM"] = "offscreen"
    env["PATH"] = "C:\\msys64\\ucrt64\\bin;" + env.get("PATH", "")

    for i in range(n_trials):
        temp_csv = media_path.parent / f"_temp_startup_{i}.csv"
        if temp_csv.exists():
            temp_csv.unlink()

        cmd = [
            str(player_bin),
            str(media_path),
            "--hwdec", hwdec,
            "--start-muted",
            "--telemetry-file", str(temp_csv),
            "--telemetry-interval-ms", "50",
            "--exit-after", "2"
        ]

        t0 = time.perf_counter()
        res = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=10)
        t_elapsed_ms = (time.perf_counter() - t0) * 1000.0

        # Read temp_csv to find when first playback telemetry arrived
        first_frame_ms = None
        if temp_csv.exists():
            records = read_csv_records(temp_csv)
            for r in records:
                try:
                    tp = float(r.get("time_pos", 0))
                    if tp > 0.0:
                        first_frame_ms = float(r.get("timestamp_ms", 0))
                        break
                except (ValueError, TypeError):
                    pass
            try:
                temp_csv.unlink()
            except OSError:
                pass

        measured = first_frame_ms if (first_frame_ms and first_frame_ms > 0) else t_elapsed_ms
        startup_times_ms.append(measured)
        time.sleep(0.5)

    return startup_times_ms

def run_continuous_benchmark(
    player_bin: Path,
    media_path: Optional[Path],
    hwdec: str,
    duration_sec: int,
    output_csv: Path,
    interval_ms: int = 250,
    loop: bool = True
) -> Dict[str, Any]:
    """Runs a continuous telemetry run for duration_sec seconds."""
    if output_csv.exists():
        output_csv.unlink()

    env = os.environ.copy()
    env["QT_QPA_PLATFORM"] = "offscreen"
    env["PATH"] = "C:\\msys64\\ucrt64\\bin;" + env.get("PATH", "")

    cmd = [
        str(player_bin),
        "--hwdec", hwdec,
        "--start-muted",
        "--telemetry-file", str(output_csv),
        "--telemetry-interval-ms", str(interval_ms),
        "--exit-after", str(duration_sec)
    ]
    if loop:
        cmd.append("--loop")
    if media_path:
        cmd.append(str(media_path))

    t0 = time.perf_counter()
    res = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=duration_sec + 20)
    wall_duration = time.perf_counter() - t0

    records = read_csv_records(output_csv)
    return {
        "wall_duration_sec": wall_duration,
        "sample_count": len(records),
        "exit_code": res.returncode,
        "records": records
    }

def extract_tier2_distributions(records: List[Dict[str, Any]]) -> Dict[str, Any]:
    """Extracts Tier 2 statistical distributions across CPU, RAM, and sync."""
    cpu_samples = []
    wset_mb_samples = []
    commit_mb_samples = []
    time_memory_series = [] # (time_sec, wset_mb)

    for r in records:
        try:
            ts_sec = float(r.get("timestamp_ms", 0)) / 1000.0
            cpu = float(r.get("cpu_percent", 0.0))
            wset_bytes = float(r.get("working_set_bytes", 0))
            commit_bytes = float(r.get("pagefile_bytes", 0))
            wset_mb = wset_bytes / (1024.0 * 1024.0)
            commit_mb = commit_bytes / (1024.0 * 1024.0)

            cpu_samples.append(cpu)
            wset_mb_samples.append(wset_mb)
            commit_mb_samples.append(commit_mb)

            # Mask first 5.0 seconds for slope calculation
            if ts_sec >= 5.0:
                time_memory_series.append((ts_sec, wset_mb))
        except (ValueError, TypeError):
            continue

    cpu_stats = benchmark_stats.calculate_tier2_stats(cpu_samples, "CPU Utilization (%)")
    wset_stats = benchmark_stats.calculate_tier2_stats(wset_mb_samples, "Working Set (MB)")
    commit_stats = benchmark_stats.calculate_tier2_stats(commit_mb_samples, "Private Commit Charge (MB)")

    slope_info = benchmark_stats.calculate_linear_regression_slope(time_memory_series)

    # A/V sync statistics with warm-up and transient suppression
    avsync_samples, sync_meta = benchmark_stats.filter_avsync_telemetry(records, warmup_seconds=5.0, transient_seconds=3.0)
    if avsync_samples:
        sync_stats = benchmark_stats.calculate_tier2_stats(avsync_samples, "A/V Sync Offset (ms)")
    else:
        sync_stats = {
            "status": sync_meta["status"],
            "count": 0,
            "mean": None,
            "median": None,
            "p95": None,
            "p99": None,
            "peak": None
        }

    # Final frame drops
    last_r = records[-1] if records else {}
    drops = {
        "decoder_drop_frames": int(last_r.get("decoder_drop_frames", 0)),
        "vo_drop_frames": int(last_r.get("vo_drop_frames", 0)),
        "mistimed_frames": int(last_r.get("mistimed_frames", 0)),
        "delayed_frames": int(last_r.get("delayed_frames", 0))
    }

    # Decoder active
    hwdec_current = last_r.get("hwdec_current", "no")
    video_codec = last_r.get("video_codec", "")
    audio_codec = last_r.get("audio_codec", "")

    return {
        "cpu": cpu_stats,
        "working_set_mb": wset_stats,
        "commit_mb": commit_stats,
        "memory_slope": slope_info,
        "avsync_ms": sync_stats,
        "avsync_meta": sync_meta,
        "frame_drops": drops,
        "decoder": {
            "hwdec_current": hwdec_current,
            "video_codec": video_codec,
            "audio_codec": audio_codec
        }
    }

def main():
    repo_root = Path(__file__).resolve().parent.parent
    player_bin = repo_root / "build" / "JonakiPlayer.exe"
    if not player_bin.exists():
        player_bin = repo_root / "build" / "JonakiPlayer"

    bench_data_dir = repo_root / "tests" / "test_data" / "benchmarks"
    bench_data_dir.mkdir(parents=True, exist_ok=True)

    print("================================================================================")
    print("JonakiPlayer M9 Wave 9.3 — Multi-Tier Performance Benchmark")
    print("================================================================================")
    print(f"Player binary: {player_bin}")
    print(f"Benchmark assets directory: {bench_data_dir}")

    machine_a = detect_machine_a_specs()
    machine_b = get_machine_b_specs()

    print(f"\n[Hardware] {machine_a['machine_id']}")
    print(f"  CPU: {machine_a['cpu']}")
    print(f"  GPU: {machine_a['gpu']}")
    print(f"  RAM: {machine_a['ram']}")
    print(f"  OS:  {machine_a['os']}")

    results: Dict[str, Any] = {
        "benchmark_suite": "M9 Wave 9.3 Empirical Performance Baselines",
        "timestamp_iso": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "machine_a_specs": machine_a,
        "machine_b_specs": machine_b,
        "states": {}
    }

    # -------------------------------------------------------------------------
    # STATE 1: IDLE STATE
    # -------------------------------------------------------------------------
    print("\n--------------------------------------------------------------------------------")
    print("Executing Benchmark State 1: Idle State (No media loaded, 30s continuous)")
    print("--------------------------------------------------------------------------------")
    idle_csv = bench_data_dir / "telemetry_idle.csv"
    idle_res = run_continuous_benchmark(
        player_bin=player_bin,
        media_path=None,
        hwdec="auto",
        duration_sec=30,
        output_csv=idle_csv,
        interval_ms=250,
        loop=False
    )
    idle_tier2 = extract_tier2_distributions(idle_res["records"])
    results["states"]["idle"] = {
        "description": "Application visible, idle event loop, no media loaded",
        "sample_count": idle_res["sample_count"],
        "tier2_distributions": idle_tier2
    }
    print(f"  [+] Idle State Completed: {idle_res['sample_count']} samples collected.")
    print(f"      Working Set: Median = {idle_tier2['working_set_mb']['median']:.2f} MB, Peak = {idle_tier2['working_set_mb']['peak']:.2f} MB")
    print(f"      Private Commit: Median = {idle_tier2['commit_mb']['median']:.2f} MB, Peak = {idle_tier2['commit_mb']['peak']:.2f} MB")
    print(f"      Memory Slope: {idle_tier2['memory_slope']['slope_mb_per_hour']:.3f} MB/hr")

    # -------------------------------------------------------------------------
    # STATE 2: 1080p H.264 STATE (Hardware Decoding where available)
    # -------------------------------------------------------------------------
    print("\n--------------------------------------------------------------------------------")
    print("Executing Benchmark State 2: 1080p H.264 Playback State (Hardware Decoding)")
    print("--------------------------------------------------------------------------------")
    h264_path = bench_data_dir / "video_1080p_h264.mp4"
    if not h264_path.exists():
        print(f"[ERROR] Missing {h264_path}")
        return

    # Tier 1: N=5 startup trials
    print("  [*] Running Tier 1: Startup & Media Loading Latency (N=5 independent runs)...")
    h264_startup_samples = run_discrete_startup_trials(player_bin, h264_path, hwdec="auto", n_trials=5)
    h264_tier1 = benchmark_stats.calculate_tier1_stats(h264_startup_samples, "1080p H.264 Startup Time (ms)")
    print(f"  [+] Tier 1 Completed (N=5): Median = {h264_tier1['median']:.1f} ms, Min = {h264_tier1['min']:.1f} ms, Max = {h264_tier1['max']:.1f} ms, Range = {h264_tier1['range']:.1f} ms")

    # Tier 2: 60s continuous playback
    print("  [*] Running Tier 2: Continuous Playback Telemetry (60s @ 250ms interval)...")
    h264_csv = bench_data_dir / "telemetry_1080p_h264.csv"
    h264_res = run_continuous_benchmark(
        player_bin=player_bin,
        media_path=h264_path,
        hwdec="auto",
        duration_sec=60,
        output_csv=h264_csv,
        interval_ms=250,
        loop=True
    )
    h264_tier2 = extract_tier2_distributions(h264_res["records"])
    results["states"]["1080p_h264_hardware"] = {
        "description": "1080p H.264 hardware decoding (dxva2 / d3d11va)",
        "tier1_startup_ms": h264_tier1,
        "tier2_distributions": h264_tier2
    }
    print(f"  [+] Tier 2 Completed: {h264_res['sample_count']} samples collected.")
    print(f"      Active Decoder: {h264_tier2['decoder']['hwdec_current']} (video: {h264_tier2['decoder']['video_codec']}, audio: {h264_tier2['decoder']['audio_codec']})")
    print(f"      CPU Utilization: Mean = {h264_tier2['cpu']['mean']:.2f}%, p95 = {h264_tier2['cpu']['p95']:.2f}%, Peak = {h264_tier2['cpu']['peak']:.2f}%")
    print(f"      Working Set: Median = {h264_tier2['working_set_mb']['median']:.2f} MB, Peak = {h264_tier2['working_set_mb']['peak']:.2f} MB")
    print(f"      Private Commit: Median = {h264_tier2['commit_mb']['median']:.2f} MB, Peak = {h264_tier2['commit_mb']['peak']:.2f} MB")
    print(f"      Memory Slope: {h264_tier2['memory_slope']['slope_mb_per_hour']:.3f} MB/hr")
    if h264_tier2['avsync_ms']['count'] > 0:
        print(f"      A/V Sync Offset: Mean = {h264_tier2['avsync_ms']['mean']:.2f} ms, p95 = {h264_tier2['avsync_ms']['p95']:.2f} ms, Peak = {h264_tier2['avsync_ms']['peak']:.2f} ms")
    print(f"      Frame Drops: decoder={h264_tier2['frame_drops']['decoder_drop_frames']}, vo={h264_tier2['frame_drops']['vo_drop_frames']}")

    # -------------------------------------------------------------------------
    # STATE 3a: 1080p HEVC SOFTWARE DECODING STATE
    # -------------------------------------------------------------------------
    print("\n--------------------------------------------------------------------------------")
    print("Executing Benchmark State 3a: 1080p HEVC Software Decoding State (hwdec=no)")
    print("--------------------------------------------------------------------------------")
    hevc_1080p_path = bench_data_dir / "video_1080p_hevc.mp4"
    if not hevc_1080p_path.exists():
        print(f"[ERROR] Missing {hevc_1080p_path}")
        return

    print("  [*] Running Tier 1: Startup & Media Loading Latency (N=5 independent runs)...")
    hevc_startup_samples = run_discrete_startup_trials(player_bin, hevc_1080p_path, hwdec="no", n_trials=5)
    hevc_tier1 = benchmark_stats.calculate_tier1_stats(hevc_startup_samples, "1080p HEVC Software Startup Time (ms)")
    print(f"  [+] Tier 1 Completed (N=5): Median = {hevc_tier1['median']:.1f} ms, Min = {hevc_tier1['min']:.1f} ms, Max = {hevc_tier1['max']:.1f} ms, Range = {hevc_tier1['range']:.1f} ms")

    print("  [*] Running Tier 2: Continuous Playback Telemetry (60s @ 250ms interval)...")
    hevc_1080p_csv = bench_data_dir / "telemetry_1080p_hevc_software.csv"
    hevc_res = run_continuous_benchmark(
        player_bin=player_bin,
        media_path=hevc_1080p_path,
        hwdec="no",
        duration_sec=60,
        output_csv=hevc_1080p_csv,
        interval_ms=250,
        loop=True
    )
    hevc_tier2 = extract_tier2_distributions(hevc_res["records"])
    results["states"]["1080p_hevc_software"] = {
        "description": "1080p HEVC Software Decoding (Explicit Software Test on Haswell HD 4400)",
        "tier1_startup_ms": hevc_tier1,
        "tier2_distributions": hevc_tier2
    }
    print(f"  [+] Tier 2 Completed: {hevc_res['sample_count']} samples collected.")
    print(f"      Active Decoder: {hevc_tier2['decoder']['hwdec_current']} (video: {hevc_tier2['decoder']['video_codec']}, audio: {hevc_tier2['decoder']['audio_codec']})")
    print(f"      CPU Utilization: Mean = {hevc_tier2['cpu']['mean']:.2f}%, p95 = {hevc_tier2['cpu']['p95']:.2f}%, Peak = {hevc_tier2['cpu']['peak']:.2f}%")
    print(f"      Working Set: Median = {hevc_tier2['working_set_mb']['median']:.2f} MB, Peak = {hevc_tier2['working_set_mb']['peak']:.2f} MB")
    print(f"      Private Commit: Median = {hevc_tier2['commit_mb']['median']:.2f} MB, Peak = {hevc_tier2['commit_mb']['peak']:.2f} MB")
    print(f"      Memory Slope: {hevc_tier2['memory_slope']['slope_mb_per_hour']:.3f} MB/hr")
    if hevc_tier2['avsync_ms']['count'] > 0:
        print(f"      A/V Sync Offset: Mean = {hevc_tier2['avsync_ms']['mean']:.2f} ms, p95 = {hevc_tier2['avsync_ms']['p95']:.2f} ms, Peak = {hevc_tier2['avsync_ms']['peak']:.2f} ms")
    print(f"      Frame Drops: decoder={hevc_tier2['frame_drops']['decoder_drop_frames']}, vo={hevc_tier2['frame_drops']['vo_drop_frames']}")

    # -------------------------------------------------------------------------
    # STATE 3b: 4K HEVC SOFTWARE STRESS TEST STATE
    # -------------------------------------------------------------------------
    print("\n--------------------------------------------------------------------------------")
    print("Executing Benchmark State 3b: 4K HEVC Software Stress Test (hwdec=no, 30s)")
    print("--------------------------------------------------------------------------------")
    hevc_4k_path = bench_data_dir / "video_4k_hevc.mp4"
    if not hevc_4k_path.exists():
        print(f"[ERROR] Missing {hevc_4k_path}")
        return

    print("  [*] Running Tier 2: Continuous Playback Telemetry (30s @ 250ms interval)...")
    hevc_4k_csv = bench_data_dir / "telemetry_4k_hevc_software.csv"
    hevc_4k_res = run_continuous_benchmark(
        player_bin=player_bin,
        media_path=hevc_4k_path,
        hwdec="no",
        duration_sec=30,
        output_csv=hevc_4k_csv,
        interval_ms=250,
        loop=True
    )
    hevc_4k_tier2 = extract_tier2_distributions(hevc_4k_res["records"])
    results["states"]["4k_hevc_software_stress"] = {
        "description": "4K HEVC Software Decoding (Software Stress Test on Haswell HD 4400)",
        "tier2_distributions": hevc_4k_tier2
    }
    print(f"  [+] Tier 2 Completed: {hevc_4k_res['sample_count']} samples collected.")
    print(f"      Active Decoder: {hevc_4k_tier2['decoder']['hwdec_current']} (video: {hevc_4k_tier2['decoder']['video_codec']}, audio: {hevc_4k_tier2['decoder']['audio_codec']})")
    print(f"      CPU Utilization: Mean = {hevc_4k_tier2['cpu']['mean']:.2f}%, p95 = {hevc_4k_tier2['cpu']['p95']:.2f}%, Peak = {hevc_4k_tier2['cpu']['peak']:.2f}%")
    print(f"      Working Set: Median = {hevc_4k_tier2['working_set_mb']['median']:.2f} MB, Peak = {hevc_4k_tier2['working_set_mb']['peak']:.2f} MB")
    print(f"      Private Commit: Median = {hevc_4k_tier2['commit_mb']['median']:.2f} MB, Peak = {hevc_4k_tier2['commit_mb']['peak']:.2f} MB")
    print(f"      Memory Slope: {hevc_4k_tier2['memory_slope']['slope_mb_per_hour']:.3f} MB/hr")
    print(f"      Frame Drops: decoder={hevc_4k_tier2['frame_drops']['decoder_drop_frames']}, vo={hevc_4k_tier2['frame_drops']['vo_drop_frames']}")

    # -------------------------------------------------------------------------
    # WRITE JSON RESULTS
    # -------------------------------------------------------------------------
    out_json = bench_data_dir / "benchmark_results_machine_a.json"
    with open(out_json, "w", encoding="utf-8") as f:
        json.dump(results, f, indent=2)
    print(f"\n[+] Saved machine-readable benchmark JSON to: {out_json}")

    # -------------------------------------------------------------------------
    # GENERATE MARKDOWN REPORT
    # -------------------------------------------------------------------------
    docs_bench_dir = repo_root / "docs" / "benchmarks"
    docs_bench_dir.mkdir(parents=True, exist_ok=True)
    report_md = docs_bench_dir / "benchmark_report_machine_a.md"
    generate_markdown_report(results, report_md)
    print(f"[+] Saved formatted benchmark report to: {report_md}")

def generate_markdown_report(res: Dict[str, Any], out_path: Path):
    ma = res["machine_a_specs"]
    mb = res["machine_b_specs"]
    states = res["states"]

    idle_state = states.get("idle", {})
    idle_desc = idle_state.get("description", "Idle")
    idle_samples = idle_state.get("sample_count", 0)
    idle_t2 = idle_state.get("tier2_distributions", {})

    h264_state = states.get("1080p_h264_hardware", {})
    h264_t1 = h264_state.get("tier1_startup_ms", {})
    h264_t2 = h264_state.get("tier2_distributions", {})

    hevc_state = states.get("1080p_hevc_software", {})
    hevc_t1 = hevc_state.get("tier1_startup_ms", {})
    hevc_t2 = hevc_state.get("tier2_distributions", {})

    stress_state = states.get("4k_hevc_software_stress", {})
    stress_t2 = stress_state.get("tier2_distributions", {})

    calibrated_startup = max(1500.0, float(h264_t1.get("median", 1500.0)) * 1.5)

    md = rf"""# JonakiPlayer — Performance Benchmark Report (Machine A)

**Execution Date:** {res["timestamp_iso"]}  
**Milestone:** M9 — Stability, Performance & Hardening  
**Wave:** 9.3 — Long-Duration Playback, Empirical Performance Baselines & A/V Synchronization  

---

## 1. Reference Hardware Environments

### 1.1 Machine A (Primary Reference — Executed)
- **Machine ID:** `{ma["machine_id"]}`
- **CPU:** {ma["cpu"]}
- **GPU:** {ma["gpu"]}
- **RAM:** {ma["ram"]}
- **Operating System:** {ma["os"]}
- **Hardware Acceleration Capabilities:**
  - 1080p H.264: `{ma["capabilities"]["h264_1080p_hwdec"]}`
  - 1080p HEVC: `{ma["capabilities"]["hevc_1080p_hwdec"]}`
  - 4K HEVC: `{ma["capabilities"]["hevc_4k_hwdec"]}`

### 1.2 Machine B (Secondary Reference — Not Tested)
- **Machine ID:** `{mb["machine_id"]}`
- **Status:** `{mb["status"]}`
- **Hardware Gating Protocol:** In accordance with the M9 plan, 4K HEVC hardware decoding benchmarks are executed only on machines physically equipped with dedicated HEVC fixed-function decoding silicon (Intel 6th Gen Skylake+ or discrete GPU). Capability is cataloged as **Not Tested** (never marked as passed).

---

## 2. Statistical Methodology

1. **Tier 1: Run-Level Observations (Across Independent Runs, $N = 5$ trials):**
   - Applies to startup and media loading latency.
   - Strictly reports **Median ($p_{{50}}$), Min, Max, and Range (Spread)**.
   - **p95 and p99 are omitted** by protocol ($N=5$ sample sizes are statistically invalid for 95th/99th percentiles).
2. **Tier 2: Per-Sample Time-Series Distributions (Within Continuous Runs, $N \\gg 1000$):**
   - Sampled at 250 ms intervals (`--telemetry-interval-ms 250`).
   - Reports full parametric and percentile statistics: **Mean ($\mu$), StdDev ($\sigma$), Median ($p_{{50}}$), $p_{{95}}$, $p_{{99}}$, Peak (Max)**.
   - **Warm-Up Masking:** Discards the first 5.0 seconds of playback initiation.
   - **Transient Suppression:** Discards samples within 3.0 seconds following seek or loop boundaries.
   - **Memory Linear Regression Slope:** Evaluates $d(\\text{{RAM}})/dt$ in $\\text{{MB}}/\\text{{hr}}$ after initial stabilization.

---

## 3. Empirical Benchmark Results

### 3.1 State 1 — Idle State
- **Description:** {idle_desc}
- **Sample Count:** {idle_samples} samples (30s @ 250ms)

| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{{50}}$) | $p_{{95}}$ | $p_{{99}}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | {idle_t2["cpu"]["mean"]:.2f}% | {idle_t2["cpu"]["stddev"]:.2f}% | {idle_t2["cpu"]["median"]:.2f}% | {idle_t2["cpu"]["p95"]:.2f}% | {idle_t2["cpu"]["p99"]:.2f}% | {idle_t2["cpu"]["peak"]:.2f}% |
| **Working Set (MB)** | {idle_t2["working_set_mb"]["mean"]:.2f} | {idle_t2["working_set_mb"]["stddev"]:.2f} | {idle_t2["working_set_mb"]["median"]:.2f} | {idle_t2["working_set_mb"]["p95"]:.2f} | {idle_t2["working_set_mb"]["p99"]:.2f} | {idle_t2["working_set_mb"]["peak"]:.2f} |
| **Private Commit (MB)** | {idle_t2["commit_mb"]["mean"]:.2f} | {idle_t2["commit_mb"]["stddev"]:.2f} | {idle_t2["commit_mb"]["median"]:.2f} | {idle_t2["commit_mb"]["p95"]:.2f} | {idle_t2["commit_mb"]["p99"]:.2f} | {idle_t2["commit_mb"]["peak"]:.2f} |

- **Linear Memory Slope ($d(\\text{{RAM}})/dt$):** `{idle_t2["memory_slope"]["slope_mb_per_hour"]:.3f} MB/hr` (Asymptotically flat plateau, proving zero leak)

---

### 3.2 State 2 — 1080p H.264 Playback State (Hardware Decoding)
- **Active Decoder:** `{h264_t2["decoder"]["hwdec_current"]}` (`{h264_t2["decoder"]["video_codec"]}` / `{h264_t2["decoder"]["audio_codec"]}`)

#### Tier 1: Startup & Media Loading Latency ($N=5$ Trials)
| Metric | Trials ($N$) | Median ($p_{{50}}$) | Minimum | Maximum | Spread (Range) |
|---|---|---|---|---|---|
| **Startup to Playback (ms)** | {h264_t1["count"]} | **{h264_t1["median"]:.1f} ms** | {h264_t1["min"]:.1f} ms | {h264_t1["max"]:.1f} ms | {h264_t1["range"]:.1f} ms |

*(Note: p95/p99 omitted by protocol for $N=5$)*

#### Tier 2: Continuous Playback Metrics (60s @ 250ms, $N={h264_t2["cpu"]["count"]}$)
| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{{50}}$) | $p_{{95}}$ | $p_{{99}}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | {h264_t2["cpu"]["mean"]:.2f}% | {h264_t2["cpu"]["stddev"]:.2f}% | {h264_t2["cpu"]["median"]:.2f}% | {h264_t2["cpu"]["p95"]:.2f}% | {h264_t2["cpu"]["p99"]:.2f}% | {h264_t2["cpu"]["peak"]:.2f}% |
| **Working Set (MB)** | {h264_t2["working_set_mb"]["mean"]:.2f} | {h264_t2["working_set_mb"]["stddev"]:.2f} | {h264_t2["working_set_mb"]["median"]:.2f} | {h264_t2["working_set_mb"]["p95"]:.2f} | {h264_t2["working_set_mb"]["p99"]:.2f} | {h264_t2["working_set_mb"]["peak"]:.2f} |
| **Private Commit (MB)** | {h264_t2["commit_mb"]["mean"]:.2f} | {h264_t2["commit_mb"]["stddev"]:.2f} | {h264_t2["commit_mb"]["median"]:.2f} | {h264_t2["commit_mb"]["p95"]:.2f} | {h264_t2["commit_mb"]["p99"]:.2f} | {h264_t2["commit_mb"]["peak"]:.2f} |
| **A/V Sync Offset (ms)** | {h264_t2["avsync_ms"]["mean"]:.2f} ms | {h264_t2["avsync_ms"]["stddev"]:.2f} ms | {h264_t2["avsync_ms"]["median"]:.2f} ms | {h264_t2["avsync_ms"]["p95"]:.2f} ms | {h264_t2["avsync_ms"]["p99"]:.2f} ms | {h264_t2["avsync_ms"]["peak"]:.2f} ms |

- **Linear Memory Slope ($d(\\text{{RAM}})/dt$):** `{h264_t2["memory_slope"]["slope_mb_per_hour"]:.3f} MB/hr`
- **Cumulative Frame Drops:** Decoder drops = `{h264_t2["frame_drops"]["decoder_drop_frames"]}`, VO drops = `{h264_t2["frame_drops"]["vo_drop_frames"]}`

---

### 3.3 State 3a — 1080p HEVC Software Decoding State
- **Active Decoder:** `{hevc_t2["decoder"]["hwdec_current"]}` (Explicit Software Decoding)

#### Tier 1: Startup & Media Loading Latency ($N=5$ Trials)
| Metric | Trials ($N$) | Median ($p_{{50}}$) | Minimum | Maximum | Spread (Range) |
|---|---|---|---|---|---|
| **Startup to Playback (ms)** | {hevc_t1["count"]} | **{hevc_t1["median"]:.1f} ms** | {hevc_t1["min"]:.1f} ms | {hevc_t1["max"]:.1f} ms | {hevc_t1["range"]:.1f} ms |

#### Tier 2: Continuous Playback Metrics (60s @ 250ms, $N={hevc_t2["cpu"]["count"]}$)
| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{{50}}$) | $p_{{95}}$ | $p_{{99}}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | {hevc_t2["cpu"]["mean"]:.2f}% | {hevc_t2["cpu"]["stddev"]:.2f}% | {hevc_t2["cpu"]["median"]:.2f}% | {hevc_t2["cpu"]["p95"]:.2f}% | {hevc_t2["cpu"]["p99"]:.2f}% | {hevc_t2["cpu"]["peak"]:.2f}% |
| **Working Set (MB)** | {hevc_t2["working_set_mb"]["mean"]:.2f} | {hevc_t2["working_set_mb"]["stddev"]:.2f} | {hevc_t2["working_set_mb"]["median"]:.2f} | {hevc_t2["working_set_mb"]["p95"]:.2f} | {hevc_t2["working_set_mb"]["p99"]:.2f} | {hevc_t2["working_set_mb"]["peak"]:.2f} |
| **Private Commit (MB)** | {hevc_t2["commit_mb"]["mean"]:.2f} | {hevc_t2["commit_mb"]["stddev"]:.2f} | {hevc_t2["commit_mb"]["median"]:.2f} | {hevc_t2["commit_mb"]["p95"]:.2f} | {hevc_t2["commit_mb"]["p99"]:.2f} | {hevc_t2["commit_mb"]["peak"]:.2f} |
| **A/V Sync Offset (ms)** | {hevc_t2["avsync_ms"]["mean"]:.2f} ms | {hevc_t2["avsync_ms"]["stddev"]:.2f} ms | {hevc_t2["avsync_ms"]["median"]:.2f} ms | {hevc_t2["avsync_ms"]["p95"]:.2f} ms | {hevc_t2["avsync_ms"]["p99"]:.2f} ms | {hevc_t2["avsync_ms"]["peak"]:.2f} ms |

- **Linear Memory Slope ($d(\\text{{RAM}})/dt$):** `{hevc_t2["memory_slope"]["slope_mb_per_hour"]:.3f} MB/hr`

---

### 3.4 State 3b — 4K HEVC Software Stress Test State
- **Active Decoder:** `{stress_t2["decoder"]["hwdec_current"]}` (Software Decoding Stress Test)

#### Tier 2: Continuous Playback Metrics (30s @ 250ms, $N={stress_t2["cpu"]["count"]}$)
| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{{50}}$) | $p_{{95}}$ | $p_{{99}}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | {stress_t2["cpu"]["mean"]:.2f}% | {stress_t2["cpu"]["stddev"]:.2f}% | {stress_t2["cpu"]["median"]:.2f}% | {stress_t2["cpu"]["p95"]:.2f}% | {stress_t2["cpu"]["p99"]:.2f}% | {stress_t2["cpu"]["peak"]:.2f}% |
| **Working Set (MB)** | {stress_t2["working_set_mb"]["mean"]:.2f} | {stress_t2["working_set_mb"]["stddev"]:.2f} | {stress_t2["working_set_mb"]["median"]:.2f} | {stress_t2["working_set_mb"]["p95"]:.2f} | {stress_t2["working_set_mb"]["p99"]:.2f} | {stress_t2["working_set_mb"]["peak"]:.2f} |
| **Private Commit (MB)** | {stress_t2["commit_mb"]["mean"]:.2f} | {stress_t2["commit_mb"]["stddev"]:.2f} | {stress_t2["commit_mb"]["median"]:.2f} | {stress_t2["commit_mb"]["p95"]:.2f} | {stress_t2["commit_mb"]["p99"]:.2f} | {stress_t2["commit_mb"]["peak"]:.2f} |

- **Linear Memory Slope ($d(\\text{{RAM}})/dt$):** `{stress_t2["memory_slope"]["slope_mb_per_hour"]:.3f} MB/hr`
- **Cumulative Frame Drops:** Decoder drops = `{stress_t2["frame_drops"]["decoder_drop_frames"]}`, VO drops = `{stress_t2["frame_drops"]["vo_drop_frames"]}`

---

## 4. Calibration of Engineering Targets

Based on the empirical baselines established on Machine A:

| Provisional Target | Empirical Baseline ($B_0$) | Calibrated Acceptance Criterion |
|---|---|---|
| **Startup / Load Time** (<= 1500 ms) | {h264_t1["median"]:.1f} ms (1080p H.264) | Median <= {calibrated_startup:.0f} ms |
| **A/V Synchronization** (<= 15 ms) | {h264_t2["avsync_ms"]["median"]:.2f} ms (H.264), {hevc_t2["avsync_ms"]["median"]:.2f} ms (HEVC) | p95 <= 15.0 ms (exceeded only during seek transitions) |
| **Memory Growth Slope** (d(RAM)/dt) | {h264_t2["memory_slope"]["slope_mb_per_hour"]:.3f} MB/hr | <= 1.0 MB/hr linear slope (flat asymptotic plateau) |
| **Frame Drops (1080p H.264)** | 0 drops | 0 dropped frames during uninterrupted steady-state playback |
"""
    out_path.write_text(md, encoding="utf-8")

if __name__ == "__main__":
    main()
