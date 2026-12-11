"""Hardware bench sizing calculator for I2C pull-ups, ADC dividers, RC filters, and LEDs."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
import math
from typing import Sequence

E24_MANTISSAS: tuple[float, ...] = (
    1.0, 1.1, 1.2, 1.3, 1.5, 1.6, 1.8, 2.0,
    2.2, 2.4, 2.7, 3.0, 3.3, 3.6, 3.9, 4.3,
    4.7, 5.1, 5.6, 6.2, 6.8, 7.5, 8.2, 9.1,
)

I2C_MAX_RISE_TIME_NS: dict[str, float] = {
    "standard": 1000.0,   # 100 kHz
    "fast": 300.0,        # 400 kHz
    "fast_plus": 120.0,   # 1 MHz
}


def nearest_e24(ohms: float) -> float:
    """Return the nearest standard E24 resistor value in ohms."""
    if ohms <= 0.0:
        raise ValueError("Resistance must be > 0.")
    exponent = math.floor(math.log10(ohms))
    best = E24_MANTISSAS[0] * (10.0 ** exponent)
    best_err = abs(ohms - best)
    for exp_offset in (-1, 0, 1):
        scale = 10.0 ** (exponent + exp_offset)
        for m in E24_MANTISSAS:
            candidate = m * scale
            err = abs(ohms - candidate)
            if err < best_err:
                best = candidate
                best_err = err
    return round(best, 4)


@dataclass(frozen=True)
class I2cPullupResult:
    r_min_ohm: float
    r_max_ohm: float
    recommended_e24_ohm: float
    estimated_rise_time_ns: float


def calc_i2c_pullup(
    vcc_v: float,
    bus_capacitance_pf: float,
    mode: str = "fast",
    v_ol_max_v: float = 0.4,
    i_ol_ma: float = 3.0,
) -> I2cPullupResult:
    """Compute valid I2C open-drain pull-up bounds per NXP UM10204."""
    if mode not in I2C_MAX_RISE_TIME_NS:
        raise ValueError(f"Unsupported I2C mode '{mode}'. Choose from {sorted(I2C_MAX_RISE_TIME_NS)}.")
    if vcc_v <= v_ol_max_v or bus_capacitance_pf <= 0.0 or i_ol_ma <= 0.0:
        raise ValueError("Invalid voltage, capacitance, or sink current parameters.")

    tr_max_s = I2C_MAX_RISE_TIME_NS[mode] * 1e-9
    c_bus_f = bus_capacitance_pf * 1e-12
    i_ol_a = i_ol_ma * 1e-3

    r_min = (vcc_v - v_ol_max_v) / i_ol_a
    r_max = tr_max_s / (0.8473 * c_bus_f)

    if r_min > r_max:
        raise ValueError(
            f"No valid pull-up exists (R_min={r_min:.1f} > R_max={r_max:.1f}); reduce C_bus."
        )

    midpoint = math.sqrt(r_min * r_max)
    rec = nearest_e24(midpoint)
    if rec < r_min:
        rec = nearest_e24(r_min * 1.15)
    if rec > r_max:
        rec = nearest_e24(r_max * 0.85)

    est_tr_ns = 0.8473 * rec * c_bus_f * 1e9
    return I2cPullupResult(
        r_min_ohm=round(r_min, 2),
        r_max_ohm=round(r_max, 2),
        recommended_e24_ohm=rec,
        estimated_rise_time_ns=round(est_tr_ns, 2),
    )


@dataclass(frozen=True)
class VoltageDividerResult:
    v_out_v: float
    r_thevenin_ohm: float
    quiescent_current_ma: float
    adc_impedance_ok: bool


def calc_voltage_divider(
    v_in_v: float,
    r1_top_ohm: float,
    r2_bot_ohm: float,
    max_adc_source_ohm: float = 10000.0,
) -> VoltageDividerResult:
    """Compute output voltage, Thevenin source impedance, and quiescent current."""
    if r1_top_ohm <= 0.0 or r2_bot_ohm <= 0.0 or max_adc_source_ohm <= 0.0:
        raise ValueError("Resistor values and impedance limit must be > 0.")

    v_out = v_in_v * (r2_bot_ohm / (r1_top_ohm + r2_bot_ohm))
    r_th = (r1_top_ohm * r2_bot_ohm) / (r1_top_ohm + r2_bot_ohm)
    i_ma = (v_in_v / (r1_top_ohm + r2_bot_ohm)) * 1e3
    return VoltageDividerResult(
        v_out_v=round(v_out, 4),
        r_thevenin_ohm=round(r_th, 2),
        quiescent_current_ma=round(i_ma, 4),
        adc_impedance_ok=(r_th <= max_adc_source_ohm),
    )


@dataclass(frozen=True)
class RcFilterResult:
    cutoff_hz: float
    tau_ms: float
    rise_time_10_90_ms: float


def calc_rc_filter(r_ohm: float, c_uf: float) -> RcFilterResult:
    """Compute 1st-order RC low-pass cutoff frequency, time constant, and 10-90% rise time."""
    if r_ohm <= 0.0 or c_uf <= 0.0:
        raise ValueError("R and C must be > 0.")
    c_f = c_uf * 1e-6
    tau_s = r_ohm * c_f
    fc = 1.0 / (2.0 * math.pi * tau_s)
    tr_s = 2.1972 * tau_s  # ln(9) * RC
    return RcFilterResult(
        cutoff_hz=round(fc, 3),
        tau_ms=round(tau_s * 1e3, 4),
        rise_time_10_90_ms=round(tr_s * 1e3, 4),
    )


@dataclass(frozen=True)
class LedResistorResult:
    exact_ohm: float
    e24_ohm: float
    actual_current_ma: float
    power_mw: float
    min_rated_power_mw: float


def calc_led_resistor(
    vcc_v: float,
    vf_v: float,
    target_if_ma: float,
) -> LedResistorResult:
    """Compute LED current-limiting resistor, E24 pick, and 2x derated power rating."""
    if vcc_v <= vf_v or target_if_ma <= 0.0:
        raise ValueError("vcc_v must exceed vf_v and target_if_ma must be > 0.")
    exact = (vcc_v - vf_v) / (target_if_ma * 1e-3)
    e24 = nearest_e24(exact)
    actual_i_a = (vcc_v - vf_v) / e24
    power_w = (actual_i_a ** 2) * e24
    return LedResistorResult(
        exact_ohm=round(exact, 2),
        e24_ohm=e24,
        actual_current_ma=round(actual_i_a * 1e3, 3),
        power_mw=round(power_w * 1e3, 3),
        min_rated_power_mw=round(power_w * 2.0 * 1e3, 3),
    )


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Bench electronics sizing calculator.")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_i2c = sub.add_parser("i2c", help="Size I2C open-drain pull-up resistors.")
    p_i2c.add_argument("--vcc", type=float, default=3.3)
    p_i2c.add_argument("--cbus-pf", type=float, required=True)
    p_i2c.add_argument("--mode", choices=sorted(I2C_MAX_RISE_TIME_NS), default="fast")

    p_div = sub.add_parser("divider", help="Analyze voltage divider and ADC impedance.")
    p_div.add_argument("--vin", type=float, required=True)
    p_div.add_argument("--r1", type=float, required=True)
    p_div.add_argument("--r2", type=float, required=True)

    p_rc = sub.add_parser("rc", help="Compute 1st-order RC low-pass filter response.")
    p_rc.add_argument("--r", type=float, required=True)
    p_rc.add_argument("--c-uf", type=float, required=True)

    p_led = sub.add_parser("led", help="Size LED series resistor with 2x power derating.")
    p_led.add_argument("--vcc", type=float, default=3.3)
    p_led.add_argument("--vf", type=float, default=2.0)
    p_led.add_argument("--if-ma", type=float, default=4.0)
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    args = build_arg_parser().parse_args(argv)
    if args.cmd == "i2c":
        print(calc_i2c_pullup(args.vcc, args.cbus_pf, args.mode))
    elif args.cmd == "divider":
        print(calc_voltage_divider(args.vin, args.r1, args.r2))
    elif args.cmd == "rc":
        print(calc_rc_filter(args.r, args.c_uf))
    elif args.cmd == "led":
        print(calc_led_resistor(args.vcc, args.vf, args.if_ma))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
