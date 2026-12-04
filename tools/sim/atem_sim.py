#!/usr/bin/env python3
"""Fake Blackmagic ATEM switcher (UDP port 9910) for testing the bridge.

    python3 tools/sim/atem_sim.py --interval 2 --drop 0.1

Implements the ATEM handshake, acknowledgements, retransmits and keepalive
pings, sends an initial state dump (product name, input names, program and
preview of two M/Es, two aux buses, tally) and then cuts M/E 1 through the
cameras. Aux 1 follows the program of M/E 2, which cuts in the opposite
direction. --drop randomly drops outgoing packets to exercise retransmits.

This is a model of the protocol, not a byte-exact copy of a real switcher:
everything verified here still needs the checks in docs/hardware-checklist.md.
"""

import argparse
import asyncio
import random
import struct
import time

from scenario import Cutter

ACK_REQUEST = 0x01
NEW_SESSION_ID = 0x02
IS_RETRANSMIT = 0x04
RETRANSMIT_REQUEST = 0x08
ACK_REPLY = 0x10
MAX_PACKET_ID = 1 << 15


def header(flags: int, length: int, session: int, ack_id: int = 0, packet_id: int = 0) -> bytes:
    return struct.pack(">HHHHHH", (flags << 11) | length, session, ack_id, 0, 0, packet_id)


def command(name: str, data: bytes) -> bytes:
    return struct.pack(">HH", 8 + len(data), 0) + name.encode() + data


class Client:
    def __init__(self, addr, session: int):
        self.addr = addr
        self.session = session
        self.next_id = 1
        self.unacked: dict[int, tuple[bytes, float]] = {}
        self.established = False


class AtemSim(asyncio.DatagramProtocol):
    def __init__(self, cutter: Cutter, drop: float):
        self.me1 = cutter
        self.me2 = Cutter(cameras=cutter.cameras, program=cutter.cameras)
        self.drop = drop
        self.clients: dict = {}
        self.transport = None
        self.next_session = 1

    # -- state as commands ------------------------------------------------
    def state_commands(self) -> list[bytes]:
        cams = self.me1.cameras
        cmds = []
        for me, c in enumerate((self.me1, self.me2)):
            cmds.append(command("PrgI", struct.pack(">BxH", me, c.program)))
            cmds.append(command("PrvI", struct.pack(">BxHBxxx", me, c.preview, 0)))
        cmds.append(command("AuxS", struct.pack(">BxH", 0, self.me2.program)))
        cmds.append(command("AuxS", struct.pack(">BxH", 1, 3010)))  # media player
        tally = [self.me1.tally(i) for i in range(1, cams + 1)]
        cmds.append(command("TlIn", struct.pack(">H", cams) + bytes(tally)))
        by_source = b"".join(struct.pack(">HB", i, self.me1.tally(i)) for i in range(1, cams + 1))
        by_source += struct.pack(">HB", 3010, 0)
        cmds.append(command("TlSr", struct.pack(">H", cams + 1) + by_source))
        return cmds

    def init_dump(self) -> list[bytes]:
        cmds = [command("_ver", struct.pack(">HH", 2, 30)),
                command("_pin", b"ATEM Simulator".ljust(44, b"\0"))]
        for i in range(1, self.me1.cameras + 1):
            long_name = f"Camera {i}".encode().ljust(20, b"\0")
            cmds.append(command("InPr", struct.pack(">H", i) + long_name + f"CAM{i}".encode()
                                + bytes(10)))
        return cmds + self.state_commands() + [command("InCm", b"\x01\0\0\0")]

    # -- transport --------------------------------------------------------
    def connection_made(self, transport) -> None:
        self.transport = transport

    def raw_send(self, data: bytes, addr) -> None:
        if random.random() >= self.drop:
            self.transport.sendto(data, addr)

    def send_reliable(self, client: Client, payload: bytes) -> None:
        pid = client.next_id
        client.next_id = (client.next_id + 1) % MAX_PACKET_ID
        pkt = header(ACK_REQUEST, 12 + len(payload), client.session, packet_id=pid) + payload
        client.unacked[pid] = (pkt, time.monotonic())
        self.raw_send(pkt, client.addr)

    def send_commands(self, client: Client, cmds: list[bytes]) -> None:
        # Pack commands into packets of at most ~1400 bytes like the ATEM.
        buf = b""
        for c in cmds:
            if len(buf) + len(c) > 1400:
                self.send_reliable(client, buf)
                buf = b""
            buf += c
        if buf:
            self.send_reliable(client, buf)

    def datagram_received(self, data: bytes, addr) -> None:
        if len(data) < 12:
            return
        word, session, ack_id = struct.unpack(">HHH", data[:6])
        flags, length = word >> 11, word & 0x7FF
        if length != len(data):
            return
        if flags & NEW_SESSION_ID:
            client = Client(addr, 0x8000 | self.next_session)
            self.next_session += 1
            self.clients[addr] = client
            # Handshake answer uses the client's temporary session id.
            self.raw_send(header(NEW_SESSION_ID, 20, session) + bytes([2, 0, 0, 0, 0, 0, 0, 0]), addr)
            return
        client = self.clients.get(addr)
        if client is None:
            return
        if flags & ACK_REPLY:
            if not client.established:
                client.established = True
                print(f"client {addr[0]}:{addr[1]} connected", flush=True)
                self.send_commands(client, self.init_dump())
                return
            for pid in list(client.unacked):
                # Ack covers everything up to ack_id (with wrap-around).
                if (ack_id - pid) % MAX_PACKET_ID < MAX_PACKET_ID // 2:
                    del client.unacked[pid]

    # -- periodic work ----------------------------------------------------
    async def housekeeping(self) -> None:
        last_ping = time.monotonic()
        while True:
            await asyncio.sleep(0.02)
            now = time.monotonic()
            for addr, client in list(self.clients.items()):
                for pid, (pkt, sent) in list(client.unacked.items()):
                    if now - sent > 0.1:
                        retx = bytes([pkt[0] | (IS_RETRANSMIT << 3)]) + pkt[1:]
                        client.unacked[pid] = (pkt, now)
                        self.raw_send(retx, addr)
                if len(client.unacked) > 200:
                    print(f"client {addr[0]}:{addr[1]} gone", flush=True)
                    del self.clients[addr]
            if now - last_ping > 0.5:
                last_ping = now
                for client in self.clients.values():
                    if client.established:
                        self.send_reliable(client, b"")

    async def run_cuts(self, interval: float) -> None:
        while True:
            await asyncio.sleep(interval)
            self.me1.cut()
            # M/E 2 walks backwards so it differs from M/E 1.
            self.me2.program = (self.me2.program - 2) % self.me2.cameras + 1
            print(f"cut: M/E 1 program {self.me1.program}, preview {self.me1.preview}; "
                  f"M/E 2 program {self.me2.program}", flush=True)
            for client in self.clients.values():
                if client.established:
                    self.send_commands(client, self.state_commands())


async def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", type=int, default=9910)
    ap.add_argument("--cameras", type=int, default=4)
    ap.add_argument("--interval", type=float, default=2.0)
    ap.add_argument("--drop", type=float, default=0.0, help="fraction of packets to drop")
    args = ap.parse_args()
    loop = asyncio.get_running_loop()
    sim = AtemSim(Cutter(cameras=args.cameras), args.drop)
    await loop.create_datagram_endpoint(lambda: sim, local_addr=("0.0.0.0", args.port))
    print(f"ATEM simulator listening on {args.port}", flush=True)
    await asyncio.gather(sim.housekeeping(), sim.run_cuts(args.interval))


if __name__ == "__main__":
    asyncio.run(main())
