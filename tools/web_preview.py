#!/usr/bin/env python3
"""Serves web/index.html with a fake bridge API, to work on the web
interface without hardware:

    python3 tools/web_preview.py --port 8080    then open http://localhost:8080
    python3 tools/web_preview.py --group        plus a second station on the
                                                same mixer (port + 1, bank 2)

Tally cuts every 2 s; four receivers report status. Receiver 4 goes
offline after 6 s and a spare without a number shows up after 8 s, to try
swapping a tally during a show. Receiver 2 is an AA-pack receiver whose
pack is pulled from 12 to 20 s of every 40 s. POST /api/config prints the received
command lines and accepts them; /api/command handles renumber and replace.
"""

import argparse
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
START = time.monotonic()
SLOTS = 16  # cameras per station


class Station:
    def __init__(self, name: str, bank: int, channel: int, receivers: list):
        first = (bank - 1) * SLOTS
        self.bank = bank
        self.bank_auto = True
        self.config = {
            "source": {"type": "atem", "host": "192.168.10.240", "port": 9910, "hasPassword": False},
            "network": 48213 + bank, "name": name, "channel": channel, "bank": 0,
            "slots": [{"slot": i, "kind": "input", "input": first + i, "bus": "main", "index": 1}
                      for i in range(1, SLOTS + 1)],
        }
        self.receivers = receivers
        self.pairing_until = 0.0
        self.group = []  # other stations: (address, Station)

    def receiver_command(self, line: str) -> str:
        """Mimics the bridge's receiver commands; returns an error or ''."""
        w = line.split()
        t = time.monotonic() - START
        online = [r for r in self.receivers if t >= r["appears"] and (r["gone"] is None or t < r["gone"])]
        by_mac = {r["mac"]: r for r in self.receivers if t >= r["appears"]}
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
            self.pairing_until = t + 60
            return ""
        if w == ["pair", "stop"]:
            self.pairing_until = 0.0
            return ""
        if w[:1] == ["unpair"] and len(w) == 2:
            if w[1].upper() not in by_mac:
                return "unknown receiver " + w[1]
            self.receivers.remove(by_mac[w[1].upper()])
            return ""
        if w[:1] in (["identify"], ["brightness"]):
            return ""
        return "unknown command"

    def apply_config(self, body: str) -> None:
        c = self.config
        for line in body.splitlines():
            w = line.split()
            if w[:1] == ["name"] and len(w) > 1:
                c["name"] = line.split(None, 1)[1][:12]
            if w[:1] == ["source"]:
                c["source"]["type"] = w[1]
                if len(w) > 2:
                    c["source"]["host"] = w[2]
            if w[:1] == ["bank"] and len(w) == 2:
                c["bank"] = 0 if w[1] == "auto" else int(w[1])
                self.bank_auto = c["bank"] == 0
                if c["bank"]:
                    self.bank = c["bank"]
            if w[:1] == ["assign"] and len(w) >= 4 and w[2] == "input":
                slot = c["slots"][int(w[1]) - 1]
                slot.update({"kind": "input", "input": int(w[3]), "bus": "main", "index": 1})
                if len(w) == 6:
                    slot.update({"bus": w[4], "index": int(w[5])})

    def status(self) -> dict:
        t = time.monotonic() - START
        # Program/preview walk over cameras 1..6 of all stations together.
        program = int(t / 2) % 6 + 1
        preview = program % 6 + 1
        first = (self.bank - 1) * SLOTS
        tally = ["off"] * SLOTS
        for cam, state in ((program, "program"), (preview, "preview")):
            for s in self.config["slots"]:
                if s["kind"] == "input" and s["input"] == cam:
                    tally[s["slot"] - 1] = state
        receivers = []
        for r in self.receivers:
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
                              "brightness": 96, "firmware": "0.11",
                              "seenAgo": int(t % 2) if online else int(t - r["gone"])})
        for r in receivers:
            r["duplicate"] = r["id"] != 0 and r["online"] and sum(
                1 for o in receivers if o["online"] and o["id"] == r["id"]) > 1
        c = self.config
        return {"firmware": "0.11", "ethernet": "192.168.10.%d" % (19 + self.bank), "uptime": int(t),
                "source": {"type": c["source"]["type"], "connected": True,
                           "status": "ATEM: connected to ATEM Mini Pro at 192.168.10.240"},
                "radio": {"ok": True, "channel": c["channel"], "network": c["network"],
                          "name": c["name"], "pairing": max(0, int(self.pairing_until - t))},
                "bank": {"bank": self.bank, "auto": self.bank_auto, "first": first + 1,
                         "conflict": any(o.bank == self.bank for _, o in self.group)},
                "group": [{"ip": addr, "name": o.config["name"], "bank": o.bank,
                           "channel": o.config["channel"]} for addr, o in self.group],
                "tally": tally, "receivers": receivers}


def receivers_main() -> list:
    rx = [{"mac": f"24:6F:28:AA:00:0{i + 1}", "id": i + 1, "profile": p, "appears": 0, "gone": None}
          for i, p in enumerate([(92, -48, -51), (64, -63, -60), (15, -88, -84), (100, -55, -57)])]
    rx[3]["gone"] = 6
    rx[1]["pack"] = (12, 20)  # AA-pack receiver, pack pulled 12-20 s of every 40 s
    rx.append({"mac": "24:6F:28:AA:00:05", "id": 0, "profile": (98, -52, -50), "appears": 8, "gone": None})
    return rx


def make_handler(station: Station):
    class Handler(BaseHTTPRequestHandler):
        def send(self, code: int, body: bytes, ctype: str) -> None:
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self) -> None:
            if self.path == "/":
                self.send(200, (ROOT / "web" / "index.html").read_bytes(), "text/html; charset=utf-8")
            elif self.path == "/api/status":
                self.send(200, json.dumps(station.status()).encode(), "application/json")
            elif self.path == "/api/config":
                self.send(200, json.dumps(station.config).encode(), "application/json")
            else:
                self.send(404, b"not found", "text/plain")

        def do_POST(self) -> None:
            body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
            print(f"POST {station.config['name']} {self.path}:\n{body}\n", flush=True)
            if self.path == "/api/config":
                station.apply_config(body)
                self.send(200, b'{"errors":[]}', "application/json")
            else:
                error = station.receiver_command(body)
                reply = {"ok": True} if not error else {"ok": False, "error": error}
                self.send(200 if not error else 400, json.dumps(reply).encode(), "application/json")

        def log_message(self, *args) -> None:
            pass

    return Handler


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--group", action="store_true", help="second station on the same mixer")
    args = ap.parse_args()
    main = Station("Regie", 1, 6, receivers_main())
    main.config["slots"][4].update({"input": 5, "bus": "me", "index": 2})
    main.config["slots"][5].update({"input": 3, "bus": "aux", "index": 1})
    for s in main.config["slots"][8:]:
        s.clear()
        s.update({"slot": main.config["slots"].index(s) + 1, "kind": "none"})
    if args.group:
        second = Station("Regie 2", 2, 1, [
            {"mac": "24:6F:28:BB:00:01", "id": 1, "profile": (81, -58, -55), "appears": 0, "gone": None},
            {"mac": "24:6F:28:BB:00:02", "id": 2, "profile": (77, -61, -63), "appears": 0, "gone": None}])
        # Cameras 1..6 of the mixer live on both stations in this demo: 17/18 follow 5/6.
        second.config["slots"][0]["input"] = 5
        second.config["slots"][1]["input"] = 6
        addr2 = f"127.0.0.1:{args.port + 1}"
        main.group = [(addr2, second)]
        second.group = [(f"127.0.0.1:{args.port}", main)]
        srv2 = ThreadingHTTPServer(("127.0.0.1", args.port + 1), make_handler(second))
        threading.Thread(target=srv2.serve_forever, daemon=True).start()
        print(f"second station on http://localhost:{args.port + 1}", flush=True)
    print(f"web preview on http://localhost:{args.port}", flush=True)
    ThreadingHTTPServer(("127.0.0.1", args.port), make_handler(main)).serve_forever()
