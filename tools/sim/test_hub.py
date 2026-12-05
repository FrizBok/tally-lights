"""End-to-end test of the PC hub: ATEM simulator -> tally_hub -> fake Wi-Fi
receiver over UDP. Build first (cmake -B build && cmake --build build).

TALLY_HUB overrides the path of the tally_hub binary.
"""

import hashlib
import hmac
import json
import os
import socket
import struct
import subprocess
import time
import urllib.request
from pathlib import Path

from test_integration import ROOT, free_port, start_sim, stop  # noqa: F401 (fixture)

TALLY_HUB = os.environ.get("TALLY_HUB", str(ROOT / "build" / "tally_hub"))
HUB_PORT = 7468
NETWORK = 4711
KEY = bytes(range(1, 17))
MAC = bytes([0x24, 0x6F, 0x28, 0xAA, 0x00, 0x05])


def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xFFFF
    return crc


def frame(ftype: int, seq: int, payload: bytes) -> bytes:
    head = b"TL" + bytes([3, ftype]) + struct.pack("<HHB", NETWORK, seq, len(payload)) + payload
    tag = hmac.new(KEY, head, hashlib.sha256).digest()[:4]
    body = head + tag
    return body + struct.pack("<H", crc16(body))


def status(slot: int, seq: int, echo: int | None = None, age: int = 0) -> bytes:
    flags = 0x20 | (0x40 if echo is not None else 0)  # Wi-Fi, echo valid
    payload = struct.pack("<BHBbBHB", slot, 3900, 65, -55, flags, 0x000C, 96)
    payload += MAC + struct.pack("<HH", echo or 0, age)
    return frame(2, seq, payload)


def decode_tally(data: bytes):
    assert data[:2] == b"TL" and data[3] == 1
    n = data[8]
    body, tag = data[: 9 + n], data[9 + n : 13 + n]
    assert hmac.new(KEY, body, hashlib.sha256).digest()[:4] == tag
    p = data[9 : 9 + n]
    states = [(p[2 + i // 4] >> ((i % 4) * 2)) & 3 for i in range(16)]
    stamp = struct.unpack("<H", p[6:8])[0] if n >= 8 else None
    return p[0] & 1, states, stamp


def test_hub_sends_tally_to_wifi_receiver(stop, tmp_path):
    atem_port = free_port(socket.SOCK_DGRAM)
    stop(start_sim("atem_sim.py", "--port", str(atem_port), "--interval", "0.3"))
    web = free_port()
    conf = tmp_path / "hub.conf"
    conf.write_text(
        f"source atem 127.0.0.1 {atem_port}\nnetwork {NETWORK}\nkey {KEY.hex()}\n"
        "hub-bind 127.0.0.1\nhub-broadcast 127.0.0.1\n")
    hub = subprocess.Popen([TALLY_HUB, "--config", str(conf), "--web-port", str(web), "--no-tray"],
                           stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    stop(hub)
    time.sleep(0.5)

    tally = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    tally.bind(("127.0.0.1", 0))
    tally.settimeout(0.5)
    tally.sendto(status(2, 1), ("127.0.0.1", HUB_PORT))

    frames = []
    end = time.time() + 3.0
    last_stamp = None
    while time.time() < end:
        try:
            data, _ = tally.recvfrom(256)
        except socket.timeout:
            continue
        connected, states, stamp = decode_tally(data)
        frames.append((time.time(), connected, states))
        last_stamp = stamp
    assert len(frames) >= 25, len(frames)  # 10/s plus bursts
    live = [s for _, c, s in frames if c]
    assert live, "mixer never connected"
    programs = []
    for s in live:
        on = [i + 1 for i, v in enumerate(s) if v == 2]
        assert len(on) == 1, s
        if not programs or programs[-1] != on[0]:
            programs.append(on[0])
    assert len(programs) >= 4, programs
    for a, b in zip(programs, programs[1:]):
        assert b == a % 4 + 1, programs
    assert last_stamp is not None

    # Echo the stamp: the hub shows the receiver with a round trip time.
    tally.sendto(status(2, 2, echo=last_stamp, age=0), ("127.0.0.1", HUB_PORT))
    time.sleep(0.2)
    st = json.load(urllib.request.urlopen(f"http://127.0.0.1:{web}/api/status"))
    assert st["kind"] == "hub"
    rx = st["receivers"]
    assert len(rx) == 1 and rx[0]["mac"] == "24:6F:28:AA:00:05" and rx[0]["link"] == "wifi"
    assert 0 <= rx[0]["latencyMs"] < 1000

    # The setup page and its data are there (localhost only).
    setup = json.load(urllib.request.urlopen(f"http://127.0.0.1:{web}/api/setup"))
    assert setup["network"] == NETWORK and setup["key"] == KEY.hex()
    assert urllib.request.urlopen(f"http://127.0.0.1:{web}/setup").status == 200
