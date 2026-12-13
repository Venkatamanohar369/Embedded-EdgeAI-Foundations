"""Automated PCB design-rule auditor comparing a board specification to fab capabilities."""

from __future__ import annotations

import argparse
from dataclasses import asdict, dataclass
import json
from pathlib import Path
from typing import Any, Sequence

DEFAULT_RULES_PATH = Path(__file__).resolve().parent / "fab_design_rules.json"

_MIN_METRIC_CHECKS: tuple[tuple[str, str, str], ...] = (
    ("min_trace_width_mm", "min_trace_width_mm", "Minimum trace width"),
    ("min_trace_clearance_mm", "min_trace_clearance_mm", "Minimum trace clearance"),
    ("min_via_drill_mm", "min_via_drill_mm", "Minimum via drill diameter"),
    ("min_via_diameter_mm", "min_via_diameter_mm", "Minimum via pad diameter"),
    ("min_edge_clearance_mm", "min_edge_clearance_mm", "Copper-to-board-edge clearance"),
    ("min_silkscreen_width_mm", "min_silkscreen_width_mm", "Silkscreen stroke width"),
    ("min_silkscreen_height_mm", "min_silkscreen_height_mm", "Silkscreen text height"),
)


@dataclass(frozen=True)
class DrcAuditResult:
    """Outcome of auditing a board specification against a fab capability profile."""

    passed: bool
    profile: str
    board_name: str
    computed_annular_ring_mm: float
    computed_aspect_ratio: float
    violations: tuple[str, ...]
    warnings: tuple[str, ...]


def load_fab_profiles(rules_path: Path = DEFAULT_RULES_PATH) -> dict[str, dict[str, Any]]:
    """Load fabrication capability profiles from JSON."""
    data = json.loads(rules_path.read_text(encoding="utf-8"))
    profiles = data.get("profiles")
    if not isinstance(profiles, dict) or not profiles:
        raise ValueError(f"Invalid fab rules file: missing 'profiles' object in {rules_path}.")
    return profiles


def audit_board_spec(
    board_spec: dict[str, Any],
    profile_name: str = "standard_2layer",
    rules_path: Path = DEFAULT_RULES_PATH,
) -> DrcAuditResult:
    """Audit a PCB design specification dictionary against the selected fab profile."""
    profiles = load_fab_profiles(rules_path)
    if profile_name not in profiles:
        raise ValueError(f"Unknown profile '{profile_name}'. Choose from {sorted(profiles)}.")

    rules = profiles[profile_name]
    violations: list[str] = []
    warnings: list[str] = []

    board_name = str(board_spec.get("board_name", "unnamed_board"))
    layers = int(board_spec["layers"])
    board_thickness_mm = float(board_spec["board_thickness_mm"])
    via_drill_mm = float(board_spec["min_via_drill_mm"])
    via_diam_mm = float(board_spec["min_via_diameter_mm"])

    if via_drill_mm <= 0.0 or board_thickness_mm <= 0.0:
        raise ValueError("board_thickness_mm and min_via_drill_mm must be > 0.")

    if layers > int(rules["layers"]):
        violations.append(
            f"Layer count {layers} exceeds profile '{profile_name}' limit of {rules['layers']} layers."
        )

    for spec_key, rule_key, label in _MIN_METRIC_CHECKS:
        actual = float(board_spec[spec_key])
        minimum = float(rules[rule_key])
        if actual < minimum:
            violations.append(f"{label} {actual:.3f} mm is below fab minimum {minimum:.3f} mm.")

    annular_ring_mm = (via_diam_mm - via_drill_mm) / 2.0
    if annular_ring_mm < float(rules["min_annular_ring_mm"]):
        violations.append(
            f"Via annular ring {annular_ring_mm:.3f} mm is below fab minimum "
            f"{float(rules['min_annular_ring_mm']):.3f} mm."
        )

    aspect_ratio = board_thickness_mm / via_drill_mm
    if aspect_ratio > float(rules["max_aspect_ratio"]):
        violations.append(
            f"Via aspect ratio {aspect_ratio:.2f}:1 exceeds fab max {float(rules['max_aspect_ratio']):.2f}:1."
        )

    if int(board_spec.get("unrouted_nets", 0)) != 0:
        violations.append(f"Board has {int(board_spec['unrouted_nets'])} unrouted net(s).")
    if int(board_spec.get("erc_errors", 0)) != 0:
        violations.append(f"Schematic has {int(board_spec['erc_errors'])} unresolved ERC error(s).")

    if not bool(board_spec.get("has_solid_ground_plane", False)):
        warnings.append("No solid ground plane flagged; verify return-current paths and EMI margins.")
    if not bool(board_spec.get("silkscreen_clipped_off_pads", True)):
        warnings.append("Silkscreen not clipped off pads; ink on copper degrades solder joints.")

    return DrcAuditResult(
        passed=(len(violations) == 0),
        profile=profile_name,
        board_name=board_name,
        computed_annular_ring_mm=round(annular_ring_mm, 4),
        computed_aspect_ratio=round(aspect_ratio, 2),
        violations=tuple(violations),
        warnings=tuple(warnings),
    )


def main(argv: Sequence[str] | None = None) -> int:
    """CLI entrypoint for auditing a board spec JSON file."""
    parser = argparse.ArgumentParser(description="Audit a PCB board spec JSON against fab rules.")
    parser.add_argument("board_spec_json", type=Path, help="Path to board specification JSON.")
    parser.add_argument("--profile", default="standard_2layer", help="Fab rule profile name.")
    parser.add_argument("--rules", type=Path, default=DEFAULT_RULES_PATH, help="Path to fab rules JSON.")
    args = parser.parse_args(argv)

    spec = json.loads(args.board_spec_json.read_text(encoding="utf-8"))
    result = audit_board_spec(spec, profile_name=args.profile, rules_path=args.rules)
    print(json.dumps(asdict(result), indent=2))
    return 0 if result.passed else 1


if __name__ == "__main__":
    raise SystemExit(main())
