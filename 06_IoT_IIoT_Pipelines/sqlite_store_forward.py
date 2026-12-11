"""Bounded SQLite WAL store-and-forward outbox for offline-resilient IIoT telemetry."""

from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path
import sqlite3
from typing import Any


@dataclass(frozen=True)
class QueuedTelemetry:
    row_id: int
    topic: str
    payload: dict[str, Any]
    created_utc: float


class SqliteTelemetryOutbox:
    """FIFO disk-backed queue with bounded capacity to protect edge flash storage."""

    def __init__(self, db_path: Path, max_rows: int = 10000) -> None:
        if max_rows < 1:
            raise ValueError("max_rows must be >= 1.")
        self._db_path = db_path
        self._max_rows = max_rows
        self._db_path.parent.mkdir(parents=True, exist_ok=True)
        self._conn = sqlite3.connect(str(self._db_path))
        self._conn.execute("PRAGMA journal_mode=WAL;")
        self._conn.execute("PRAGMA synchronous=NORMAL;")
        self._conn.execute(
            """
            CREATE TABLE IF NOT EXISTS telemetry_outbox (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                topic TEXT NOT NULL,
                payload_json TEXT NOT NULL,
                created_utc REAL NOT NULL
            );
            """
        )
        self._conn.commit()

    def count(self) -> int:
        row = self._conn.execute("SELECT COUNT(*) FROM telemetry_outbox;").fetchone()
        return int(row[0]) if row else 0

    def enqueue(self, topic: str, payload: dict[str, Any], created_utc: float) -> int:
        """Insert a telemetry message, evicting the oldest entries if over max_rows."""
        if not topic:
            raise ValueError("topic must not be empty.")
        encoded = json.dumps(payload, separators=(",", ":"))
        cur = self._conn.execute(
            "INSERT INTO telemetry_outbox (topic, payload_json, created_utc) VALUES (?, ?, ?);",
            (topic, encoded, created_utc),
        )
        row_id = int(cur.lastrowid or 0)

        excess = self.count() - self._max_rows
        if excess > 0:
            self._conn.execute(
                """
                DELETE FROM telemetry_outbox
                WHERE id IN (SELECT id FROM telemetry_outbox ORDER BY id ASC LIMIT ?);
                """,
                (excess,),
            )

        self._conn.commit()
        return row_id

    def peek_batch(self, limit: int = 50) -> list[QueuedTelemetry]:
        """Fetch up to `limit` oldest pending messages without deleting them."""
        if limit < 1:
            return []
        rows = self._conn.execute(
            "SELECT id, topic, payload_json, created_utc FROM telemetry_outbox ORDER BY id ASC LIMIT ?;",
            (limit,),
        ).fetchall()
        return [
            QueuedTelemetry(
                row_id=int(r[0]),
                topic=str(r[1]),
                payload=json.loads(str(r[2])),
                created_utc=float(r[3]),
            )
            for r in rows
        ]

    def ack_batch(self, row_ids: list[int]) -> int:
        """Delete acknowledged row IDs after successful MQTT PUBACK."""
        if not row_ids:
            return 0
        placeholders = ",".join("?" for _ in row_ids)
        cur = self._conn.execute(
            f"DELETE FROM telemetry_outbox WHERE id IN ({placeholders});",
            tuple(row_ids),
        )
        self._conn.commit()
        return int(cur.rowcount)

    def close(self) -> None:
        self._conn.close()

    def __enter__(self) -> SqliteTelemetryOutbox:
        return self

    def __exit__(self, *_exc: object) -> None:
        self.close()
