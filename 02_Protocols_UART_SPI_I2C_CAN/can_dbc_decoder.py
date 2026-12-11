"""CAN 2.0B / CAN-FD signal bit-unpacking decoder (Intel little-endian & Motorola big-endian)."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Literal, Sequence

Endianness = Literal["little", "big"]


@dataclass(frozen=True)
class CanSignalDef:
    """Signal layout definition compatible with DBC bit-numbering conventions."""

    name: str
    start_bit: int
    bit_length: int
    endianness: Endianness = "little"
    signed: bool = False
    scale: float = 1.0
    offset: float = 0.0
    unit: str = ""


def _extract_little_endian(payload: bytes, start_bit: int, bit_length: int) -> int:
    value = 0
    for i in range(bit_length):
        bit_pos = start_bit + i
        byte_idx = bit_pos // 8
        bit_in_byte = bit_pos % 8
        if byte_idx >= len(payload):
            raise ValueError(f"Signal exceeds payload length ({len(payload)} bytes).")
        bit_val = (payload[byte_idx] >> bit_in_byte) & 0x01
        value |= bit_val << i
    return value


def _extract_big_endian_dbc(payload: bytes, start_bit: int, bit_length: int) -> int:
    """Unpack Motorola MSB-first signal using DBC sawtooth bit numbering."""
    value = 0
    byte_idx = start_bit // 8
    bit_in_byte = start_bit % 8
    for _ in range(bit_length):
        if byte_idx >= len(payload):
            raise ValueError(f"Signal exceeds payload length ({len(payload)} bytes).")
        bit_val = (payload[byte_idx] >> bit_in_byte) & 0x01
        value = (value << 1) | bit_val
        if bit_in_byte == 0:
            byte_idx += 1
            bit_in_byte = 7
        else:
            bit_in_byte -= 1
    return value


def decode_signal(payload: bytes, sig: CanSignalDef) -> float:
    """Decode and scale one physical CAN signal from raw frame bytes."""
    if sig.start_bit < 0 or sig.bit_length < 1 or sig.bit_length > 64:
        raise ValueError(f"Invalid bit geometry for signal '{sig.name}'.")

    if sig.endianness == "little":
        raw = _extract_little_endian(payload, sig.start_bit, sig.bit_length)
    elif sig.endianness == "big":
        raw = _extract_big_endian_dbc(payload, sig.start_bit, sig.bit_length)
    else:
        raise ValueError(f"Unsupported endianness: {sig.endianness}")

    if sig.signed:
        sign_bit = 1 << (sig.bit_length - 1)
        if raw & sign_bit:
            raw -= 1 << sig.bit_length

    return (raw * sig.scale) + sig.offset


def decode_frame(payload: bytes, signals: Sequence[CanSignalDef]) -> dict[str, float]:
    """Decode all defined signals from a CAN 2.0B (<=8B) or CAN-FD (<=64B) payload."""
    return {sig.name: decode_signal(payload, sig) for sig in signals}
