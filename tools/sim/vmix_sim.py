#!/usr/bin/env python3
"""Fake vMix TCP API (port 8099) for testing the bridge without vMix.

    python3 tools/sim/vmix_sim.py --port 8099 --interval 2

Cuts through the inputs every --interval seconds and pushes "TALLY OK"
lines to subscribed clients, like vMix does.
"""

import argparse
import asyncio

from scenario import Cutter


class VmixSim:
    def __init__(self, cutter: Cutter):
        self.cutter = cutter
        self.subscribers: set[asyncio.StreamWriter] = set()

    def tally_line(self) -> bytes:
        digits = "".join(str(self.cutter.tally(i)) for i in range(1, self.cutter.cameras + 1))
        return f"TALLY OK {digits}\r\n".encode()

    async def handle(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        writer.write(b"VERSION OK 27.0.0.49\r\n")
        try:
            while line := await reader.readline():
                cmd = line.decode(errors="replace").strip().upper()
                if cmd == "SUBSCRIBE TALLY":
                    self.subscribers.add(writer)
                    writer.write(b"SUBSCRIBE OK TALLY\r\n")
                elif cmd == "TALLY":
                    writer.write(self.tally_line())
                await writer.drain()
        finally:
            self.subscribers.discard(writer)
            writer.close()

    async def run_cuts(self, interval: float) -> None:
        while True:
            await asyncio.sleep(interval)
            self.cutter.cut()
            print(f"cut: program {self.cutter.program}, preview {self.cutter.preview}", flush=True)
            for w in list(self.subscribers):
                w.write(self.tally_line())


async def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--port", type=int, default=8099)
    ap.add_argument("--cameras", type=int, default=4)
    ap.add_argument("--interval", type=float, default=2.0)
    args = ap.parse_args()
    sim = VmixSim(Cutter(cameras=args.cameras))
    server = await asyncio.start_server(sim.handle, "0.0.0.0", args.port)
    print(f"vMix simulator listening on {args.port}", flush=True)
    async with server:
        await asyncio.gather(server.serve_forever(), sim.run_cuts(args.interval))


if __name__ == "__main__":
    asyncio.run(main())
