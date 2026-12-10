"""Zero-dependency validator for IIoT MQTT telemetry payloads against telemetry_schema.json."""

from __future__ import annotations

import argparse
from datetime import datetime
import json
from pathlib import Path
import re
from typing import Any, Sequence

try:
    import jsonschema  # type: ignore[import-not-found]
except ImportError:  # pragma: no cover - optional runtime dependency
    jsonschema = None  # type: ignore[assignment]

DEFAULT_SCHEMA_PATH = Path(__file__).with_name("telemetry_schema.json")

_DEVICE_ID_RE = re.compile(r"^[a-zA-Z0-9_-]{3,64}$")
_SEMVER_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(-[a-zA-Z0-9.]+)?$")
_ALLOWED_TOP_KEYS = frozenset({
    "schema_version",
    "device_id",
    "seq",
    "timestamp_utc",
    "uptime_ms",
    "firmware_version",
    "power",
    "diagnostics",
    "sensors",
    "edge_ai_events",
})
_ALLOWED_POWER_KEYS = frozenset({"vbus_v", "rail_3v3_v", "current_ma"})
_ALLOWED_DIAG_KEYS = frozenset({
    "mcu_temp_c",
    "rssi_dbm",
    "ring_buffer_drops",
    "bus_crc_errors",
    "watchdog_resets",
})
_ALLOWED_SENSOR_KEYS = frozenset({"channel", "value", "unit", "quality"})
_ALLOWED_EVENT_KEYS = frozenset({"label", "confidence", "clip_id"})
_VALID_QUALITIES = frozenset({"GOOD", "STALE", "FAULT"})


def _is_int(value: Any) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def _is_number(value: Any) -> bool:
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def _check_range(
    errors: list[str],
    field: str,
    value: Any,
    *,
    min_val: float | None = None,
    max_val: float | None = None,
    integer_only: bool = False,
) -> None:
    ok_type = _is_int(value) if integer_only else _is_number(value)
    if not ok_type:
        expected = "integer" if integer_only else "number"
        errors.append(f"{field}: expected {expected}, got {type(value).__name__}.")
        return
    if min_val is not None and value < min_val:
        errors.append(f"{field}: {value} is below minimum {min_val}.")
    if max_val is not None and value > max_val:
        errors.append(f"{field}: {value} exceeds maximum {max_val}.")


def validate_telemetry(
    payload: Any,
    schema_path: Path | None = DEFAULT_SCHEMA_PATH,
) -> list[str]:
    """Validate an MQTT telemetry dict and return a list of human-readable errors."""
    errors: list[str] = []
    if not isinstance(payload, dict):
        return ["Payload root must be a JSON object."]

    required = ("schema_version", "device_id", "seq", "timestamp_utc", "uptime_ms", "power", "sensors")
    for key in required:
        if key not in payload:
            errors.append(f"Missing required field '{key}'.")

    extra_top = set(payload.keys()) - _ALLOWED_TOP_KEYS
    if extra_top:
        errors.append(f"Unexpected top-level fields: {sorted(extra_top)}.")

    if payload.get("schema_version") != "1.0.0":
        errors.append("schema_version must equal '1.0.0'.")

    device_id = payload.get("device_id")
    if not isinstance(device_id, str) or not _DEVICE_ID_RE.match(device_id):
        errors.append("device_id must match ^[a-zA-Z0-9_-]{3,64}$.")

    if "seq" in payload:
        _check_range(errors, "seq", payload["seq"], min_val=0, max_val=4294967295, integer_only=True)

    ts = payload.get("timestamp_utc")
    if not isinstance(ts, str):
        errors.append("timestamp_utc must be an ISO-8601 string.")
    else:
        try:
            datetime.fromisoformat(ts.replace("Z", "+00:00"))
        except ValueError:
            errors.append(f"timestamp_utc '{ts}' is not valid ISO-8601 format.")

    if "uptime_ms" in payload:
        _check_range(errors, "uptime_ms", payload["uptime_ms"], min_val=0, integer_only=True)

    if "firmware_version" in payload:
        fw = payload["firmware_version"]
        if not isinstance(fw, str) or not _SEMVER_RE.match(fw):
            errors.append("firmware_version must follow semver (e.g. '1.0.0').")

    power = payload.get("power")
    if isinstance(power, dict):
        extra_pwr = set(power.keys()) - _ALLOWED_POWER_KEYS
        if extra_pwr:
            errors.append(f"Unexpected power fields: {sorted(extra_pwr)}.")
        if "rail_3v3_v" not in power:
            errors.append("power.rail_3v3_v is required.")
        else:
            _check_range(errors, "power.rail_3v3_v", power["rail_3v3_v"], min_val=0.0, max_val=5.5)
        if "vbus_v" in power:
            _check_range(errors, "power.vbus_v", power["vbus_v"], min_val=0.0, max_val=60.0)
        if "current_ma" in power:
            _check_range(errors, "power.current_ma", power["current_ma"], min_val=0.0, max_val=50000.0)
    elif "power" in payload:
        errors.append("power must be an object.")

    if "diagnostics" in payload:
        diag = payload["diagnostics"]
        if not isinstance(diag, dict):
            errors.append("diagnostics must be an object.")
        else:
            extra_diag = set(diag.keys()) - _ALLOWED_DIAG_KEYS
            if extra_diag:
                errors.append(f"Unexpected diagnostics fields: {sorted(extra_diag)}.")
            if "mcu_temp_c" in diag:
                _check_range(errors, "diagnostics.mcu_temp_c", diag["mcu_temp_c"], min_val=-55.0, max_val=150.0)
            if "rssi_dbm" in diag:
                _check_range(errors, "diagnostics.rssi_dbm", diag["rssi_dbm"], min_val=-140, max_val=0, integer_only=True)
            for counter_key in ("ring_buffer_drops", "bus_crc_errors", "watchdog_resets"):
                if counter_key in diag:
                    _check_range(errors, f"diagnostics.{counter_key}", diag[counter_key], min_val=0, integer_only=True)

    sensors = payload.get("sensors")
    if isinstance(sensors, list):
        if not (1 <= len(sensors) <= 64):
            errors.append("sensors must contain between 1 and 64 items.")
        for idx, item in enumerate(sensors):
            prefix = f"sensors[{idx}]"
            if not isinstance(item, dict):
                errors.append(f"{prefix} must be an object.")
                continue
            extra_s = set(item.keys()) - _ALLOWED_SENSOR_KEYS
            if extra_s:
                errors.append(f"{prefix} unexpected fields: {sorted(extra_s)}.")
            for req_s in ("channel", "value", "unit", "quality"):
                if req_s not in item:
                    errors.append(f"{prefix} missing '{req_s}'.")
            if "channel" in item and (not isinstance(item["channel"], str) or not (1 <= len(item["channel"]) <= 48)):
                errors.append(f"{prefix}.channel must be a 1..48 char string.")
            if "value" in item:
                _check_range(errors, f"{prefix}.value", item["value"])
            if "unit" in item and (not isinstance(item["unit"], str) or not (1 <= len(item["unit"]) <= 16)):
                errors.append(f"{prefix}.unit must be a 1..16 char string.")
            if "quality" in item and item["quality"] not in _VALID_QUALITIES:
                errors.append(f"{prefix}.quality must be one of {sorted(_VALID_QUALITIES)}.")
    elif "sensors" in payload:
        errors.append("sensors must be an array.")

    if "edge_ai_events" in payload:
        events = payload["edge_ai_events"]
        if not isinstance(events, list) or len(events) > 32:
            errors.append("edge_ai_events must be an array of at most 32 items.")
        else:
            for idx, ev in enumerate(events):
                prefix = f"edge_ai_events[{idx}]"
                if not isinstance(ev, dict):
                    errors.append(f"{prefix} must be an object.")
                    continue
                extra_e = set(ev.keys()) - _ALLOWED_EVENT_KEYS
                if extra_e:
                    errors.append(f"{prefix} unexpected fields: {sorted(extra_e)}.")
                if not isinstance(ev.get("label"), str) or not (1 <= len(ev["label"]) <= 64):
                    errors.append(f"{prefix}.label must be a 1..64 char string.")
                if "confidence" not in ev:
                    errors.append(f"{prefix}.confidence is required.")
                else:
                    _check_range(errors, f"{prefix}.confidence", ev["confidence"], min_val=0.0, max_val=1.0)
                if "clip_id" in ev and (not isinstance(ev["clip_id"], str) or len(ev["clip_id"]) > 128):
                    errors.append(f"{prefix}.clip_id must be a string <= 128 chars.")

    if jsonschema is not None and schema_path is not None and schema_path.is_file():
        schema = json.loads(schema_path.read_text(encoding="utf-8"))
        try:
            jsonschema.validate(instance=payload, schema=schema)
        except jsonschema.ValidationError as exc:
            errors.append(f"jsonschema: {exc.message}")

    return errors


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Validate an IIoT MQTT telemetry JSON payload.")
    parser.add_argument("payload_file", type=Path, help="Path to telemetry JSON payload.")
    parser.add_argument(
        "--schema",
        type=Path,
        default=DEFAULT_SCHEMA_PATH,
        help="Path to JSON Schema file.",
    )
    args = parser.parse_args(argv)

    payload = json.loads(args.payload_file.read_text(encoding="utf-8"))
    errors = validate_telemetry(payload, schema_path=args.schema)
    if errors:
        for err in errors:
            print(f"INVALID: {err}")
        return 1

    print(f"VALID: {args.payload_file}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
