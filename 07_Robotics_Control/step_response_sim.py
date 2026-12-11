"""Host step-response simulator & CSV exporter for discrete PID tuning validation."""

from __future__ import annotations

import argparse
import csv
from dataclasses import dataclass
from pathlib import Path
from typing import Sequence


@dataclass(frozen=True)
class StepMetrics:
    setpoint: float
    final_value: float
    overshoot_pct: float
    settling_time_s: float
    steady_state_error: float


def simulate_first_order_pid(
    kp: float,
    ki: float,
    kd: float,
    dt_s: float = 0.01,
    tau_d_s: float = 0.02,
    out_min: float = -100.0,
    out_max: float = 100.0,
    setpoint: float = 50.0,
    plant_tau_s: float = 0.5,
    duration_s: float = 4.0,
) -> tuple[list[dict[str, float]], StepMetrics]:
    """Simulate a 1st-order plant under discrete PID with conditional anti-windup."""
    if dt_s <= 0.0 or plant_tau_s <= 0.0 or duration_s <= 0.0:
        raise ValueError("dt_s, plant_tau_s, and duration_s must be > 0.")

    steps = max(1, int(round(duration_s / dt_s)))
    integrator = 0.0
    prev_meas = 0.0
    filtered_d = 0.0
    plant_y = 0.0
    max_y = 0.0
    rows: list[dict[str, float]] = []

    for k in range(steps):
        t = k * dt_s
        err = setpoint - plant_y
        p_term = kp * err

        if k > 0:
            raw_d_meas = (plant_y - prev_meas) / dt_s
            if tau_d_s > 0.0:
                alpha = dt_s / (tau_d_s + dt_s)
                filtered_d += alpha * ((-raw_d_meas) - filtered_d)
            else:
                filtered_d = -raw_d_meas
            d_term = kd * filtered_d
        else:
            d_term = 0.0
        prev_meas = plant_y

        if ki != 0.0:
            cand_i = integrator + ki * err * dt_s
            unclamped = p_term + cand_i + d_term
            sat_hi = unclamped > out_max and err > 0.0
            sat_lo = unclamped < out_min and err < 0.0
            if not sat_hi and not sat_lo:
                i_min = min(0.0, out_min)
                i_max = max(0.0, out_max)
                integrator = max(i_min, min(cand_i, i_max))

        cmd = max(out_min, min(p_term + integrator + d_term, out_max))
        rows.append({
            "time_s": round(t, 4),
            "setpoint": setpoint,
            "measurement": round(plant_y, 4),
            "command": round(cmd, 4),
        })

        plant_y += (dt_s / plant_tau_s) * (-plant_y + cmd)
        max_y = max(max_y, plant_y)

    overshoot = max(0.0, ((max_y - setpoint) / abs(setpoint)) * 100.0) if setpoint != 0.0 else 0.0
    tol = 0.02 * abs(setpoint) if setpoint != 0.0 else 0.02
    settling_time = duration_s
    for idx in range(len(rows) - 1, -1, -1):
        if abs(rows[idx]["measurement"] - setpoint) > tol:
            settling_time = rows[min(idx + 1, len(rows) - 1)]["time_s"]
            break
    else:
        settling_time = 0.0

    metrics = StepMetrics(
        setpoint=setpoint,
        final_value=rows[-1]["measurement"],
        overshoot_pct=round(overshoot, 2),
        settling_time_s=round(settling_time, 3),
        steady_state_error=round(setpoint - rows[-1]["measurement"], 4),
    )
    return rows, metrics


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="PID step-response simulator.")
    parser.add_argument("--kp", type=float, default=2.5)
    parser.add_argument("--ki", type=float, default=4.0)
    parser.add_argument("--kd", type=float, default=0.05)
    parser.add_argument("--csv-out", type=Path, default=None)
    args = parser.parse_args(argv)

    rows, metrics = simulate_first_order_pid(kp=args.kp, ki=args.ki, kd=args.kd)
    print(metrics)

    if args.csv_out is not None:
        args.csv_out.parent.mkdir(parents=True, exist_ok=True)
        with args.csv_out.open("w", newline="", encoding="utf-8") as handle:
            writer = csv.DictWriter(handle, fieldnames=["time_s", "setpoint", "measurement", "command"])
            writer.writeheader()
            writer.writerows(rows)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
