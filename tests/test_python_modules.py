"""Host unit tests for Python Edge AI and IIoT modules."""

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
sys.path.insert(0, str(REPO_ROOT / "05_EdgeAI_HardwareAI"))
sys.path.insert(0, str(REPO_ROOT / "06_IoT_IIoT_Pipelines"))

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
    """Triggers a detection on specified frame markers."""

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


class TestEdgeAiPipeline(unittest.TestCase):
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
                pre_event_seconds=0.4,   # 2 pre-event frames
                post_event_seconds=0.4,  # 2 post-event frames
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
            meta_file = clips[0].with_suffix(".json")
            self.assertTrue(meta_file.is_file())
            meta = json.loads(meta_file.read_text(encoding="utf-8"))
            self.assertEqual(meta["frame_count"], 4)  # 2 pre/trigger + 2 post

            alerts_path = out_dir / "alerts.jsonl"
            self.assertTrue(alerts_path.is_file())
            alert_lines = alerts_path.read_text(encoding="utf-8").strip().splitlines()
            self.assertEqual(len(alert_lines), 1)

    def test_alert_cooldown(self) -> None:
        with tempfile.TemporaryDirectory() as tmp_dir:
            dispatcher = LocalAlertDispatcher(Path(tmp_dir) / "alerts.jsonl", cooldown_seconds=10.0)
            ev1 = DetectionEvent("intrusion", 0.9, 100.0)
            ev2 = DetectionEvent("intrusion", 0.95, 105.0)
            ev3 = DetectionEvent("intrusion", 0.92, 111.0)
            dispatcher.trigger(ev1, None)
            dispatcher.trigger(ev2, None)
            dispatcher.trigger(ev3, None)
            lines = (Path(tmp_dir) / "alerts.jsonl").read_text(encoding="utf-8").splitlines()
            self.assertEqual(len(lines), 2)


class TestTelemetryValidator(unittest.TestCase):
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
        errors = validate_telemetry(payload)
        self.assertGreaterEqual(len(errors), 3)


if __name__ == "__main__":
    unittest.main(verbosity=2)
