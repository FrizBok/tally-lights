#!/usr/bin/env python3
"""Serves web/index.html with a fake bridge API, to work on the web
interface without hardware:

    python3 tools/web_preview.py --port 8080    then open http://localhost:8080

Tally cuts every 2 s; four receivers report status. Receiver 4 goes
offline after 6 s and a spare without a number shows up after 8 s, to try
swapping a tally during a show. Receiver 2 is an AA-pack receiver whose
pack is pulled from 12 to 20 s of every 40 s. POST /api/config prints the received
command lines and accepts them; /api/command handles renumber and replace.
"""

import argparse
import json
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
START = time.monotonic()

CONFIG = {
    "source": {"type": "atem", "host": "192.168.10.240", "port": 9910, "hasPassword": False},
    "network": 48213,
    "name": "Regie",
    "channel": 6,
    "slots": [{"slot": i, "kind": "input", "input": i, "bus": "main", "index": 1} for i in range(1, 41)],
}
CONFIG["slots"][4] = {"slot": 5, "kind": "input", "input": 5, "bus": "me", "index": 2}
CONFIG["slots"][5] = {"slot": 6, "kind": "input", "input": 3, "bus": "aux", "index": 1}
for s in CONFIG["slots"][8:]:
    s.clear()
    s.update({"slot": CONFIG["slots"].index(s) + 1, "kind": "none"})


RECEIVERS = [
    {"mac": f"24:6F:28:AA:00:0{i + 1}", "id": i + 1, "profile": p, "appears": 0, "gone": None}
    for i, p in enumerate([(92, -48, -51), (64, -63, -60), (15, -88, -84), (100, -55, -57)])
]
RECEIVERS[3]["gone"] = 6
PAIRING = {"until": 0.0}
RECEIVERS[1]["pack"] = (12, 20)  # AA-pack receiver, pack pulled 12-20 s of every 40 s
RECEIVERS.append({"mac": "24:6F:28:AA:00:05", "id": 0, "profile": (98, -52, -50), "appears": 8, "gone": None})


def receiver_command(line: str) -> str:
    """Mimics the bridge's receiver commands; returns an error or ''."""
    w = line.split()
    t = time.monotonic() - START
    online = [r for r in RECEIVERS if t >= r["appears"] and (r["gone"] is None or t < r["gone"])]
    by_mac = {r["mac"]: r for r in RECEIVERS if t >= r["appears"]}
    if w[:1] == ["renumber"] and len(w) == 3:
        targets = [by_mac[w[1].upper()]] if w[1].upper() in by_mac else \
            [r for r in online if str(r["id"]) == w[1]]
        if not targets:
            return "no such receiver"
        for r in targets:
            r["id"] = int(w[2])
        return ""
    if w[:1] == ["replace"] and len(w) == 3:
        if w[2].upper() not in by_mac:
            return "unknown receiver " + w[2]
        for r in online:
            if r["id"] == int(w[1]):
                r["id"] = 0
        by_mac[w[2].upper()]["id"] = int(w[1])
        return ""
    if w == ["pair"]:
        PAIRING["until"] = t + 60
        return ""
    if w == ["pair", "stop"]:
        PAIRING["until"] = 0.0
        return ""
    if w[:1] == ["unpair"] and len(w) == 2:
        if w[1].upper() not in by_mac:
            return "unknown receiver " + w[1]
        RECEIVERS.remove(by_mac[w[1].upper()])
        return ""
    if w[:1] in (["identify"], ["brightness"]):
        return ""
    return "unknown command"


def status() -> dict:
    t = time.monotonic() - START
    program = int(t / 2) % 4 + 1
    preview = program % 4 + 1
    tally = ["off"] * 40
    tally[program - 1] = "program"
    tally[preview - 1] = "preview"
    receivers = []
    for r in RECEIVERS:
        online = t >= r["appears"] and (r["gone"] is None or t < r["gone"])
        if t < r["appears"]:
            continue
        batt, rx, tx = r["profile"]
        pack = r.get("pack")
        on_buffer = bool(pack) and pack[0] <= t % 40 < pack[1]
        receivers.append({"mac": r["mac"], "id": r["id"], "online": online,
                          "power": "pack" if pack else "battery", "onBuffer": on_buffer,
                          "duplicate": False, "batteryMv": 3600 + batt * 6, "batteryPercent": batt,
                          "usb": batt == 100, "rssiRx": rx, "rssiTx": tx, "linkIssues": rx < -85,
                          "brightness": 96, "firmware": "0.8",
                          "seenAgo": int(t % 2) if online else int(t - r["gone"])})
    for r in receivers:
        r["duplicate"] = r["id"] != 0 and r["online"] and sum(
            1 for o in receivers if o["online"] and o["id"] == r["id"]) > 1
    return {"firmware": "0.8", "ethernet": "192.168.10.20", "uptime": int(t),
            "source": {"type": CONFIG["source"]["type"], "connected": True,
                       "status": "ATEM: connected to ATEM Mini Pro at 192.168.10.240"},
            "radio": {"ok": True, "channel": CONFIG["channel"], "network": CONFIG["network"],
                      "name": CONFIG["name"], "pairing": max(0, int(PAIRING["until"] - t))},
            "tally": tally, "receivers": receivers}


class Handler(BaseHTTPRequestHandler):
    def send(self, code: int, body: bytes, ctype: str) -> None:
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self) -> None:
        if self.path == "/":
            self.send(200, (ROOT / "web" / "index.html").read_bytes(), "text/html; charset=utf-8")
        elif self.path == "/api/status":
            self.send(200, json.dumps(status()).encode(), "application/json")
        elif self.path == "/api/config":
            self.send(200, json.dumps(CONFIG).encode(), "application/json")
        else:
            self.send(404, b"not found", "text/plain")

    def do_POST(self) -> None:
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        print(f"POST {self.path}:\n{body}\n", flush=True)
        if self.path == "/api/config":
            for line in body.splitlines():
                w = line.split()
                if w[:1] == ["name"] and len(w) > 1:
                    CONFIG["name"] = line.split(None, 1)[1][:12]
                if w[:1] == ["source"]:
                    CONFIG["source"]["type"] = w[1]
                    if len(w) > 2:
                        CONFIG["source"]["host"] = w[2]
            self.send(200, b'{"errors":[]}', "application/json")
        else:
            error = receiver_command(body)
            reply = {"ok": True} if not error else {"ok": False, "error": error}
            self.send(200 if not error else 400, json.dumps(reply).encode(), "application/json")

    def log_message(self, *args) -> None:
        pass


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8080)
    args = ap.parse_args()
    print(f"web preview on http://localhost:{args.port}", flush=True)
    ThreadingHTTPServer(("127.0.0.1", args.port), Handler).serve_forever()
