"""Modular RTSP capture, ROI cropping, timestamped video clipping, and local alert scaffold.

Designed for Edge AI / Hardware AI (HAI) nodes (Jetson, Raspberry Pi, x86 industrial PC)
where bounded memory, automatic RTSP reconnection, pre/post-event buffering, and local
non-blocking alert dispatch are required.
"""

from __future__ import annotations

import argparse
from collections import deque
from dataclasses import asdict, dataclass
from datetime import datetime, timezone
import json
import logging
from pathlib import Path
import time
from typing import Any, Callable, Iterable, Protocol, Sequence

try:
    import cv2  # type: ignore[import-not-found]
except ImportError:  # pragma: no cover - optional runtime dependency
    cv2 = None  # type: ignore[assignment]

LOGGER = logging.getLogger("rtsp_edge_pipeline")


@dataclass(frozen=True)
class RoiBox:
    """Pixel-space region of interest for spatial video cropping."""

    x: int
    y: int
    width: int
    height: int

    def validate(self) -> None:
        if self.x < 0 or self.y < 0 or self.width <= 0 or self.height <= 0:
            raise ValueError(
                f"Invalid ROI {self}: x/y must be >= 0 and width/height must be > 0."
            )


@dataclass(frozen=True)
class PipelineConfig:
    """Runtime configuration for the local RTSP Edge AI pipeline."""

    rtsp_url: str
    output_dir: Path = Path("clips")
    target_fps: float = 15.0
    pre_event_seconds: float = 4.0
    post_event_seconds: float = 6.0
    alert_cooldown_seconds: float = 10.0
    reconnect_delay_seconds: float = 2.0
    roi: RoiBox | None = None
    fourcc: str = "mp4v"

    def validate(self) -> None:
        if not self.rtsp_url:
            raise ValueError("rtsp_url must not be empty.")
        if self.target_fps <= 0.0:
            raise ValueError("target_fps must be > 0.")
        if self.pre_event_seconds < 0.0 or self.post_event_seconds < 0.0:
            raise ValueError("Clip buffer durations must be >= 0.")
        if self.alert_cooldown_seconds < 0.0:
            raise ValueError("alert_cooldown_seconds must be >= 0.")
        if self.reconnect_delay_seconds < 0.0:
            raise ValueError("reconnect_delay_seconds must be >= 0.")
        if self.roi is not None:
            self.roi.validate()


@dataclass(frozen=True)
class TimestampedFrame:
    """Single video frame paired with UTC epoch timestamp and monotonic sequence index."""

    frame: Any
    timestamp_utc: float
    frame_index: int


@dataclass(frozen=True)
class DetectionEvent:
    """Inference detection output returned by an Edge AI backend."""

    label: str
    confidence: float
    timestamp_utc: float
    bbox: tuple[int, int, int, int] | None = None


class FrameDetector(Protocol):
    """Interface for ONNX Runtime, TensorRT, OpenVINO, or NPU inference engines."""

    def detect(self, frame: Any, timestamp_utc: float) -> list[DetectionEvent]:
        """Run inference on a single BGR frame and return matching detections."""


class AlertSink(Protocol):
    """Interface for local edge alert actions (JSON log, GPIO relay, MQTT publish)."""

    def trigger(self, event: DetectionEvent, clip_path: Path | None) -> None:
        """Emit an alert for a confirmed detection and optional clip path."""


def crop_roi(frame: Any, roi: RoiBox | None) -> Any:
    """Crop a 2D/3D frame array to `roi`, clamping cleanly to frame bounds."""
    if roi is None or frame is None:
        return frame

    shape = getattr(frame, "shape", None)
    if shape is None or len(shape) < 2:
        raise ValueError("Frame must expose a 2D+ `.shape` attribute for ROI cropping.")

    frame_h, frame_w = int(shape[0]), int(shape[1])
    x0 = min(max(0, roi.x), frame_w)
    y0 = min(max(0, roi.y), frame_h)
    x1 = min(x0 + roi.width, frame_w)
    y1 = min(y0 + roi.height, frame_h)

    if x1 <= x0 or y1 <= y0:
        raise ValueError(
            f"ROI {roi} lies outside frame dimensions ({frame_w}x{frame_h})."
        )

    return frame[y0:y1, x0:x1]


def format_utc_stamp(timestamp_utc: float) -> str:
    """Format a UTC timestamp as `YYYYMMDD_HHMMSS_mmm` for deterministic filenames."""
    dt = datetime.fromtimestamp(timestamp_utc, tz=timezone.utc)
    millis = dt.microsecond // 1000
    return f"{dt:%Y%m%d_%H%M%S}_{millis:03d}"


class BoundedFrameBuffer:
    """Fixed-capacity FIFO holding pre-event frames without unbounded RAM growth."""

    def __init__(self, max_frames: int) -> None:
        if max_frames < 1:
            raise ValueError("max_frames must be >= 1.")
        self._buffer: deque[TimestampedFrame] = deque(maxlen=max_frames)

    def push(self, item: TimestampedFrame) -> None:
        self._buffer.append(item)

    def snapshot(self) -> list[TimestampedFrame]:
        return list(self._buffer)

    def __len__(self) -> int:
        return len(self._buffer)


class RtspCaptureClient:
    """Resilient local RTSP video capture wrapper built on OpenCV/FFmpeg."""

    def __init__(self, rtsp_url: str, reconnect_delay_seconds: float = 2.0) -> None:
        self._rtsp_url = rtsp_url
        self._reconnect_delay_seconds = reconnect_delay_seconds
        self._cap: Any = None

    def open(self) -> None:
        if cv2 is None:
            raise RuntimeError(
                "OpenCV (`cv2`) is required for live RTSP capture. "
                "Install `opencv-python-headless` or inject a custom frame source."
            )
        self.close()
        cap = cv2.VideoCapture(self._rtsp_url, cv2.CAP_FFMPEG)
        if not cap.isOpened():
            cap.release()
            raise ConnectionError(f"Unable to open RTSP stream: {self._rtsp_url}")
        self._cap = cap
        LOGGER.info("Connected to RTSP stream: %s", self._rtsp_url)

    def read_frame(self) -> Any | None:
        if self._cap is None:
            try:
                self.open()
            except ConnectionError as exc:
                LOGGER.warning("RTSP open failed (%s); retrying in %.1fs.", exc, self._reconnect_delay_seconds)
                time.sleep(self._reconnect_delay_seconds)
                return None

        ok, frame = self._cap.read()
        if not ok or frame is None:
            LOGGER.warning("RTSP frame read failed; reconnecting after %.1fs.", self._reconnect_delay_seconds)
            self.close()
            time.sleep(self._reconnect_delay_seconds)
            try:
                self.open()
            except ConnectionError as exc:
                LOGGER.warning("RTSP reconnect failed (%s).", exc)
                return None
            ok, frame = self._cap.read()
            if not ok or frame is None:
                return None
        return frame

    def close(self) -> None:
        if self._cap is not None:
            self._cap.release()
            self._cap = None

    def __enter__(self) -> RtspCaptureClient:
        self.open()
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()


class TimestampClipWriter:
    """Exports pre/post-event frame sequences into MP4 clips with JSON metadata."""

    def __init__(self, output_dir: Path, fps: float, fourcc: str = "mp4v") -> None:
        self._output_dir = output_dir
        self._fps = fps
        self._fourcc = fourcc
        self._output_dir.mkdir(parents=True, exist_ok=True)

    def write_clip(
        self,
        frames: Sequence[TimestampedFrame],
        trigger_event: DetectionEvent,
    ) -> Path:
        if not frames:
            raise ValueError("Cannot write an empty frame sequence.")

        stamp = format_utc_stamp(trigger_event.timestamp_utc)
        raw_label = "".join(c if c.isalnum() or c in ("-", "_") else "_" for c in trigger_event.label)
        safe_label = raw_label.strip("_") or "event"
        clip_path = self._output_dir / f"{stamp}_{safe_label}.mp4"
        meta_path = clip_path.with_suffix(".json")

        first_shape = getattr(frames[0].frame, "shape", None)
        if cv2 is not None and first_shape is not None and len(first_shape) >= 2:
            height, width = int(first_shape[0]), int(first_shape[1])
            writer = cv2.VideoWriter(
                str(clip_path),
                cv2.VideoWriter_fourcc(*self._fourcc),
                self._fps,
                (width, height),
            )
            if not writer.isOpened():
                raise RuntimeError(f"Failed to open VideoWriter for {clip_path}")
            try:
                for item in frames:
                    writer.write(item.frame)
            finally:
                writer.release()

        metadata = {
            "clip_file": clip_path.name,
            "trigger_event": asdict(trigger_event),
            "frame_count": len(frames),
            "fps": self._fps,
            "clip_start_utc": frames[0].timestamp_utc,
            "clip_end_utc": frames[-1].timestamp_utc,
        }
        meta_path.write_text(json.dumps(metadata, indent=2), encoding="utf-8")
        LOGGER.info("Saved event clip metadata: %s (%d frames)", meta_path, len(frames))
        return clip_path


class LocalAlertDispatcher:
    """Cooldown-gated local alert sink writing structured JSONL alert logs."""

    def __init__(self, alert_log_path: Path, cooldown_seconds: float = 10.0) -> None:
        self._alert_log_path = alert_log_path
        self._cooldown_seconds = cooldown_seconds
        self._last_alert_by_label: dict[str, float] = {}
        self._alert_log_path.parent.mkdir(parents=True, exist_ok=True)

    def should_trigger(self, event: DetectionEvent) -> bool:
        last_ts = self._last_alert_by_label.get(event.label)
        if last_ts is None:
            return True
        return (event.timestamp_utc - last_ts) >= self._cooldown_seconds

    def trigger(self, event: DetectionEvent, clip_path: Path | None) -> None:
        if not self.should_trigger(event):
            LOGGER.debug("Suppressed alert for '%s' within cooldown window.", event.label)
            return

        self._last_alert_by_label[event.label] = event.timestamp_utc
        payload = {
            "alert_utc": format_utc_stamp(event.timestamp_utc),
            "label": event.label,
            "confidence": round(event.confidence, 4),
            "bbox": event.bbox,
            "clip_path": str(clip_path) if clip_path is not None else None,
        }
        with self._alert_log_path.open("a", encoding="utf-8") as handle:
            handle.write(json.dumps(payload) + "\n")
        LOGGER.warning("LOCAL ALERT: %s", json.dumps(payload))


class PassThroughDetector:
    """Default no-op inference stub; replace with ONNX/TensorRT/NPU detector."""

    def detect(self, frame: Any, timestamp_utc: float) -> list[DetectionEvent]:
        _ = (frame, timestamp_utc)
        return []


class RtspEdgePipeline:
    """Coordinates RTSP ingestion, ROI cropping, pre/post clipping, and local alerts."""

    def __init__(
        self,
        config: PipelineConfig,
        detector: FrameDetector | None = None,
        alert_sink: AlertSink | None = None,
        clock_fn: Callable[[], float] = time.time,
        on_detect_hook: Callable[[DetectionEvent], None] | None = None,
    ) -> None:
        config.validate()
        self._config = config
        self._detector = detector or PassThroughDetector()
        self._alert_sink = alert_sink or LocalAlertDispatcher(
            alert_log_path=config.output_dir / "alerts.jsonl",
            cooldown_seconds=config.alert_cooldown_seconds,
        )
        self._clock_fn = clock_fn
        self._on_detect_hook = on_detect_hook

        pre_count = max(1, int(round(config.target_fps * config.pre_event_seconds)))
        self._ring = BoundedFrameBuffer(max_frames=pre_count)
        self._post_frames_target = max(0, int(round(config.target_fps * config.post_event_seconds)))
        self._clip_writer = TimestampClipWriter(
            output_dir=config.output_dir,
            fps=config.target_fps,
            fourcc=config.fourcc,
        )
        self._pending_clip_frames: list[TimestampedFrame] = []
        self._pending_event: DetectionEvent | None = None
        self._pending_remaining = 0
        self._frame_index = 0

    def process_frame(self, raw_frame: Any) -> Path | None:
        """Process a single captured frame through crop, buffer, inference, and clip export."""
        now_utc = self._clock_fn()
        cropped = crop_roi(raw_frame, self._config.roi)
        item = TimestampedFrame(
            frame=cropped,
            timestamp_utc=now_utc,
            frame_index=self._frame_index,
        )
        self._frame_index += 1
        self._ring.push(item)

        if self._pending_event is not None:
            self._pending_clip_frames.append(item)
            self._pending_remaining -= 1
            if self._pending_remaining <= 0:
                return self.flush()
            return None

        detections = self._detector.detect(cropped, now_utc)
        if detections:
            primary = max(detections, key=lambda d: d.confidence)
            if self._on_detect_hook is not None:
                self._on_detect_hook(primary)
            self._pending_event = primary
            self._pending_clip_frames = self._ring.snapshot()
            if self._post_frames_target == 0:
                return self.flush()
            self._pending_remaining = self._post_frames_target

        return None

    def flush(self) -> Path | None:
        """Finalize and dispatch any in-progress post-event clip immediately."""
        if self._pending_event is None or not self._pending_clip_frames:
            self._pending_event = None
            self._pending_clip_frames = []
            self._pending_remaining = 0
            return None

        clip_path = self._clip_writer.write_clip(
            self._pending_clip_frames, self._pending_event
        )
        self._alert_sink.trigger(self._pending_event, clip_path)
        self._pending_event = None
        self._pending_clip_frames = []
        self._pending_remaining = 0
        return clip_path

    def run_stream(self, frames: Iterable[Any]) -> list[Path]:
        """Process an iterable of frames (live RTSP stream or deterministic test feed)."""
        written_clips: list[Path] = []
        for frame in frames:
            clip_path = self.process_frame(frame)
            if clip_path is not None:
                written_clips.append(clip_path)
        flushed = self.flush()
        if flushed is not None:
            written_clips.append(flushed)
        return written_clips


def _parse_roi(raw: str | None) -> RoiBox | None:
    if not raw:
        return None
    parts = [int(part.strip()) for part in raw.split(",")]
    if len(parts) != 4:
        raise argparse.ArgumentTypeError("ROI must be formatted as 'x,y,width,height'.")
    roi = RoiBox(x=parts[0], y=parts[1], width=parts[2], height=parts[3])
    roi.validate()
    return roi


def build_arg_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Local RTSP Edge AI capture, ROI crop, and event-clipping pipeline."
    )
    parser.add_argument("--rtsp-url", required=True, help="Local camera RTSP stream URI.")
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=Path("clips"),
        help="Directory for timestamped event clips and alert logs.",
    )
    parser.add_argument("--fps", type=float, default=15.0, help="Expected stream frame rate.")
    parser.add_argument(
        "--pre-seconds", type=float, default=4.0, help="Pre-trigger ring buffer duration (s)."
    )
    parser.add_argument(
        "--post-seconds", type=float, default=6.0, help="Post-trigger recording duration (s)."
    )
    parser.add_argument(
        "--cooldown-seconds", type=float, default=10.0, help="Per-label alert cooldown (s)."
    )
    parser.add_argument(
        "--roi",
        type=_parse_roi,
        default=None,
        help="Optional spatial crop region as 'x,y,width,height'.",
    )
    parser.add_argument(
        "--max-frames",
        type=int,
        default=0,
        help="Optional frame cap for bounded runs (0 runs continuously).",
    )
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    logging.basicConfig(
        level=logging.INFO,
        format="%(asctime)s [%(levelname)s] %(name)s: %(message)s",
    )
    args = build_arg_parser().parse_args(argv)
    config = PipelineConfig(
        rtsp_url=args.rtsp_url,
        output_dir=args.output_dir,
        target_fps=args.fps,
        pre_event_seconds=args.pre_seconds,
        post_event_seconds=args.post_seconds,
        alert_cooldown_seconds=args.cooldown_seconds,
        roi=args.roi,
    )
    pipeline = RtspEdgePipeline(config=config)

    with RtspCaptureClient(config.rtsp_url, config.reconnect_delay_seconds) as client:
        try:
            count = 0
            while args.max_frames <= 0 or count < args.max_frames:
                frame = client.read_frame()
                if frame is None:
                    continue
                pipeline.process_frame(frame)
                count += 1
        finally:
            pipeline.flush()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
