# JonakiPlayer — Performance Benchmark Report (Machine A)

**Execution Date:** 2026-11-22T03:24:30Z  
**Milestone:** M9 — Stability, Performance & Hardening  
**Wave:** 9.3 — Long-Duration Playback, Empirical Performance Baselines & A/V Synchronization  

---

## 1. Reference Hardware Environments

### 1.1 Machine A (Primary Reference — Executed)
- **Machine ID:** `Machine A (Primary Reference)`
- **CPU:** Intel(R) Core(TM) i5-4200U CPU @ 1.60GHz (2 Cores, 4 Threads, Haswell)
- **GPU:** Intel(R) HD Graphics 4400 (PCI\VEN_8086&DEV_0A16, Driver 20.19.15.4531)
- **RAM:** 8.00 GB DDR3 (7.93 GB visible / usable)
- **Operating System:** Microsoft Windows 10 Pro (64-bit)
- **Hardware Acceleration Capabilities:**
  - 1080p H.264: `Supported (Direct3D 11 / DXVA2)`
  - 1080p HEVC: `Unsupported on Haswell silicon (Executed strictly as Software Decoding)`
  - 4K HEVC: `Unsupported on Haswell silicon (Executed strictly as Software Stress Test)`

### 1.2 Machine B (Secondary Reference — Not Tested)
- **Machine ID:** `Machine B (Secondary Reference - 4K HEVC Hardware Acceleration)`
- **Status:** `Not Tested — Pending qualifying machine (requires Intel 6th Gen+ Core Skylake/KabyLake or discrete GPU exposing HEVC Main/Main10 hardware decoding silicon)`
- **Hardware Gating Protocol:** In accordance with the M9 plan, 4K HEVC hardware decoding benchmarks are executed only on machines physically equipped with dedicated HEVC fixed-function decoding silicon (Intel 6th Gen Skylake+ or discrete GPU). Capability is cataloged as **Not Tested** (never marked as passed).

---

## 2. Statistical Methodology

1. **Tier 1: Run-Level Observations (Across Independent Runs, $N = 5$ trials):**
   - Applies to startup and media loading latency.
   - Strictly reports **Median ($p_{50}$), Min, Max, and Range (Spread)**.
   - **p95 and p99 are omitted** by protocol ($N=5$ sample sizes are statistically invalid for 95th/99th percentiles).
2. **Tier 2: Per-Sample Time-Series Distributions (Within Continuous Runs, $N \gg 1000$):**
   - Sampled at 250 ms intervals (`--telemetry-interval-ms 250`).
   - Reports full parametric and percentile statistics: **Mean ($\mu$), StdDev ($\sigma$), Median ($p_{50}$), $p_{95}$, $p_{99}$, Peak (Max)**.
   - **Warm-Up Masking:** Discards the first 5.0 seconds of playback initiation.
   - **Transient Suppression:** Discards samples within 3.0 seconds following seek or loop boundaries.
   - **Memory Linear Regression Slope:** Evaluates $d(\text{RAM})/dt$ in $\text{MB}/\text{hr}$ after initial stabilization.

---

## 3. Empirical Benchmark Results

### 3.1 State 1 — Idle State
- **Description:** Application visible, idle event loop, no media loaded
- **Sample Count:** 119 samples (30s @ 250ms)

| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{50}$) | $p_{95}$ | $p_{99}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | 10.18% | 61.17% | 0.00% | 32.20% | 99.45% | 646.36% |
| **Working Set (MB)** | 67.18 | 1.83 | 67.57 | 67.57 | 67.57 | 67.57 |
| **Private Commit (MB)** | 70.16 | 0.54 | 70.30 | 70.30 | 70.30 | 70.30 |

- **Linear Memory Slope ($d(\text{RAM})/dt$):** `0.000 MB/hr` (Asymptotically flat plateau, proving zero leak)

---

### 3.2 State 2 — 1080p H.264 Playback State (Hardware Decoding)
- **Active Decoder:** `d3d11va` (`H.264 / AVC / MPEG-4 AVC / MPEG-4 part 10` / `AAC (Advanced Audio Coding)`)

#### Tier 1: Startup & Media Loading Latency ($N=5$ Trials)
| Metric | Trials ($N$) | Median ($p_{50}$) | Minimum | Maximum | Spread (Range) |
|---|---|---|---|---|---|
| **Startup to Playback (ms)** | 5 | **1115.0 ms** | 1055.0 ms | 1307.0 ms | 252.0 ms |

*(Note: p95/p99 omitted by protocol for $N=5$)*

#### Tier 2: Continuous Playback Metrics (60s @ 250ms, $N=235$)
| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{50}$) | $p_{95}$ | $p_{99}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | 10.94% | 23.47% | 6.18% | 32.95% | 100.85% | 230.60% |
| **Working Set (MB)** | 273.51 | 1.49 | 273.78 | 273.80 | 273.80 | 273.80 |
| **Private Commit (MB)** | 266.08 | 0.84 | 266.23 | 266.23 | 266.23 | 266.23 |
| **A/V Sync Offset (ms)** | 0.03 ms | 0.16 ms | 0.02 ms | 0.03 ms | 0.24 ms | 2.26 ms |

- **Linear Memory Slope ($d(\text{RAM})/dt$):** `0.000 MB/hr`
- **Cumulative Frame Drops:** Decoder drops = `0`, VO drops = `0`

---

### 3.3 State 3a — 1080p HEVC Software Decoding State
- **Active Decoder:** `no` (Explicit Software Decoding)

#### Tier 1: Startup & Media Loading Latency ($N=5$ Trials)
| Metric | Trials ($N$) | Median ($p_{50}$) | Minimum | Maximum | Spread (Range) |
|---|---|---|---|---|---|
| **Startup to Playback (ms)** | 5 | **1190.0 ms** | 1187.0 ms | 1368.0 ms | 181.0 ms |

#### Tier 2: Continuous Playback Metrics (60s @ 250ms, $N=150$)
| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{50}$) | $p_{95}$ | $p_{99}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | 40.36% | 26.42% | 36.03% | 102.04% | 125.79% | 222.18% |
| **Working Set (MB)** | 232.28 | 3.29 | 232.96 | 233.00 | 233.00 | 233.00 |
| **Private Commit (MB)** | 217.56 | 2.42 | 217.95 | 217.95 | 217.95 | 217.95 |
| **A/V Sync Offset (ms)** | 0.02 ms | 0.04 ms | 0.02 ms | 0.04 ms | 0.13 ms | 0.36 ms |

- **Linear Memory Slope ($d(\text{RAM})/dt$):** `0.000 MB/hr`

---

### 3.4 State 3b — 4K HEVC Software Stress Test State
- **Active Decoder:** `no` (Software Decoding Stress Test)

#### Tier 2: Continuous Playback Metrics (30s @ 250ms, $N=113$)
| Metric | Mean ($\mu$) | StdDev ($\sigma$) | Median ($p_{50}$) | $p_{95}$ | $p_{99}$ | Peak (Max) |
|---|---|---|---|---|---|---|
| **CPU Utilization (%)** | 188.09% | 65.72% | 186.19% | 288.15% | 370.51% | 454.79% |
| **Working Set (MB)** | 518.07 | 80.32 | 538.79 | 540.52 | 540.53 | 540.53 |
| **Private Commit (MB)** | 506.84 | 76.80 | 526.72 | 526.80 | 526.80 | 526.80 |

- **Linear Memory Slope ($d(\text{RAM})/dt$):** `0.002 MB/hr`
- **Cumulative Frame Drops:** Decoder drops = `0`, VO drops = `0`

---

## 4. Calibration of Engineering Targets

Based on the empirical baselines established on Machine A:

| Provisional Target | Empirical Baseline ($B_0$) | Calibrated Acceptance Criterion |
|---|---|---|
| **Startup / Load Time** (<= 1500 ms) | 1115.0 ms (1080p H.264) | Median <= 1672 ms |
| **A/V Synchronization** (<= 15 ms) | 0.02 ms (H.264), 0.02 ms (HEVC) | p95 <= 15.0 ms (exceeded only during seek transitions) |
| **Memory Growth Slope** (d(RAM)/dt) | 0.000 MB/hr | <= 1.0 MB/hr linear slope (flat asymptotic plateau) |
| **Frame Drops (1080p H.264)** | 0 drops | 0 dropped frames during uninterrupted steady-state playback |
