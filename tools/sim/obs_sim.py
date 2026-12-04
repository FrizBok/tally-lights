#!/usr/bin/env python3
"""Fake obs-websocket v5 server (port 4455) for testing the bridge without OBS.

    python3 tools/sim/obs_sim.py --password secret --interval 2

Needs the "websockets" package (pip install websockets). Scenes are called
"Cam 1" .. "Cam N", studio mode is on, and the program scene changes every
--interval seconds.
"""

import argparse
import asyncio
import base64
import hashlib
import json
import secrets

import websockets

from scenario import Cutter


def auth_secret(password: str, salt: str) -> str:
    return base64.b64encode(hashlib.sha256((password + salt).encode()).digest()).decode()


def auth_response(password: str, salt: str, challenge: str) -> str:
    secret = auth_secret(password, salt)
    return base64.b64encode(hashlib.sha256((secret + challenge).encode()).digest()).decode()


class ObsSim:
    def __init__(self, cutter: Cutter, password: str | None):
        self.cutter = cutter
        self.password = password
        self.clients: set = set()

    def scene(self, n: int) -> str:
        return f"Cam {n}"

    async def handle(self, ws) -> None:
        salt = base64.b64encode(secrets.token_bytes(32)).decode()
        challenge = base64.b64encode(secrets.token_bytes(32)).decode()
        hello = {"op": 0, "d": {"obsStudioVersion": "31.0.0", "obsWebSocketVersion": "5.5.4",
                                "rpcVersion": 1}}
        if self.password:
            hello["d"]["authentication"] = {"challenge": challenge, "salt": salt}
        await ws.send(json.dumps(hello))

        identify = json.loads(await ws.recv())
        if identify.get("op") != 1:
            await ws.close(4007, "not identified")
            return
        if self.password and identify["d"].get("authentication") != auth_response(
                self.password, salt, challenge):
            await ws.close(4009, "Authentication failed.")
            return
        await ws.send(json.dumps({"op": 2, "d": {"negotiatedRpcVersion": 1}}))
        self.clients.add(ws)
        try:
            async for raw in ws:
                msg = json.loads(raw)
                if msg.get("op") == 6:
                    await ws.send(json.dumps(self.respond(msg["d"])))
        finally:
            self.clients.discard(ws)

    def respond(self, req: dict) -> dict:
        rtype = req["requestType"]
        data = None
        if rtype == "GetStudioModeEnabled":
            data = {"studioModeEnabled": True}
        elif rtype == "GetCurrentProgramScene":
            name = self.scene(self.cutter.program)
            data = {"sceneName": name, "currentProgramSceneName": name}
        elif rtype == "GetCurrentPreviewScene":
            name = self.scene(self.cutter.preview)
            data = {"sceneName": name, "currentPreviewSceneName": name}
        status = {"result": data is not None, "code": 100 if data is not None else 204}
        d = {"requestType": rtype, "requestId": req["requestId"], "requestStatus": status}
        if data is not None:
            d["responseData"] = data
        return {"op": 7, "d": d}

    async def run_cuts(self, interval: float) -> None:
        while True:
            await asyncio.sleep(interval)
            self.cutter.cut()
            print(f"cut: program {self.cutter.program}, preview {self.cutter.preview}", flush=True)
            for event, n in (("CurrentProgramSceneChanged", self.cutter.program),
                             ("CurrentPreviewSceneChanged", self.cutter.preview)):
                msg = json.dumps({"op": 5, "d": {"eventType": event, "eventIntent": 4,
                                                 "eventData": {"sceneName": self.scene(n)}}})
                for ws in list(self.clients):
                    await ws.send(msg)


async def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--port", type=int, default=4455)
    ap.add_argument("--cameras", type=int, default=4)
    ap.add_argument("--interval", type=float, default=2.0)
    ap.add_argument("--password", default=None)
    args = ap.parse_args()
    sim = ObsSim(Cutter(cameras=args.cameras), args.password)
    async with websockets.serve(sim.handle, "0.0.0.0", args.port,
                                subprotocols=["obswebsocket.json"]):
        print(f"OBS simulator listening on {args.port}", flush=True)
        await sim.run_cuts(args.interval)


if __name__ == "__main__":
    asyncio.run(main())
