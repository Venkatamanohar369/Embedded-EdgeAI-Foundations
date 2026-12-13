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


@dataclass(frozen=True)
class ViaResult:
    """Result of a plated through-hole via current, resistance, and aspect-ratio check."""

    max_current_per_via_a: float
    recommended_parallel_vias: int
    barrel_cross_section_mil2: float
    via_resistance_mohm: float
    aspect_ratio: float
    aspect_ratio_ok: bool


def calc_via_current(
    drill_mm: float,
    current_a: float = 1.0,
    temp_rise_c: float = 10.0,
    plating_thickness_mm: float = 0.025,
    board_thickness_mm: float = 1.6,
    max_aspect_ratio: float = 8.0,
) -> ViaResult:
    """Compute plated through-hole via ampacity, resistance, and drill aspect ratio."""
    _require_positive(drill_mm, "drill_mm")
    _require_positive(current_a, "current_a")
    _require_positive(temp_rise_c, "temp_rise_c")
    _require_positive(plating_thickness_mm, "plating_thickness_mm")
    _require_positive(board_thickness_mm, "board_thickness_mm")
    _require_positive(max_aspect_ratio, "max_aspect_ratio")

    area_mm2 = math.pi * plating_thickness_mm * (drill_mm + plating_thickness_mm)
    area_mil2 = area_mm2 / (MIL_TO_MM ** 2)
    max_i = IPC2221_K["external"] * (temp_rise_c ** 0.44) * (area_mil2 ** 0.725)

    rho = COPPER_RESISTIVITY_20C_OHM_M * (1.0 + COPPER_TEMP_COEFF_PER_C * (25.0 + temp_rise_c - 20.0))
    via_res_ohm = rho * (board_thickness_mm * 1e-3) / (area_mm2 * 1e-6)
    aspect = board_thickness_mm / drill_mm
    parallel_vias = max(1, math.ceil(current_a / max_i))

    return ViaResult(
        max_current_per_via_a=round(max_i, 3),
        recommended_parallel_vias=parallel_vias,
        barrel_cross_section_mil2=round(area_mil2, 2),
        via_resistance_mohm=round(via_res_ohm * 1e3, 3),
        aspect_ratio=round(aspect, 2),
        aspect_ratio_ok=(aspect <= max_aspect_ratio),
    )


# IPC-2221 Table 6-1 conductor spacing brackets: (max_voltage_v, spacing_mm)
_IPC2221_CLEARANCE_TABLE: dict[str, tuple[tuple[float, float], ...]] = {
    "internal": (
        (100.0, 0.10),
        (300.0, 0.20),
        (500.0, 0.25),
    ),
    "external_bare": (
        (30.0, 0.10),
        (150.0, 0.60),
        (300.0, 1.25),
        (500.0, 2.50),
    ),
    "external_coated": (
        (30.0, 0.05),
        (100.0, 0.13),
        (300.0, 0.40),
        (500.0, 0.80),
    ),
}

_IPC2221_ABOVE_500V_SLOPE_MM_PER_V: dict[str, float] = {
    "internal": 0.0025,
    "external_bare": 0.0050,
    "external_coated": 0.00305,
}


@dataclass(frozen=True)
class ClearanceResult:
    """Result of an IPC-2221 peak-voltage clearance calculation."""

    ipc2221_min_mm: float
    recommended_beginner_mm: float
    surface: str
    high_voltage_warning: bool


def calc_clearance(
    peak_voltage_v: float,
    surface: str = "external_coated",
    fab_min_clearance_mm: float = 0.15,
) -> ClearanceResult:
    """Estimate IPC-2221 conductor-to-conductor clearance for a peak voltage."""
    if not math.isfinite(peak_voltage_v) or peak_voltage_v < 0.0:
        raise ValueError(f"peak_voltage_v must be finite and >= 0 (got {peak_voltage_v}).")
    _require_positive(fab_min_clearance_mm, "fab_min_clearance_mm")
    if surface not in _IPC2221_CLEARANCE_TABLE:
        raise ValueError(
            f"Unsupported surface '{surface}'. Choose from {sorted(_IPC2221_CLEARANCE_TABLE)}."
        )

    brackets = _IPC2221_CLEARANCE_TABLE[surface]
    ipc_mm: float | None = None
    for max_v, spacing in brackets:
        if peak_voltage_v <= max_v:
            ipc_mm = spacing
            break
    if ipc_mm is None:
        base_mm = brackets[-1][1]
        slope = _IPC2221_ABOVE_500V_SLOPE_MM_PER_V[surface]
        ipc_mm = base_mm + slope * (peak_voltage_v - 500.0)

    margin_mm = ipc_mm * 1.25 if peak_voltage_v > 30.0 else ipc_mm
    recommended = max(fab_min_clearance_mm, margin_mm)

    return ClearanceResult(
        ipc2221_min_mm=round(ipc_mm, 3),
        recommended_beginner_mm=round(recommended, 3),
        surface=surface,
        high_voltage_warning=(peak_voltage_v >= 48.0),
    )


SPEED_OF_LIGHT_M_S = 299_792_458.0


@dataclass(frozen=True)
class MicrostripImpedanceResult:
    """Estimated single-ended and edge-coupled differential microstrip impedance."""

    z0_ohm: float
    zdiff_ohm: float | None
    effective_er: float
    propagation_delay_ps_per_mm: float


def calc_microstrip_impedance(
    width_mm: float,
    height_mm: float,
    er: float = 4.2,
    copper_oz: float = 1.0,
    spacing_mm: float | None = None,
) -> MicrostripImpedanceResult:
    """Estimate IPC-2141 single-ended Z0 and edge-coupled differential Zdiff."""
    _require_positive(width_mm, "width_mm")
    _require_positive(height_mm, "height_mm")
    _require_positive(copper_oz, "copper_oz")
    if not math.isfinite(er) or er < 1.0:
        raise ValueError(f"er must be finite and >= 1.0 (got {er}).")
    if spacing_mm is not None:
        _require_positive(spacing_mm, "spacing_mm")

    t_mm = copper_oz * COPPER_THICKNESS_MM_PER_OZ
    denom = 0.8 * width_mm + t_mm
    ratio = (5.98 * height_mm) / denom
    if ratio <= 1.0:
        raise ValueError(
            "Trace is too wide relative to dielectric height for IPC-2141 microstrip formula."
        )

    z0 = (87.0 / math.sqrt(er + 1.41)) * math.log(ratio)
    er_eff = 0.5 * (er + 1.0) + 0.5 * (er - 1.0) / math.sqrt(1.0 + 12.0 * (height_mm / width_mm))
    delay_ps_per_mm = (math.sqrt(er_eff) / SPEED_OF_LIGHT_M_S) * 1e9

    zdiff: float | None = None
    if spacing_mm is not None:
        coupling = 0.48 * math.exp(-0.96 * (spacing_mm / height_mm))
        zdiff = round(2.0 * z0 * (1.0 - coupling), 2)

    return MicrostripImpedanceResult(
        z0_ohm=round(z0, 2),
        zdiff_ohm=zdiff,
        effective_er=round(er_eff, 3),
        propagation_delay_ps_per_mm=round(delay_ps_per_mm, 3),
    )
