#!/usr/bin/env python3
"""Capture game state from Dolphin, the oracle (CLAUDE.md rule 5), at a chosen point.

Starts Dolphin headless with its GDB stub on a Unix socket, stops the game when a guest
function is entered for the Nth time, and writes the CPU registers and main RAM to a
state file (format in state.py). Our recompiled build writes the same format with
`--dump-at` (src/main.c), and compare.py diffs the two.

Dolphin runs with its own settings folder (local/dolphin-user), so the user's normal
Dolphin configuration is never read or changed. Breakpoints need Dolphin's debug mode
(Interface.DebugModeEnabled); with it, the interpreter checks them before each
instruction. For repeatable runs: interpreter CPU core, single core, null video.

Usage: tools/oracle/dolphin.py --at ADDR [--hits N] [--movie FILE.dtm] --out FILE
  ADDR is a hex guest address or a name from config/GRHE41.sym.
"""
import argparse
import os
import socket
import subprocess
import sys
import time
import tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import state  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
USER_DIR = ROOT / "local" / "dolphin-user"
RAM_BASE, RAM_SIZE = 0x80000000, 0x01800000
READ_CHUNK = 0x1000  # the stub's reply buffer holds ~5,000 bytes of memory
BREAK_EXECUTE = 0    # Z0: software execution breakpoint
STOP_TIMEOUT = 300   # seconds to wait for Dolphin to reach the breakpoint


class GdbClient:
    """Just enough of the GDB remote serial protocol for Dolphin's stub."""

    def __init__(self, path, timeout=60):
        deadline = time.time() + timeout
        while True:
            try:
                self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                self.sock.connect(str(path))
                break
            except OSError:
                self.sock.close()
                if time.time() > deadline:
                    raise TimeoutError(f"Dolphin did not open {path}")
                time.sleep(0.2)
        self.sock.settimeout(STOP_TIMEOUT)  # a breakpoint that is never reached must not hang us
        self.buffer = b""

    def _read(self, n=1):
        while len(self.buffer) < n:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise ConnectionError("Dolphin closed the GDB connection")
            self.buffer += chunk
        data, self.buffer = self.buffer[:n], self.buffer[n:]
        return data

    def send(self, payload):
        body = payload.encode()
        packet = b"$" + body + b"#" + f"{sum(body) & 0xFF:02x}".encode()
        while True:
            self.sock.sendall(packet)
            ack = self._read(1)
            if ack == b"+":
                return
            if ack != b"-":
                self.buffer = ack + self.buffer
                return

    def receive(self):
        while self._read(1) != b"$":
            pass
        body = b""
        while (c := self._read(1)) != b"#":
            body += c
        self._read(2)  # checksum
        self.sock.sendall(b"+")
        return body.decode()

    def command(self, payload):
        self.send(payload)
        return self.receive()

    def read_memory(self, addr, length):
        out = bytearray()
        while length:
            n = min(length, READ_CHUNK)
            reply = self.command(f"m{addr:x},{n:x}")
            if len(reply) == 3 and reply[0] == "E":  # "Enn"; data can start with E too
                raise RuntimeError(f"memory read at {addr:08X} failed: {reply}")
            out += bytes.fromhex(reply)
            addr, length = addr + n, length - n
        return bytes(out)

    def register(self, number):
        return int(self.command(f"p{number:x}"), 16)

    def run_to(self, addr, hits):
        # Dolphin starts paused at the entry point. A breakpoint there would never be hit
        # again, so the first hit is the current position.
        if self.register(64) == addr:
            hits -= 1
            if hits == 0:
                return
        if self.command(f"Z{BREAK_EXECUTE},{addr:x},4") != "OK":
            raise RuntimeError(f"Dolphin refused a breakpoint at {addr:08X}")
        for _ in range(hits):
            reply = self.command("c")
            if not reply.startswith(("S", "T")):
                raise RuntimeError(f"unexpected stop reply {reply!r}")
        self.command(f"z{BREAK_EXECUTE},{addr:x},4")


def read_state(gdb):
    regs = {
        "pc": gdb.register(64), "msr": gdb.register(65), "cr": gdb.register(66),
        "lr": gdb.register(67), "ctr": gdb.register(68), "xer": gdb.register(69),
        "fpscr": gdb.register(70),
        "gpr": [gdb.register(i) for i in range(32)],
        "fpr": [gdb.register(32 + i) for i in range(32)],  # paired-single slot 0, as bits
    }
    return regs, gdb.read_memory(RAM_BASE, RAM_SIZE)


def dolphin_binary():
    paths = tomllib.loads((ROOT / "local" / "paths.toml").read_text())
    app = paths.get("dolphin", {}).get("app", "/Applications/Dolphin.app")
    return Path(app) / "Contents" / "MacOS" / "Dolphin", paths["gamecube"]["image"]


CPU_CORES = {"interpreter": 0, "jit": 4}  # Dolphin's PowerPC::CPUCore: 4 is JITARM64


def capture(at, hits, out, movie=None, cpu="interpreter"):
    binary, image = dolphin_binary()
    USER_DIR.mkdir(parents=True, exist_ok=True)
    sock = Path("/tmp") / f"r3-dolphin-{os.getpid()}.sock"  # sun_path is limited to 104 bytes
    sock.unlink(missing_ok=True)
    cmd = [str(binary), "--batch", "--user", str(USER_DIR), "--video_backend", "Null",
           "--exec", image,
           "--config", f"Dolphin.General.GDBSocket={sock}",
           "--config", "Dolphin.Interface.DebugModeEnabled=True",  # else breakpoints are ignored
           "--config", f"Dolphin.Core.CPUCore={CPU_CORES[cpu]}",
           "--config", "Dolphin.Core.CPUThread=False",
           "--config", "Dolphin.Core.SkipIPL=True",
           # Fixed clock: 2000-01-01, the GameCube epoch. Our loader writes the same boot time.
           "--config", "Dolphin.Core.EnableCustomRTC=True",
           "--config", "Dolphin.Core.CustomRTCValue=946684800",
           "--config", "Dolphin.DSP.Backend=No Audio Output",
           "--config", "Dolphin.Interface.ConfirmStop=False",
           "--config", "Dolphin.Analytics.PermissionAsked=True"]
    if movie:
        cmd += ["--movie", str(movie)]
    log = open(USER_DIR / "last-run.log", "w")
    proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT)
    try:
        gdb = GdbClient(sock)
        started = time.time()
        gdb.run_to(at, hits)
        regs, ram = read_state(gdb)
        state.write(out, regs, ram, source=f"dolphin at {at:08X} hit {hits}")
        print(f"stopped at {regs['pc']:08X} after {time.time() - started:.1f}s; wrote {out}")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
        sock.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--at", required=True, help="hex address or symbol name")
    parser.add_argument("--hits", type=int, default=1)
    parser.add_argument("--movie", help="Dolphin input movie (.dtm) to play")
    parser.add_argument("--out", required=True)
    parser.add_argument("--cpu", choices=sorted(CPU_CORES), default="interpreter",
                        help="CPU core when no movie is played (a movie sets its own)")
    args = parser.parse_args()
    capture(state.resolve(args.at), args.hits, args.out, args.movie, args.cpu)


if __name__ == "__main__":
    main()
