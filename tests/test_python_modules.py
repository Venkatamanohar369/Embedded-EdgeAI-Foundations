"""Host unit tests for Electronics, Protocols, Edge AI, IIoT, and Robotics Python modules."""

from __future__ import annotations

import json
from pathlib import Path
import sys
import tempfile
import unittest

try:
    import numpy as np
except ImportError:  # pragma: no cover
    np = None  # type: ignore[assignment]

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "00_Electronics_And_Troubleshooting"))
sys.path.insert(0, str(REPO_ROOT / "02_Protocols_UART_SPI_I2C_CAN"))
sys.path.insert(0, str(REPO_ROOT / "05_EdgeAI_HardwareAI"))
sys.path.insert(0, str(REPO_ROOT / "06_IoT_IIoT_Pipelines"))
sys.path.insert(0, str(REPO_ROOT / "07_Robotics_Control"))

from can_dbc_decoder import CanSignalDef, decode_frame  # noqa: E402
from hardware_sizing_calc import (  # noqa: E402
    calc_i2c_pullup,
    calc_led_resistor,
    calc_rc_filter,
    calc_voltage_divider,
)
from model_latency_profiler import summarize_latencies  # noqa: E402
from rtsp_edge_pipeline import (  # noqa: E402
    BoundedFrameBuffer,
    DetectionEvent,
    LocalAlertDispatcher,
    PipelineConfig,
    RoiBox,
    RtspEdgePipeline,
    TimestampedFrame,
    crop_roi,
)
from sqlite_store_forward import SqliteTelemetryOutbox  # noqa: E402
from step_response_sim import simulate_first_order_pid  # noqa: E402
from telemetry_validator import validate_telemetry  # noqa: E402


class DummyFrame:
    """Minimal 2D array stub supporting `.shape` and `[y0:y1, x0:x1]` slicing."""

    def __init__(self, height: int, width: int, marker: int) -> None:
        self.shape = (height, width, 3)
        self.marker = marker

    def __getitem__(self, slices: tuple[slice, slice]) -> DummyFrame:
        y_slice, x_slice = slices
        h = (y_slice.stop or self.shape[0]) - (y_slice.start or 0)
        w = (x_slice.stop or self.shape[1]) - (x_slice.start or 0)
        return DummyFrame(h, w, self.marker)


class StubDetector:
    """Triggers a detection on specified frame index."""

    def __init__(self, trigger_index: int) -> None:
        self._trigger_index = trigger_index
        self._seen = 0

    def detect(self, _frame: object, timestamp_utc: float) -> list[DetectionEvent]:
        idx = self._seen
        self._seen += 1
        if idx == self._trigger_index:
            return [
                DetectionEvent(
                    label="safety/vest_missing",
                    confidence=0.94,
                    timestamp_utc=timestamp_utc,
                    bbox=(10, 10, 50, 50),
                )
            ]
        return []


class TestHardwareSizingCalc(unittest.TestCase):
    def test_i2c_and_divider_and_rc_and_led(self) -> None:
        i2c = calc_i2c_pullup(vcc_v=3.3, bus_capacitance_pf=50.0, mode="fast")
        self.assertGreaterEqual(i2c.recommended_e24_ohm, i2c.r_min_ohm)
        self.assertLessEqual(i2c.recommended_e24_ohm, i2c.r_max_ohm)
        self.assertLess(i2c.estimated_rise_time_ns, 300.0)

        div = calc_voltage_divider(v_in_v=5.0, r1_top_ohm=1800.0, r2_bot_ohm=3300.0)
        self.assertAlmostEqual(div.v_out_v, 3.2353, places=3)
        self.assertTrue(div.adc_impedance_ok)

        rc = calc_rc_filter(r_ohm=1000.0, c_uf=0.1)
        self.assertAlmostEqual(rc.cutoff_hz, 1591.549, places=2)

        led = calc_led_resistor(vcc_v=3.3, vf_v=2.0, target_if_ma=4.0)
        self.assertEqual(led.e24_ohm, 330.0)


class TestCanDbcDecoder(unittest.TestCase):
    def test_little_and_signed_and_big_endian(self) -> None:
        # Bytes 0..1 LE signed (-250 * 0.1 = -25.0 A), Bytes 2..3 Motorola BE unsigned (0x01F4 = 500 -> 50.0 V)
        payload = bytes([0x06, 0xFF, 0x01, 0xF4, 0x00, 0x00, 0x00, 0x00])
        signals = [
            CanSignalDef("pack_current_a", start_bit=0, bit_length=16, endianness="little", signed=True, scale=0.1),
            CanSignalDef("bus_voltage_v", start_bit=23, bit_length=16, endianness="big", signed=False, scale=0.1),
        ]
        decoded = decode_frame(payload, signals)
        self.assertAlmostEqual(decoded["pack_current_a"], -25.0, places=3)
        self.assertAlmostEqual(decoded["bus_voltage_v"], 50.0, places=3)


class TestEdgeAiModules(unittest.TestCase):
    def test_crop_roi_bounds(self) -> None:
        frame = DummyFrame(480, 640, marker=1)
        cropped = crop_roi(frame, RoiBox(x=600, y=400, width=100, height=200))
        self.assertEqual(cropped.shape, (80, 40, 3))

        with self.assertRaises(ValueError):
            crop_roi(frame, RoiBox(x=700, y=0, width=10, height=10))

    def test_bounded_buffer_maxlen(self) -> None:
        buf = BoundedFrameBuffer(max_frames=3)
        for idx in range(5):
            buf.push(TimestampedFrame(frame=idx, timestamp_utc=float(idx), frame_index=idx))
        self.assertEqual(len(buf), 3)
        self.assertEqual([f.frame_index for f in buf.snapshot()], [2, 3, 4])

    def test_pipeline_clipping_hook_and_flush(self) -> None:
        with tempfile.TemporaryDirectory() as tmp_dir:
            out_dir = Path(tmp_dir)
            clock_now = [1700000000.0]

            def fake_clock() -> float:
                val = clock_now[0]
                clock_now[0] += 0.2
                return val

            immediate_hits: list[str] = []
            cfg = PipelineConfig(
                rtsp_url="rtsp://127.0.0.1:8554/cam0",
                output_dir=out_dir,
                target_fps=5.0,
                pre_event_seconds=0.4,
                post_event_seconds=0.4,
                alert_cooldown_seconds=5.0,
                roi=RoiBox(x=0, y=0, width=320, height=240),
            )
            pipeline = RtspEdgePipeline(
                config=cfg,
                detector=StubDetector(trigger_index=2),
                clock_fn=fake_clock,
                on_detect_hook=lambda ev: immediate_hits.append(ev.label),
            )

            if np is not None:
                frames = [np.full((480, 640, 3), i * 30, dtype=np.uint8) for i in range(6)]
            else:
                frames = [DummyFrame(480, 640, marker=i) for i in range(6)]
            clips = pipeline.run_stream(frames)

            self.assertEqual(immediate_hits, ["safety/vest_missing"])
            self.assertEqual(len(clips), 1)
            meta = json.loads(clips[0].with_suffix(".json").read_text(encoding="utf-8"))
            self.assertEqual(meta["frame_count"], 4)

    def test_alert_cooldown(self) -> None:
        with tempfile.TemporaryDirectory() as tmp_dir:
            dispatcher = LocalAlertDispatcher(Path(tmp_dir) / "alerts.jsonl", cooldown_seconds=10.0)
            dispatcher.trigger(DetectionEvent("intrusion", 0.9, 100.0), None)
            dispatcher.trigger(DetectionEvent("intrusion", 0.95, 105.0), None)
            dispatcher.trigger(DetectionEvent("intrusion", 0.92, 111.0), None)
            lines = (Path(tmp_dir) / "alerts.jsonl").read_text(encoding="utf-8").splitlines()
            self.assertEqual(len(lines), 2)

    def test_latency_profiler(self) -> None:
        summary = summarize_latencies([10.0, 12.0, 15.0, 20.0, 40.0], deadline_ms=33.33, warmup_discarded=2)
        self.assertEqual(summary.sample_count, 5)
        self.assertEqual(summary.deadline_misses, 1)
        self.assertAlmostEqual(summary.p50_ms, 15.0, places=3)
        self.assertEqual(summary.max_ms, 40.0)


class TestIiotAndRoboticsModules(unittest.TestCase):
    def test_sample_payload_valid(self) -> None:
        sample_path = REPO_ROOT / "06_IoT_IIoT_Pipelines" / "sample_telemetry.json"
        payload = json.loads(sample_path.read_text(encoding="utf-8"))
        self.assertEqual(validate_telemetry(payload), [])

    def test_invalid_payload_detected(self) -> None:
        sample_path = REPO_ROOT / "06_IoT_IIoT_Pipelines" / "sample_telemetry.json"
        payload = json.loads(sample_path.read_text(encoding="utf-8"))
        payload["power"]["rail_3v3_v"] = 9.9
        payload["unexpected_field"] = True
        payload.pop("device_id")
        self.assertGreaterEqual(len(validate_telemetry(payload)), 3)

    def test_sqlite_store_forward_bounded(self) -> None:
        with tempfile.TemporaryDirectory() as tmp_dir:
            db_path = Path(tmp_dir) / "outbox.sqlite3"
            with SqliteTelemetryOutbox(db_path, max_rows=3) as outbox:
                for seq in range(5):
                    outbox.enqueue("edge/node01/telemetry", {"seq": seq}, float(seq))
                self.assertEqual(outbox.count(), 3)
                batch = outbox.peek_batch(limit=2)
                self.assertEqual([item.payload["seq"] for item in batch], [2, 3])
                outbox.ack_batch([item.row_id for item in batch])
                self.assertEqual(outbox.count(), 1)
                self.assertEqual(outbox.peek_batch()[0].payload["seq"], 4)

    def test_step_response_simulator(self) -> None:
        rows, metrics = simulate_first_order_pid(kp=2.5, ki=4.0, kd=0.05, duration_s=5.0)
        self.assertEqual(len(rows), 500)
        self.assertLess(abs(metrics.steady_state_error), 0.5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
