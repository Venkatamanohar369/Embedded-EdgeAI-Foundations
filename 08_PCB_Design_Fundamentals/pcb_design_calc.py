"""PCB design engineering calculator for trace width, via current, clearance, and impedance."""

from __future__ import annotations

from dataclasses import dataclass
import math

COPPER_THICKNESS_MM_PER_OZ = 0.035
COPPER_THICKNESS_MIL_PER_OZ = 1.378
MIL_TO_MM = 0.0254
COPPER_RESISTIVITY_20C_OHM_M = 1.68e-8
COPPER_TEMP_COEFF_PER_C = 0.00393

IPC2221_K: dict[str, float] = {
    "external": 0.048,
    "internal": 0.024,
}


def _require_positive(value: float, name: str) -> float:
    """Validate that a numeric parameter is finite and strictly positive."""
    if not math.isfinite(value) or value <= 0.0:
        raise ValueError(f"{name} must be a finite value > 0 (got {value}).")
    return float(value)


@dataclass(frozen=True)
class TraceWidthResult:
    """Result of an IPC-2221 trace width and resistance calculation."""

    required_width_mm: float
    required_width_mil: float
    cross_section_mil2: float
    trace_resistance_ohm: float
    voltage_drop_v: float
    power_loss_w: float


def calc_trace_width(
    current_a: float,
    temp_rise_c: float = 10.0,
    copper_oz: float = 1.0,
    layer: str = "external",
    length_mm: float = 25.0,
    ambient_temp_c: float = 25.0,
) -> TraceWidthResult:
    """Calculate minimum IPC-2221 PCB trace width, DC resistance, and voltage drop."""
    _require_positive(current_a, "current_a")
    _require_positive(temp_rise_c, "temp_rise_c")
    _require_positive(copper_oz, "copper_oz")
    _require_positive(length_mm, "length_mm")
    if not math.isfinite(ambient_temp_c):
        raise ValueError("ambient_temp_c must be finite.")
    if layer not in IPC2221_K:
        raise ValueError(f"Unsupported layer '{layer}'. Choose from {sorted(IPC2221_K)}.")

    k = IPC2221_K[layer]
    area_mil2 = (current_a / (k * (temp_rise_c ** 0.44))) ** (1.0 / 0.725)
    thickness_mil = copper_oz * COPPER_THICKNESS_MIL_PER_OZ
    width_mil = area_mil2 / thickness_mil
    width_mm = width_mil * MIL_TO_MM

    trace_temp_c = ambient_temp_c + temp_rise_c
    rho = COPPER_RESISTIVITY_20C_OHM_M * (1.0 + COPPER_TEMP_COEFF_PER_C * (trace_temp_c - 20.0))
    width_m = width_mm * 1e-3
    thickness_m = copper_oz * COPPER_THICKNESS_MM_PER_OZ * 1e-3
    length_m = length_mm * 1e-3
    resistance = rho * (length_m / (width_m * thickness_m))
    v_drop = current_a * resistance
    p_loss = (current_a ** 2) * resistance

    return TraceWidthResult(
        required_width_mm=round(width_mm, 4),
        required_width_mil=round(width_mil, 2),
        cross_section_mil2=round(area_mil2, 2),
        trace_resistance_ohm=round(resistance, 5),
        voltage_drop_v=round(v_drop, 5),
        power_loss_w=round(p_loss, 5),
    )
