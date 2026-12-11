"""Edge AI inference latency, jitter, and deadline-miss profiler (p50/p95/p99)."""

from __future__ import annotations

from dataclasses import asdict, dataclass
import json
import math
from pathlib import Path
import time
from typing import Callable


@dataclass(frozen=True)
class LatencySummary:
    sample_count: int
    warmup_discarded: int
    deadline_ms: float
    deadline_misses: int
    deadline_miss_rate_pct: float
    mean_ms: float
    p50_ms: float
    p95_ms: float
    p99_ms: float
    max_ms: float
    throughput_fps: float


def percentile(sorted_values: list[float], pct: float) -> float:
    """Compute linear-interpolated percentile over a non-empty sorted list."""
    if not sorted_values:
        raise ValueError("Cannot compute percentile of an empty list.")
    if not (0.0 <= pct <= 100.0):
        raise ValueError("pct must be in [0, 100].")

    if len(sorted_values) == 1:
        return sorted_values[0]

    rank = (pct / 100.0) * (len(sorted_values) - 1)
    lo = math.floor(rank)
    hi = math.ceil(rank)
    frac = rank - lo
    return sorted_values[lo] + frac * (sorted_values[hi] - sorted_values[lo])


def summarize_latencies(
    latencies_ms: list[float],
    deadline_ms: float,
    warmup_discarded: int = 0,
) -> LatencySummary:
    """Summarize inference frame durations into real-time tail latency metrics."""
    if not latencies_ms:
        raise ValueError("latencies_ms must not be empty.")
    if deadline_ms <= 0.0:
        raise ValueError("deadline_ms must be > 0.")

    ordered = sorted(latencies_ms)
    count = len(ordered)
    mean_ms = sum(ordered) / count
    misses = sum(1 for val in ordered if val > deadline_ms)
    fps = 1000.0 / mean_ms if mean_ms > 0.0 else 0.0

    return LatencySummary(
        sample_count=count,
        warmup_discarded=warmup_discarded,
        deadline_ms=round(deadline_ms, 3),
        deadline_misses=misses,
        deadline_miss_rate_pct=round((misses / count) * 100.0, 3),
        mean_ms=round(mean_ms, 4),
        p50_ms=round(percentile(ordered, 50.0), 4),
        p95_ms=round(percentile(ordered, 95.0), 4),
        p99_ms=round(percentile(ordered, 99.0), 4),
        max_ms=round(ordered[-1], 4),
        throughput_fps=round(fps, 2),
    )


def benchmark_callable(
    infer_fn: Callable[[], object],
    iterations: int = 100,
    warmup: int = 10,
    deadline_ms: float = 33.33,
    clock_ns: Callable[[], int] = time.perf_counter_ns,
) -> LatencySummary:
    """Measure an Edge AI inference callable after discarding cold warmup runs."""
    if iterations < 1 or warmup < 0:
        raise ValueError("iterations must be >= 1 and warmup >= 0.")

    for _ in range(warmup):
        infer_fn()

    samples_ms: list[float] = []
    for _ in range(iterations):
        t0 = clock_ns()
        infer_fn()
        t1 = clock_ns()
        samples_ms.append((t1 - t0) / 1_000_000.0)

    return summarize_latencies(samples_ms, deadline_ms=deadline_ms, warmup_discarded=warmup)


def export_summary_json(summary: LatencySummary, out_path: Path) -> None:
    """Persist latency summary report to disk as formatted JSON."""
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(asdict(summary), indent=2), encoding="utf-8")
