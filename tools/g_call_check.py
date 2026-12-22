#!/usr/bin/env python3
"""List the game functions called from native code with g_call that can switch threads.

g_call runs a guest function inside the native caller and returns when it returns, with
no interrupt delivered meanwhile. Until 2026-12-20 the callee was not allowed to switch
threads, and this tool was the check. Now the run loop handles it (src/runtime/guest.c,
"Host stacks"), and the tool says which calls it concerns: a native function with such a
call must have its stack frame and the time charged before the call exactly as the
original has them, because other threads and interrupt handlers run while its thread is
away (docs/NATIVE.md, "A callee that switches threads").

Every switch the game's OS makes outside an interrupt goes through one function,
800C49C0 (the scheduler's thread selection, which saves the running thread's context and
loads another's): OSSleepThread, OSWakeupThread, OSYieldThread, the semaphore and mutex
functions and VIWaitForRetrace all reach it.

For every `g_call(0x...)` (and `g_call_from`) in src/native/*.c this walks the original code's direct calls
(bl, and b to another function) and reports one of:
  switch   a chain of direct calls reaches 800C49C0 (the chain is printed);
  pointer  no direct chain does, but some function below calls through a pointer
           (bctrl/blrl), so it cannot be ruled out (the first such function is printed);
  ok       neither;
and lists, as `variable`, calls whose target is chosen at run time.
Computed jumps (bctr) are taken to be switch tables inside a function. The exit status
is 0: nothing here is a fault.
"""

import argparse
import bisect
import collections
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "recomp"))
from generate import Dol, find_functions  # noqa: E402

SELECT_THREAD = 0x800C49C0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("files", nargs="*", help="native source files (default: all of src/native/*.c)")
    args = parser.parse_args()

    dol = Dol((ROOT / "local/work/disc/sys/main.dol").read_bytes())
    starts = sorted(find_functions(dol))
    names = {}
    for line in (ROOT / "config" / "GRHE41.sym").read_text().splitlines():
        fields = line.split("#")[0].split()
        if len(fields) >= 2:
            names[int(fields[0], 16)] = fields[1]

    cache = {}

    def scan(addr):
        """-> (direct call targets, calls through a pointer) of the function holding addr."""
        if addr not in cache:
            i = bisect.bisect_right(starts, addr) - 1
            start, end = starts[i], starts[i + 1] if i + 1 < len(starts) else addr + 4
            targets, pointer = [], False
            for pc in range(addr, end, 4):
                word = dol.word(pc)
                if word is None:
                    break
                if word >> 26 == 18:  # b, bl, ba, bla
                    li = word & 0x03FFFFFC
                    if li & 0x02000000:
                        li -= 0x04000000
                    target = (li if word & 2 else pc + li) & 0xFFFFFFFF
                    if word & 1 or not start <= target < end:
                        targets.append(target)
                elif word in (0x4E800421, 0x4E800021):  # bctrl, blrl
                    pointer = True
            cache[addr] = (targets, pointer)
        return cache[addr]

    def check(root):
        parent, queue, pointer_at = {root: None}, collections.deque([root]), None
        while queue:
            f = queue.popleft()
            if f == SELECT_THREAD:
                chain, x = [], f
                while x is not None:
                    chain.append(x)
                    x = parent[x]
                return "switch", " -> ".join(f"{a:08X}" + (f" {names[a]}" if a in names else "") for a in reversed(chain))
            targets, pointer = scan(f)
            if pointer and pointer_at is None:
                pointer_at = f
            for t in targets:
                if t not in parent:
                    parent[t] = f
                    queue.append(t)
        if pointer_at is not None:
            return "pointer", f"{pointer_at:08X}" + (f" {names[pointer_at]}" if pointer_at in names else "") + \
                f" calls through a pointer ({len(parent)} functions below)"
        return "ok", f"{len(parent)} functions below"

    files = [pathlib.Path(f) for f in args.files] or sorted((ROOT / "src" / "native").glob("*.c"))

    def listed_owner(path, text, function, depth=0):
        """Whether a native listed in the natives.def beside path runs this function: it is
        one (its name ends in its address), or a listed one in the file calls it."""
        listed = {m.upper() for m in re.findall(r"NATIVE\(0x([0-9A-Fa-f]{8})", (path.parent / "natives.def").read_text())}
        m = re.search(r"_([0-9A-F]{8})$", function or "")
        if m:
            return m.group(1) in listed
        if depth > 3:
            return True
        callers = re.findall(r"^\w[\w\s\*]*?\b(\w+)\s*\([^;]*\)\s*\{(?:(?!^\w).)*?\b" + re.escape(function or "?") + r"\(",
                             text, re.M | re.S)
        return not callers or any(listed_owner(path, text, c, depth + 1) for c in set(callers) if c != function)
    sites = collections.defaultdict(list)
    variable = []
    for path in files:
        function, helpers = None, {}
        text = path.read_text()
        lines = text.splitlines()
        # Names given to addresses in the file: #define NAME 0x..., and NAME = ... (enums,
        # constants, variables and arrays: every address assigned to the name).
        named = collections.defaultdict(list)
        for name, address in re.findall(r"#define\s+(\w+)\s+\(?0x([0-9A-Fa-f]{8})", text):
            named[name].append(address)
        for name, address in re.findall(r"\b(\w+)\s*=\s*(?:0x|\w*_)([0-9A-Fa-f]{8})u?\b", text):
            named[name].append(address)
        for name, body in re.findall(r"\b(\w+)\s*\[[^\]]*\]\s*=\s*\{([^}]*)\}", text):
            named[name] += re.findall(r"(?:0x|_)([0-9A-Fa-f]{8})u?\b", body)
        for number, line in enumerate(lines, 1):
            m = re.match(r"^(?:static\s+)?(?:inline\s+)?\w[\w\s\*]*?\b(\w+)\s*\([^;]*\)\s*\{?\s*$", line)
            if m and not line.startswith((" ", "\t")):
                function = m.group(1)
            # g_call(TARGET) and g_call_from(TARGET, SITE): the target is the first argument.
            for argument in re.findall(r"\bg_call(?:_from)?\(([^,)]*)[^)]*\)", line):
                # An address, or a name that ends in one (CALLEE_800C43FC); otherwise a
                # helper's parameter, followed to the helper's own calls below.
                found = re.findall(r"(?:0x|_)([0-9A-Fa-f]{8})u?\b", argument)
                if not found:
                    found = named.get(re.sub(r"\[.*", "", argument.strip()), [])
                site = f"{path.resolve().relative_to(ROOT)}:{number} ({function})"
                if found:
                    sites[int(found[-1], 16)].append((site, listed_owner(path, text, function)))
                else:
                    helpers[function] = site
        # A helper that passes its argument on to g_call: the addresses its callers give it.
        for helper, helper_site in helpers.items():
            used = False
            for number, line in enumerate(lines, 1):
                for argument in re.findall(r"\b" + re.escape(helper) + r"\(([^;{]*)\)", line):
                    found = re.findall(r"(?:0x|_)([0-9A-Fa-f]{8})u?\b", argument) or \
                        [a for word in re.findall(r"\w+", argument) for a in named.get(word, [])]
                    owner = next((m.group(1) for back in range(number - 1, -1, -1)
                                  for m in [re.match(r"^(?:static\s+)?(?:inline\s+)?\w[\w\s\*]*?\b(\w+)\s*\([^;]*\)\s*\{?", lines[back])]
                                  if m and not lines[back].startswith((" ", "\t"))), None)
                    if owner == helper:
                        continue
                    used = True
                    where = f"{path.resolve().relative_to(ROOT)}:{number} ({owner}, through {helper})"
                    if found:
                        for address in found:
                            sites[int(address, 16)].append((where, listed_owner(path, text, owner)))
                    else:
                        variable.append(f"{where}: {helper}({argument.strip()})")
            if not used:
                variable.append(f"{helper_site}: g_call of a parameter, and no call of {helper} found")

    failing = 0
    for target in sorted(sites):
        verdict, detail = check(target)
        label = f"{target:08X}" + (f" {names[target]}" if target in names else "")
        print(f"{verdict:8} {label}: {detail}")
        for site, listed in sites[target]:
            print(f"           called at {site}" + ("" if listed else ", not listed in natives.def"))
            failing += listed and verdict != "ok"
    for site in variable:
        print(f"variable {site}: the target is chosen at run time; check what is passed by hand")
    print(f"{failing} calls by listed natives can switch threads or call through a pointer")
    return 0


if __name__ == "__main__":
    sys.exit(main())
