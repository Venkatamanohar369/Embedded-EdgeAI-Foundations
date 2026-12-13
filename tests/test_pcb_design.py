"""Unit tests for Stage 08 PCB design calculators and DRC auditor."""

from __future__ import annotations

import contextlib
import io
import json
from pathlib import Path
import sys
import unittest

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "08_PCB_Design_Fundamentals"))

from pcb_design_calc import (  # noqa: E402
    calc_clearance,
    calc_decoupling_plan,
    calc_microstrip_impedance,
    calc_trace_width,
    calc_via_current,
    main as calc_main,
)
from pcb_drc_audit import audit_board_spec, main as audit_main  # noqa: E402


class TestPcbDesignCalc(unittest.TestCase):
    def test_trace_width_external_and_internal_scaling(self) -> None:
        ext = calc_trace_width(current_a=2.5, temp_rise_c=10.0, copper_oz=1.0, layer="external", length_mm=40.0)
        intl = calc_trace_width(current_a=2.5, temp_rise_c=10.0, copper_oz=1.0, layer="internal", length_mm=40.0)
        self.assertGreater(ext.required_width_mm, 0.9)
        self.assertLess(ext.required_width_mm, 1.3)
        self.assertGreater(intl.required_width_mm, ext.required_width_mm)
        self.assertGreater(ext.voltage_drop_v, 0.0)

        with self.assertRaises(ValueError):
            calc_trace_width(current_a=0.0)
        with self.assertRaises(ValueError):
            calc_trace_width(current_a=1.0, layer="unknown")

    def test_via_current_and_aspect_ratio(self) -> None:
        ok_via = calc_via_current(drill_mm=0.30, current_a=1.2, board_thickness_mm=1.6)
        self.assertTrue(ok_via.aspect_ratio_ok)
        self.assertEqual(ok_via.recommended_parallel_vias, 1)

        high_i = calc_via_current(drill_mm=0.20, current_a=5.0, board_thickness_mm=2.0)
        self.assertFalse(high_i.aspect_ratio_ok)
        self.assertGreater(high_i.recommended_parallel_vias, 1)

    def test_clearance_and_high_voltage_warning(self) -> None:
        low_v = calc_clearance(peak_voltage_v=5.0, surface="external_coated")
        self.assertFalse(low_v.high_voltage_warning)
        self.assertGreaterEqual(low_v.recommended_beginner_mm, 0.15)

        hv = calc_clearance(peak_voltage_v=240.0, surface="external_bare")
        self.assertTrue(hv.high_voltage_warning)
        self.assertGreaterEqual(hv.ipc2221_min_mm, 1.25)

        above_500 = calc_clearance(peak_voltage_v=700.0, surface="external_bare")
        self.assertAlmostEqual(above_500.ipc2221_min_mm, 3.50, places=2)

    def test_microstrip_impedance_and_decoupling(self) -> None:
        imp = calc_microstrip_impedance(width_mm=0.25, height_mm=0.18, er=4.2, copper_oz=1.0, spacing_mm=0.20)
        self.assertGreater(imp.z0_ohm, 45.0)
        self.assertLess(imp.z0_ohm, 65.0)
        self.assertIsNotNone(imp.zdiff_ohm)
        assert imp.zdiff_ohm is not None
        self.assertGreater(imp.zdiff_ohm, 80.0)
        self.assertLess(imp.zdiff_ohm, 105.0)

        with self.assertRaises(ValueError):
            calc_microstrip_impedance(width_mm=2.0, height_mm=0.1)

        dec = calc_decoupling_plan(vdd_pin_pairs=4, include_analog_vdda=True, high_speed_clock_mhz=84.0)
        self.assertEqual(dec.local_100nf_count, 5)
        self.assertEqual(dec.local_10nf_rf_count, 2)
        self.assertEqual(dec.bulk_10uf_count, 1)


    def test_cli_json_output(self) -> None:
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = calc_main(["trace", "--current", "1.5", "--length-mm", "30"])
        self.assertEqual(rc, 0)
        payload = json.loads(buf.getvalue())
        self.assertIn("required_width_mm", payload)
        self.assertGreater(payload["required_width_mm"], 0.0)


class TestPcbDrcAudit(unittest.TestCase):
    def test_sample_board_passes_beginner_and_standard_profiles(self) -> None:
        spec_path = REPO_ROOT / "08_PCB_Design_Fundamentals" / "sample_board_spec.json"
        spec = json.loads(spec_path.read_text(encoding="utf-8"))

        for profile in ("beginner_safe_2layer", "standard_2layer", "standard_4layer"):
            res = audit_board_spec(spec, profile_name=profile)
            self.assertTrue(res.passed, f"Expected {profile} to pass, got {res.violations}")
            self.assertEqual(res.violations, ())
            self.assertEqual(res.warnings, ())

        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = audit_main([str(spec_path), "--profile", "beginner_safe_2layer"])
        self.assertEqual(rc, 0)
        self.assertTrue(json.loads(buf.getvalue())["passed"])

    def test_drc_violations_and_warnings_detected(self) -> None:
        bad_spec = {
            "board_name": "faulty_rev0",
            "layers": 4,
            "board_thickness_mm": 2.0,
            "min_trace_width_mm": 0.10,
            "min_trace_clearance_mm": 0.10,
            "min_via_drill_mm": 0.20,
            "min_via_diameter_mm": 0.30,
            "min_edge_clearance_mm": 0.15,
            "min_silkscreen_width_mm": 0.10,
            "min_silkscreen_height_mm": 0.50,
            "unrouted_nets": 2,
            "erc_errors": 1,
            "has_solid_ground_plane": False,
            "silkscreen_clipped_off_pads": False,
        }
        res = audit_board_spec(bad_spec, profile_name="beginner_safe_2layer")
        self.assertFalse(res.passed)
        self.assertGreaterEqual(len(res.violations), 8)
        self.assertEqual(len(res.warnings), 2)
