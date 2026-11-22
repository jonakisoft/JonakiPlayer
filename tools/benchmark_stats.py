#!/usr/bin/env python3
"""
tools/benchmark_stats.py

Statistical calculation module for JonakiPlayer M9 Wave 9.3:
- Tier 1: Run-level discrete trials (N=5): Median, Min, Max, Spread (Range). No p95/p99 on N < 20.
- Tier 2: Continuous time-series per-sample distributions (N >> 1000): Mean, StdDev, Median, p95, p99, Peak.
- A/V Sync telemetry processing: 5.0s initial warm-up masking, 3.0s transient suppression, single-stream N/A.
- Linear regression memory slope calculation: d(RAM)/dt in MB/hr.
"""

import math
from typing import List, Dict, Any, Optional, Tuple

def calculate_tier1_stats(samples: List[float], label: str = "") -> Dict[str, Any]:
    """
    Tier 1: Run-Level Observations (Across Independent Runs, typically N=5).
    Statistically valid for small sample sizes.
    Reports: Median (p50), Min, Max, Spread (Range).
    Strictly omits p95/p99 on N < 20.
    """
    n = len(samples)
    if n == 0:
        return {
            "count": 0,
            "median": 0.0,
            "min": 0.0,
            "max": 0.0,
            "range": 0.0,
            "p95": None,
            "p99": None,
            "note": "Empty sample set"
        }

    sorted_s = sorted(samples)
    min_val = sorted_s[0]
    max_val = sorted_s[-1]
    spread = max_val - min_val

    # Median
    mid = n // 2
    if n % 2 == 1:
        median_val = sorted_s[mid]
    else:
        median_val = (sorted_s[mid - 1] + sorted_s[mid]) / 2.0

    p95 = None
    p99 = None
    note = "Tier 1 discrete trial (N < 20; p95/p99 omitted by protocol)"

    if n >= 20:
        # If N >= 20, percentiles can be reported
        p95 = percentile(sorted_s, 95.0)
        p99 = percentile(sorted_s, 99.0)
        note = f"Tier 1 trial (N={n} >= 20; percentiles computed)"

    return {
        "label": label,
        "count": n,
        "median": median_val,
        "min": min_val,
        "max": max_val,
        "range": spread,
        "p95": p95,
        "p99": p99,
        "note": note
    }

def percentile(sorted_list: List[float], p: float) -> float:
    """Computes p-th percentile from a sorted list using linear interpolation."""
    if not sorted_list:
        return 0.0
    if len(sorted_list) == 1:
        return sorted_list[0]
    
    k = (len(sorted_list) - 1) * (p / 100.0)
    f = math.floor(k)
    c = math.ceil(k)
    if f == c:
        return sorted_list[int(k)]
    d0 = sorted_list[int(f)] * (c - k)
    d1 = sorted_list[int(c)] * (k - f)
    return d0 + d1

def calculate_tier2_stats(samples: List[float], label: str = "") -> Dict[str, Any]:
    """
    Tier 2: Per-Sample Time-Series Distributions (Within Continuous Runs, N >> 1000).
    Permits full parametric and non-parametric percentile reporting:
    Mean (mu), StdDev (sigma), Median (p50), 95th (p95), 99th (p99), Peak (Max), Min.
    """
    n = len(samples)
    if n == 0:
        return {
            "label": label,
            "count": 0,
            "mean": 0.0,
            "stddev": 0.0,
            "median": 0.0,
            "p95": 0.0,
            "p99": 0.0,
            "peak": 0.0,
            "min": 0.0
        }

    sorted_s = sorted(samples)
    min_val = sorted_s[0]
    max_val = sorted_s[-1]
    mean_val = sum(sorted_s) / n

    if n > 1:
        var = sum((x - mean_val) ** 2 for x in sorted_s) / (n - 1)
        stddev_val = math.sqrt(var)
    else:
        stddev_val = 0.0

    p50 = percentile(sorted_s, 50.0)
    p95 = percentile(sorted_s, 95.0)
    p99 = percentile(sorted_s, 99.0)

    return {
        "label": label,
        "count": n,
        "mean": mean_val,
        "stddev": stddev_val,
        "median": p50,
        "p95": p95,
        "p99": p99,
        "peak": max_val,
        "min": min_val
    }

def filter_avsync_telemetry(
    records: List[Dict[str, Any]],
    warmup_seconds: float = 5.0,
    transient_seconds: float = 3.0
) -> Tuple[List[float], Dict[str, Any]]:
    """
    Filters continuous telemetry records for A/V synchronization analysis:
    - Masks initial warm-up period (warmup_seconds).
    - Detects seek / loop boundaries (position rollback) and applies transient suppression.
    - Handles single-stream / NaN records cleanly.
    Returns: (valid_sync_offsets_ms, metadata)
    """
    valid_sync_offsets: List[float] = []
    single_stream_count = 0
    masked_warmup_count = 0
    masked_transient_count = 0

    last_time_pos = -1.0
    transient_until_timestamp_ms = -1.0

    for r in records:
        ts_ms = float(r.get("timestamp_ms", 0))
        time_pos = float(r.get("time_pos", 0))
        avsync_valid = int(r.get("avsync_valid", 0)) == 1

        # Check if single stream (audio-only or video-only)
        if not avsync_valid:
            single_stream_count += 1
            continue

        avsync_raw = r.get("avsync")
        try:
            avsync_val = float(avsync_raw)
            if math.isnan(avsync_val):
                single_stream_count += 1
                continue
        except (ValueError, TypeError):
            single_stream_count += 1
            continue

        # 1. Warm-up Masking (first N seconds of playback run)
        if ts_ms < (warmup_seconds * 1000.0) or time_pos < warmup_seconds:
            masked_warmup_count += 1
            last_time_pos = time_pos
            continue

        # 2. Loop / Seek Transient Suppression
        # Position rollback or jump > 2.0s indicates seek/loop
        if last_time_pos >= 0:
            if time_pos < (last_time_pos - 0.5) or abs(time_pos - last_time_pos) > 2.0:
                transient_until_timestamp_ms = ts_ms + (transient_seconds * 1000.0)

        last_time_pos = time_pos

        if transient_until_timestamp_ms > 0 and ts_ms < transient_until_timestamp_ms:
            masked_transient_count += 1
            continue

        # Valid sample: convert to milliseconds (abs offset)
        offset_ms = abs(avsync_val) * 1000.0
        valid_sync_offsets.append(offset_ms)

    meta = {
        "total_records": len(records),
        "valid_sync_samples": len(valid_sync_offsets),
        "single_stream_or_nan_count": single_stream_count,
        "masked_warmup_count": masked_warmup_count,
        "masked_transient_count": masked_transient_count,
        "status": "VALID" if len(valid_sync_offsets) > 0 else ("N/A - Single Stream" if single_stream_count > 0 else "NO_SAMPLES")
    }

    return valid_sync_offsets, meta

def calculate_linear_regression_slope(
    time_series: List[Tuple[float, float]]
) -> Dict[str, float]:
    """
    Computes ordinary least squares linear regression slope and R^2 for (time_sec, memory_bytes).
    Returns:
    - slope_bytes_per_sec
    - slope_mb_per_hour: d(RAM)/dt in MB/hr
    - intercept
    - r_squared
    """
    n = len(time_series)
    if n < 2:
        return {
            "slope_bytes_per_sec": 0.0,
            "slope_mb_per_hour": 0.0,
            "intercept": 0.0,
            "r_squared": 0.0
        }

    sum_x = sum(pt[0] for pt in time_series)
    sum_y = sum(pt[1] for pt in time_series)
    mean_x = sum_x / n
    mean_y = sum_y / n

    ss_xx = sum((pt[0] - mean_x) ** 2 for pt in time_series)
    ss_yy = sum((pt[1] - mean_y) ** 2 for pt in time_series)
    ss_xy = sum((pt[0] - mean_x) * (pt[1] - mean_y) for pt in time_series)

    if ss_xx == 0.0:
        slope = 0.0
    else:
        slope = ss_xy / ss_xx

    intercept = mean_y - slope * mean_x

    # R^2
    if ss_xx * ss_yy > 0.0:
        r_squared = (ss_xy ** 2) / (ss_xx * ss_yy)
    else:
        r_squared = 0.0

    # Convert bytes/sec to MB/hr: slope * 3600 / (1024 * 1024)
    slope_mb_hr = slope * 3600.0 / (1024.0 * 1024.0)

    return {
        "slope_bytes_per_sec": slope,
        "slope_mb_per_hour": slope_mb_hr,
        "intercept": intercept,
        "r_squared": r_squared
    }
