#!/usr/bin/env python3
"""Serves web/index.html with a fake bridge API, to work on the web
interface without hardware:

    python3 tools/web_preview.py --port 8080    then open http://localhost:8080

Tally cuts every 2 s; four receivers report status. POST /api/config prints
the received command lines and accepts them.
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
    "network": 1,
    "channel": 6,
    "slots": [{"slot": i, "kind": "input", "input": i, "bus": "main", "index": 1} for i in range(1, 41)],
}
CONFIG["slots"][4] = {"slot": 5, "kind": "input", "input": 5, "bus": "me", "index": 2}
CONFIG["slots"][5] = {"slot": 6, "kind": "input", "input": 3, "bus": "aux", "index": 1}
for s in CONFIG["slots"][8:]:
    s.clear()
    s.update({"slot": CONFIG["slots"].index(s) + 1, "kind": "none"})


def status() -> dict:
    t = time.monotonic() - START
    program = int(t / 2) % 4 + 1
    preview = program % 4 + 1
    tally = ["off"] * 40
    tally[program - 1] = "program"
    tally[preview - 1] = "preview"
    receivers = []
    for i, (batt, rx, tx) in enumerate([(92, -48, -51), (64, -63, -60), (15, -88, -84), (100, -55, -57)]):
        receivers.append({"mac": f"24:6F:28:AA:00:0{i + 1}", "id": i + 1, "online": i != 3 or t < 6,
                          "duplicate": False, "batteryMv": 3600 + batt * 6, "batteryPercent": batt,
                          "usb": i == 3, "rssiRx": rx, "rssiTx": tx, "linkIssues": i == 2,
                          "brightness": 96, "firmware": "0.4", "seenAgo": int(t % 2) if i != 3 or t < 6 else int(t)})
    return {"firmware": "0.4", "ethernet": "192.168.10.20", "uptime": int(t),
            "source": {"type": CONFIG["source"]["type"], "connected": True,
                       "status": "ATEM: connected to ATEM Mini Pro at 192.168.10.240"},
            "radio": {"ok": True, "channel": CONFIG["channel"], "network": CONFIG["network"]},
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
                if w[:1] == ["source"]:
                    CONFIG["source"]["type"] = w[1]
                    if len(w) > 2:
                        CONFIG["source"]["host"] = w[2]
            self.send(200, b'{"errors":[]}', "application/json")
        else:
            self.send(200, b'{"ok":true}', "application/json")

    def log_message(self, *args) -> None:
        pass


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8080)
    args = ap.parse_args()
    print(f"web preview on http://localhost:{args.port}", flush=True)
    ThreadingHTTPServer(("127.0.0.1", args.port), Handler).serve_forever()
