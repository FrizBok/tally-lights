"""End-to-end tests: simulators against the PC build of the bridge sessions.

Build first (cmake -B build && cmake --build build), then:

    pip install pytest websockets
    pytest tools/sim

HOST_BRIDGE overrides the path of the host_bridge binary.
"""

import json
import os
import socket
import subprocess
import sys
import time
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
SIM_DIR = Path(__file__).resolve().parent
HOST_BRIDGE = os.environ.get("HOST_BRIDGE", str(ROOT / "build" / "host_bridge"))


def free_port(kind=socket.SOCK_STREAM) -> int:
    with socket.socket(socket.AF_INET, kind) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def start_sim(script: str, *args: str) -> subprocess.Popen:
    proc = subprocess.Popen([sys.executable, str(SIM_DIR / script), *args],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    line = proc.stdout.readline()  # "... listening on <port>"
    assert "listening" in line, line
    return proc


def collect(args: list[str], seconds: float) -> list[dict]:
    """Runs host_bridge for `seconds` and returns the parsed state lines."""
    proc = subprocess.Popen([HOST_BRIDGE, *args], stdout=subprocess.PIPE, text=True)
    time.sleep(seconds)
    proc.terminate()
    out, _ = proc.communicate(timeout=5)
    return [json.loads(line) for line in out.splitlines() if line.strip()]


@pytest.fixture
def stop():
    procs = []
    yield procs.append
    for p in procs:
        p.terminate()
        p.wait(timeout=5)


def assert_walks_through_cameras(programs: list[int], cameras: int = 4) -> None:
    """Each cut moves program to the next camera; no skipped or wrong state."""
    assert len(programs) >= 4, programs
    for a, b in zip(programs, programs[1:]):
        assert b == a % cameras + 1, programs


def test_vmix(stop):
    port = free_port()
    stop(start_sim("vmix_sim.py", "--port", str(port), "--interval", "0.2"))
    states = [s for s in collect(["vmix", "127.0.0.1", str(port)], 1.6) if s["connected"]]
    programs = [s["program"][0] for s in states]
    assert_walks_through_cameras(programs)
    for s in states:
        assert s["preview"] == [s["program"][0] % 4 + 1]


@pytest.mark.parametrize("drop", ["0", "0.25"])
def test_atem(stop, drop):
    port = free_port(socket.SOCK_DGRAM)
    stop(start_sim("atem_sim.py", "--port", str(port), "--interval", "0.3", "--drop", drop))
    states = [s for s in collect(["atem", "127.0.0.1", str(port)], 3.0) if s["connected"]]
    assert states, "never connected"
    # Every reported state must be consistent, even with packet loss.
    for s in states:
        me1_program, me1_preview = s["me"][0]
        assert s["program"] == [me1_program]
        assert s["preview"] == [me1_preview]
        assert s["aux"][0] == s["me"][1][0]  # Aux 1 follows M/E 2 program
    programs = []
    for s in states:
        if not programs or programs[-1] != s["program"][0]:
            programs.append(s["program"][0])
    assert_walks_through_cameras(programs)


def test_obs_with_password(stop):
    port = free_port()
    stop(start_sim("obs_sim.py", "--port", str(port), "--interval", "0.2", "--password", "geheim"))
    states = [s for s in collect(["obs", "127.0.0.1", str(port), "geheim"], 1.6) if s["connected"]]
    assert states, "never connected"
    assert states[0]["obsPreview"] != "", "preview must be known when connected"
    programs = []
    for s in states:
        n = int(s["obsProgram"].split()[1])
        if not programs or programs[-1] != n:
            programs.append(n)
    assert_walks_through_cameras(programs)


def test_obs_wrong_password_never_connects(stop):
    port = free_port()
    stop(start_sim("obs_sim.py", "--port", str(port), "--interval", "0.2", "--password", "geheim"))
    states = collect(["obs", "127.0.0.1", str(port), "falsch"], 1.0)
    assert not any(s["connected"] for s in states)
