"""A Dolphin run under script control: scripted controller input, stops at chosen
functions, state captures. Used by funcdiff.py.

Input goes in without Dolphin's own input system. The game reads its controllers in one
place, a sampling callback that calls PADRead; the session stops Dolphin right after that
call and overwrites the result for port 1 with the input script's state for the current
video frame. Scripts are the ones our build takes with --input (format in
src/runtime/pad_hw.c), so both sides can be driven by the same file.

Frames are counted the way the game counts them: the SDK's retrace counter.
"""
import os
import subprocess
import time
from pathlib import Path

import dolphin
import state

PAD_READ_RETURN = 0x8006F2CC   # in the game's sampling callback, after `bl PADRead`
RETRACE_COUNT = 0x805D8C54     # the VI library's retrace counter (r13 - 0x632C)
# The game's two video functions (src/platform/video.c). Our build returns from them at once;
# the session makes Dolphin do the same, so both sides see the same sequence of screens.
VIDEO_FUNCTIONS = (0x8009F268, 0x80010258)
PC, LR, MSR, MSR_EE = 64, 67, 65, 0x8000
MSR_FP = 0x2000
# Dolphin's debugger shows only the first half of each paired float register. To read the
# second halves, the session keeps a 32-instruction routine in unused low memory that
# stores every register as a pair of singles (psq_st fN, 8*N(r3)), and runs it when needed.
PS_ROUTINE, PS_SCRATCH = 0x80001900, 0x80001A00
# The same trick reads the three registers that say where graphics commands are being
# stored in memory (see src/runtime/machine.c, "write-gather pipe"). Commands collect
# in a 32-byte buffer inside the CPU before they reach memory, and how full that buffer
# is cannot be read. So the routine first writes zero bytes (no-op commands) one at a
# time until the write pointer moves: at that moment the buffer is empty.
PIPE_ROUTINE = 0x80001B00
PIPE_CODE = [
    0x3C60CC00,  # lis   r3, 0xCC00
    0x80833014,  # lwz   r4, 0x3014(r3)     write pointer before
    0x3CA0CC01,  # lis   r5, 0xCC01
    0x38000000,  # li    r0, 0
    0x98058000,  # stb   r0, -0x8000(r5)    one zero byte into the pipe
    0x80C33014,  # lwz   r6, 0x3014(r3)
    0x7C062000,  # cmpw  r6, r4
    0x4182FFF4,  # beq   -12                until the pointer moves
    0x80E3300C,  # lwz   r7, 0x300C(r3)     base
    0x81033010,  # lwz   r8, 0x3010(r3)     end
    0x48000000,  # b     .
]
TIME_BASE_LOW, TIME_BASE_HIGH = 114, 115
CACHED_INTERPRETER = 5         # Dolphin's PowerPC::CPUCore; honours breakpoints at about real-time speed

BUTTONS = {"LEFT": 0x0001, "RIGHT": 0x0002, "DOWN": 0x0004, "UP": 0x0008, "Z": 0x0010, "R": 0x0020,
           "L": 0x0040, "A": 0x0100, "B": 0x0200, "X": 0x0400, "Y": 0x0800, "START": 0x1000}


def load_input(path):
    """-> [(frame, 8 bytes of PADStatus: buttons, stick, c-stick, triggers)], in frame order."""
    states = []
    for line in Path(path).read_text().splitlines():
        words = line.split("#")[0].split()
        if not words:
            continue
        buttons, stick, cstick, triggers = 0, [0, 0], [0, 0], [0, 0]
        i = 1
        while i < len(words):
            word = words[i]
            if word in BUTTONS:
                buttons |= BUTTONS[word]
                i += 1
            elif word in ("stick", "cstick"):
                (stick if word == "stick" else cstick)[:] = [int(words[i + 1]), int(words[i + 2])]
                i += 3
            elif word in ("ltrigger", "rtrigger"):
                triggers[word == "rtrigger"] = int(words[i + 1])
                i += 2
            else:
                raise ValueError(f"{path}: unknown word {word!r}")
        status = bytes([buttons >> 8, buttons & 0xFF, stick[0] & 0xFF, stick[1] & 0xFF,
                        cstick[0] & 0xFF, cstick[1] & 0xFF, triggers[0], triggers[1]])
        states.append((int(words[0]), status))
    return states


class Session:
    def __init__(self, input_script=None, log=print, dump_frames=False):
        """With dump_frames, Dolphin draws in a window (Metal) and writes every frame it
        shows as a PNG into its Dump/Frames folder; otherwise it draws nothing."""
        self.log = log
        self.script = load_input(input_script) if input_script else []
        binary, image = dolphin.dolphin_binary()
        dolphin.USER_DIR.mkdir(parents=True, exist_ok=True)
        self.sock = Path("/tmp") / f"r3-dolphin-{os.getpid()}.sock"
        self.sock.unlink(missing_ok=True)
        cmd = [str(binary), "--batch", "--user", str(dolphin.USER_DIR),
               "--video_backend", "Metal" if dump_frames else "Null",
               "--exec", image,
               "--config", f"Dolphin.General.GDBSocket={self.sock}",
               "--config", "Dolphin.Interface.DebugModeEnabled=True",
               "--config", f"Dolphin.Core.CPUCore={CACHED_INTERPRETER}",
               "--config", "Dolphin.Core.CPUThread=False",
               "--config", "Dolphin.Core.SkipIPL=True",
               "--config", "Dolphin.Core.EnableCustomRTC=True",
               "--config", "Dolphin.Core.CustomRTCValue=946684800",
               "--config", "Dolphin.Core.SlotA=255", "--config", "Dolphin.Core.SlotB=255",  # no memory cards
               "--config", "Dolphin.Core.SIDevice0=6",  # a standard controller in port 1
               "--config", "Dolphin.DSP.Backend=No Audio Output",
               "--config", "Dolphin.Interface.ConfirmStop=False",
               "--config", "Dolphin.Analytics.PermissionAsked=True"]
        if dump_frames:
            cmd += ["--config", "Dolphin.Movie.DumpFrames=True",
                    "--config", "GFX.Settings.DumpFramesAsImages=True",
                    "--config", "GFX.Settings.PNGCompressionLevel=1",
                    "--config", "GFX.Settings.InternalResolution=1",
                    "--config", "Dolphin.Movie.DumpFramesSilent=True"]
        self.proc = subprocess.Popen(cmd, stdout=open(dolphin.USER_DIR / "last-run.log", "w"),
                                     stderr=subprocess.STDOUT)
        self.gdb = dolphin.GdbClient(self.sock)
        self.breakpoints = set()
        self.frame = 0
        self.set_breakpoint(PAD_READ_RETURN)
        for addr in VIDEO_FUNCTIONS:
            self.set_breakpoint(addr)
        self.videos_skipped = []  # (frame, function)
        self._ps_routine_written = self._pipe_routine_written = False

    def close(self):
        self.proc.terminate()
        try:
            self.proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.sock.unlink(missing_ok=True)

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    # --- breakpoints and running -------------------------------------------------

    def set_breakpoint(self, addr):
        if addr not in self.breakpoints:
            if self.gdb.command(f"Z0,{addr:x},4") != "OK":
                raise RuntimeError(f"Dolphin refused a breakpoint at {addr:08X}")
            self.breakpoints.add(addr)

    def clear_breakpoint(self, addr):
        if addr in self.breakpoints:
            self.gdb.command(f"z0,{addr:x},4")
            self.breakpoints.discard(addr)

    def read32(self, addr):
        return int.from_bytes(self.gdb.read_memory(addr, 4), "big")

    def write_memory(self, addr, data):
        if self.gdb.command(f"M{addr:x},{len(data):x}:{data.hex()}") != "OK":
            raise RuntimeError(f"memory write at {addr:08X} failed")

    def _inject_input(self):
        self.frame = self.read32(RETRACE_COUNT)
        status = bytes(8)
        for frame, s in self.script:
            if frame > self.frame:
                break
            status = s
        self.write_memory(self.gdb.register(1) + 8, status)

    def resume(self):
        """Runs until a breakpoint other than the input one; returns the pc."""
        while True:
            reply = self.gdb.command("c")
            if not reply.startswith(("S", "T")):
                raise RuntimeError(f"unexpected stop reply {reply!r}")
            pc = self.gdb.register(PC)
            if pc in VIDEO_FUNCTIONS:
                self.videos_skipped.append((self.frame, pc))
                self.gdb.command(f"P{PC:x}={self.gdb.register(LR):08x}")  # return at once
                continue
            if pc != PAD_READ_RETURN:
                return pc
            self._inject_input()
            if self._until_frame is not None and self.frame >= self._until_frame:
                return pc

    _until_frame = None

    def run_to_frame(self, frame):
        """Runs, feeding input, until the game's frame counter reaches `frame`."""
        self._until_frame = frame
        try:
            while self.frame < frame:
                pc = self.resume()
                if pc != PAD_READ_RETURN:
                    raise RuntimeError(f"stopped at {pc:08X} on the way to frame {frame}")
        finally:
            self._until_frame = None

    # --- captures ----------------------------------------------------------------

    def read_second_halves(self):
        """-> the second half of each of the 32 float registers, as single-precision bits."""
        if not self._ps_routine_written:
            code = b"".join((0xF0030000 | n << 21 | 8 * n).to_bytes(4, "big") for n in range(32))
            self.write_memory(PS_ROUTINE, code + (0x48000000).to_bytes(4, "big"))  # then: b .
            self._ps_routine_written = True
        end = PS_ROUTINE + 32 * 4
        pc, r3, msr = self.gdb.register(PC), self.gdb.register(3), self.gdb.register(MSR)
        self.gdb.command(f"P3={PS_SCRATCH:08x}")
        self.gdb.command(f"P{MSR:x}={(msr | MSR_FP) & ~MSR_EE:08x}")
        self.gdb.command(f"P{PC:x}={PS_ROUTINE:08x}")
        self.set_breakpoint(end)
        reply = self.gdb.command("c")
        self.clear_breakpoint(end)
        if not reply.startswith(("S", "T")) or self.gdb.register(PC) != end:
            raise RuntimeError("the float-register routine did not run to its end")
        pairs = self.gdb.read_memory(PS_SCRATCH, 256)
        self.write_memory(PS_SCRATCH, bytes(256))
        self.gdb.command(f"P3={r3:08x}")
        self.gdb.command(f"P{MSR:x}={msr:08x}")
        self.gdb.command(f"P{PC:x}={pc:08x}")
        return [int.from_bytes(pairs[8 * n + 4:8 * n + 8], "big") for n in range(32)]

    def flush_pipe(self):
        """Empties the graphics command buffer (see PIPE_ROUTINE). -> [base, end, write pointer]."""
        if not self._pipe_routine_written:
            self.write_memory(PIPE_ROUTINE, b"".join(word.to_bytes(4, "big") for word in PIPE_CODE))
            self._pipe_routine_written = True
        end = PIPE_ROUTINE + 4 * (len(PIPE_CODE) - 1)
        saved = {n: self.gdb.register(n) for n in (PC, MSR, 66, 0, 3, 4, 5, 6, 7, 8)}
        self.gdb.command(f"P{MSR:x}={saved[MSR] & ~MSR_EE:08x}")
        self.gdb.command(f"P{PC:x}={PIPE_ROUTINE:08x}")
        self.set_breakpoint(end)
        reply = self.gdb.command("c")
        self.clear_breakpoint(end)
        if not reply.startswith(("S", "T")) or self.gdb.register(PC) != end:
            raise RuntimeError("the pipe routine did not run to its end")
        fifo = [self.gdb.register(7), self.gdb.register(8), self.gdb.register(6)]
        for n, value in saved.items():
            self.gdb.command(f"P{n:x}={value:08x}")
        return fifo

    def capture(self, path, note, flush=False):
        """Writes Dolphin's state to `path`. With flush, the graphics command buffer is
        emptied first (an entry capture); otherwise it is only read (an exit capture)."""
        if flush:
            fifo = self.flush_pipe()
        second_halves = self.read_second_halves()  # before RAM is read: it leaves the routine there
        regs, ram = dolphin.read_state(self.gdb)
        regs["ps1"] = second_halves
        regs["tb"] = self.gdb.register(TIME_BASE_HIGH) << 32 | self.gdb.register(TIME_BASE_LOW)
        if flush:
            regs["fifo"] = fifo
        state.write(path, regs, ram, source=f"dolphin {note}")
        return regs

    def capture_call(self, function, entry_path, exit_path, timeout_stops=4):
        """Stops at the next call of `function`, captures the state, lets the call run to
        its return with interrupts held off, and captures again. Returns (entry registers,
        exit registers), or None if the call did not come back where it should (it blocked,
        or switched threads)."""
        self.set_breakpoint(function)
        pc = self.resume()
        self.clear_breakpoint(function)
        if pc != function:
            raise RuntimeError(f"stopped at {pc:08X}, expected {function:08X}")
        # Interrupts off for the length of the call: a handler would change memory at a
        # moment our replay cannot reproduce. The captured state has them off too.
        msr = self.gdb.register(MSR)
        self.gdb.command(f"P{MSR:x}={msr & ~MSR_EE:08x}")
        entry = self.capture(entry_path, f"entering {function:08X} in frame {self.frame}", flush=True)
        self.set_breakpoint(entry["lr"])
        ok = False
        for _ in range(timeout_stops):
            pc = self.resume()
            if pc == entry["lr"] and self.gdb.register(1) == entry["gpr"][1]:
                ok = True
                break
            if pc != entry["lr"]:
                break
        self.clear_breakpoint(entry["lr"])
        leave = self.capture(exit_path, f"leaving {function:08X} in frame {self.frame}") if ok else None
        self.gdb.command(f"P{MSR:x}={self.gdb.register(MSR) | (msr & MSR_EE):08x}")
        return (entry, leave) if ok else None


if __name__ == "__main__":
    import sys
    # Smoke test: play an input script to a frame and report how long it took.
    script, frame = sys.argv[1], int(sys.argv[2])
    started = time.time()
    with Session(script) as s:
        s.run_to_frame(frame)
        print(f"frame {s.frame} after {time.time() - started:.0f}s; videos skipped at "
              + ", ".join(f"frame {f} ({a:08X})" for f, a in s.videos_skipped))
