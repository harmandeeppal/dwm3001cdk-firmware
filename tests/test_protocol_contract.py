"""Cross-language C <-> Python wire-protocol ABI contract tests (protocol v1)."""

from __future__ import annotations

import re
import struct
import sys
from pathlib import Path

import pytest

REPO_ROOT = Path(__file__).resolve().parents[1]
if str(REPO_ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(REPO_ROOT / "tools"))

import decode_gateway_capture as decoder  # noqa: E402

WEARABLE_HEADER = (
    REPO_ROOT / "firmware/qorvo_qm33_motion_node/include/comp971_telemetry_protocol.h"
)
GATEWAY_HEADER = (
    REPO_ROOT / "firmware/archive/dwm3001cdk_legacy_proto/src/ble_telemetry_protocol.h"
)


def _extract_sizeof_asserts(text: str, macro_name: str) -> dict[str, int]:
    defines = {
        name: int(value)
        for name, value in re.findall(r"#define\s+(\w+)\s+(\d+)U?\b", text)
    }
    pattern = re.compile(
        rf"{macro_name}\s*\(\s*sizeof\s*\(\s*struct\s+(\w+)\s*\)\s*==\s*(\w+)\s*,"
    )
    resolved: dict[str, int] = {}
    for name, token in pattern.findall(text):
        stripped = token.rstrip("U")
        if stripped.isdigit():
            resolved[name] = int(stripped)
        elif token in defines:
            resolved[name] = defines[token]
    return resolved


def _wrap_frame(record_type: int, payload: bytes, version: int = 1) -> bytes:
    return decoder.MAGIC + struct.pack("<BBH", version, record_type, len(payload)) + payload


def test_wearable_and_gateway_header_sizes_agree() -> None:
    wearable_text = WEARABLE_HEADER.read_text(encoding="utf-8")
    gateway_text = GATEWAY_HEADER.read_text(encoding="utf-8")

    wearable_sizes = _extract_sizeof_asserts(wearable_text, "_Static_assert")
    gateway_sizes = _extract_sizeof_asserts(gateway_text, "BUILD_ASSERT")

    assert wearable_sizes["comp971_imu_sample_v1"] == 22
    assert gateway_sizes["ble_imu_sample_v1"] == 22
    assert wearable_sizes["comp971_uwb_range_v1"] == 16
    assert gateway_sizes["ble_uwb_range_v1"] == 16
    assert wearable_sizes["comp971_uwb_diagnostic_v1"] == 16
    assert gateway_sizes["ble_uwb_diagnostic_v1"] == 16
    assert wearable_sizes["comp971_node_status_v1"] == 52
    assert gateway_sizes["ble_node_status_v1"] == 52
    assert wearable_sizes["comp971_star_ranges_v1"] == 32
    assert gateway_sizes["ble_star_ranges_v1"] == 32
    assert wearable_sizes["comp971_stall_snapshot_v1"] == 56

    assert gateway_sizes["ble_imu_batch_v1"] == 206
    assert gateway_sizes["gateway_imu_record_v1"] == 38
    assert gateway_sizes["gateway_uwb_record_v1"] == 24
    assert gateway_sizes["gateway_uwb_diagnostic_record_v1"] == 24
    assert gateway_sizes["gateway_node_status_record_v1"] == 60
    assert gateway_sizes["gateway_star_ranges_record_v1"] == 40
    assert gateway_sizes["gateway_transport_status_v1"] == 32

    assert "BLE_REQUIRED_ATT_MTU == 209U" in gateway_text
    assert "#define COMP971_REQUIRED_ATT_MTU          209U" in wearable_text
    assert "COMP971_IMU_BATCH_MAX_WIRE_SIZE" in wearable_text
    assert "BLE_IMU_BATCH_HEADER_SIZE == 8U" in gateway_text


def test_decoder_constants_match_protocol_v1() -> None:
    assert decoder.MAGIC == b"\xc9\x71"
    assert decoder.IMU_TYPE == 0x01
    assert decoder.CLOCK_STATUS_TYPE == 0x02
    assert decoder.UWB_TYPE == 0x03
    assert decoder.NODE_STATUS_TYPE == 0x04
    assert decoder.UWB_DIAGNOSTIC_TYPE == 0x05
    assert decoder.STALL_SNAPSHOT_TYPE == 0x06
    assert decoder.STAR_RANGES_TYPE == 0x07
    assert decoder.GATEWAY_STATUS_TYPE == 0x80


def test_round_trip_decode_all_record_types() -> None:
    imu_payload = struct.pack(
        "<BBBBI IIhhhhhhh Q",
        1,
        decoder.IMU_TYPE,
        2,
        0,
        7,
        42,
        123456,
        10,
        -20,
        30,
        40,
        -50,
        60,
        300,
        987654321,
    )
    uwb_payload = struct.pack("<BBBB IiHH Q", 1, decoder.UWB_TYPE, 1, 0, 555, 102, 1, 0, 999999)
    diag_payload = struct.pack(
        "<BBBB BH B Ii Q", 1, decoder.UWB_DIAGNOSTIC_TYPE, 1, 0, 0xB0, 321, 0, 444, 1234, 888888
    )
    star_pairs = b"".join(
        struct.pack("<hBB", 100 + i, 0 if i != 2 else 33, 3 if i != 2 else 2) for i in range(5)
    )
    star_payload = struct.pack("<BBBB II", 1, decoder.STAR_RANGES_TYPE, 1, 0, 1000, 77) + star_pairs
    star_payload += struct.pack("<Q", 777777)
    node_status_payload = struct.pack(
        "<BBBB 12I Q", 1, decoder.NODE_STATUS_TYPE, 3, 1, *range(1, 13), 666666
    )
    gw_status_payload = struct.pack(
        "<BBBB 5I 2H2BH", 1, decoder.GATEWAY_STATUS_TYPE, 0xFF, 8, 10, 1, 2, 0, 4, 6, 1, 5, 1, 0
    )

    stream = (
        _wrap_frame(decoder.IMU_TYPE, imu_payload)
        + _wrap_frame(decoder.UWB_TYPE, uwb_payload)
        + _wrap_frame(decoder.UWB_DIAGNOSTIC_TYPE, diag_payload)
        + _wrap_frame(decoder.STAR_RANGES_TYPE, star_payload)
        + _wrap_frame(decoder.NODE_STATUS_TYPE, node_status_payload)
        + _wrap_frame(decoder.GATEWAY_STATUS_TYPE, gw_status_payload)
    )
    parsed_iter, skipped = decoder.frames(stream)
    parsed = list(parsed_iter)
    assert skipped == 0
    assert len(parsed) == 6

    imu = decoder.as_imu(parsed[0][1])
    assert imu["node_index"] == 2
    assert imu["sequence"] == 42
    assert imu["ax"] == 10
    assert imu["gateway_receive_timestamp_us"] == 987654321

    uwb = decoder.as_uwb(parsed[1][1])
    assert uwb["range_cm"] == 102
    assert uwb["quality_flags"] == 1

    diag = decoder.as_uwb_diagnostic(parsed[2][1])
    assert diag["stage"] == "dw3000_tx_count"
    assert diag["block_index_snapshot"] == 321
    assert diag["detail"] == 1234

    star = decoder.as_star_ranges(parsed[3][1])
    assert star["block_index"] == 77
    assert len(star["pairs"]) == 5
    assert star["pairs"][0]["valid"] is True
    assert star["pairs"][2]["valid"] is False
    assert star["pairs"][2]["status"] == 33

    node_status = decoder.as_node_status(parsed[4][1])
    assert node_status["node_index"] == 3
    assert node_status["uwb_result_timeout"] == 12

    gw_status = decoder.as_gateway_status(parsed[5][1])
    assert gw_status["connected_count"] == 5
    assert gw_status["gateway_sequence_gaps"] == 2


def test_frame_resync_and_truncation_handling() -> None:
    good_uwb = struct.pack("<BBBB IiHH Q", 1, decoder.UWB_TYPE, 1, 0, 10, 50, 1, 0, 20)
    raw = b"\x00\xff\xaa" + _wrap_frame(decoder.UWB_TYPE, good_uwb) + decoder.MAGIC + b"\x01\x03"
    parsed_iter, skipped = decoder.frames(raw)
    parsed = list(parsed_iter)
    assert len(parsed) == 1
    assert parsed[0][0] == decoder.UWB_TYPE
    assert skipped == 3 + 4


def test_rejects_invalid_payload_lengths() -> None:
    with pytest.raises(ValueError):
        decoder.as_imu(b"\x01\x01" + b"\x00" * 10)
    with pytest.raises(ValueError):
        decoder.as_star_ranges(b"\x01\x07" + b"\x00" * 10)
    with pytest.raises(ValueError):
        decoder.as_gateway_status(b"\x01\x80" + b"\x00" * 5)
