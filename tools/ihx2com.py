#!/usr/bin/env python3
"""ihx2com.py -- Intel HEX from sdldz80 -> a binary image.

The kernel: an MSX-DOS .COM loaded at 0100h. Only the bytes from --base
(default 0100h) up to --top (default 4000h: the resident kernel must fit in
page 0) go in the file. Anything outside fails the
build, except the data areas from --data (they hold no bytes: _DATA is
cleared and _INITIALIZED copied at start-up).

A system module: --base 0x4000 --top 0x7000 --data 0x7000 (code and
constants in 4000h-6FFFh, variables in 7000h-7FFFh of its segment).

With --map the linker map is checked too: the data areas (_DATA,
_INITIALIZED, _BSS, _HEAP) must end by --dataend (default 8000h, the end
of a module's segment).

usage: ihx2com.py in.ihx out.com [--base 0x100] [--top 0x4000] [--data 0xC100]
                  [--map file.map] [--dataend 0x8000]
"""
import argparse
import re
import sys


def check_data(mapfile, dataend):
    end = 0
    pat = re.compile(r"^(_DATA|_INITIALIZED|_BSS|_HEAP)\s+([0-9A-F]{8})\s+([0-9A-F]{8})")
    with open(mapfile) as f:
        for ln in f:
            m = pat.match(ln)
            if m:
                end = max(end, int(m.group(2), 16) + int(m.group(3), 16))
    if end > dataend:
        sys.exit("ihx2com: variables end at %04Xh, past %04Xh" % (end, dataend))
    return end


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ihx")
    ap.add_argument("com")
    ap.add_argument("--base", type=lambda s: int(s, 0), default=0x100)
    ap.add_argument("--top", type=lambda s: int(s, 0), default=0x4000)
    ap.add_argument("--data", type=lambda s: int(s, 0), default=0xC100)
    ap.add_argument("--map")
    ap.add_argument("--dataend", type=lambda s: int(s, 0), default=0x8000)
    a = ap.parse_args()
    data_end = check_data(a.map, a.dataend) if a.map else None

    mem = {}
    with open(a.ihx) as f:
        for ln in f:
            ln = ln.strip()
            if not ln.startswith(":"):
                continue
            raw = bytes.fromhex(ln[1:])
            n, addr, typ = raw[0], (raw[1] << 8) | raw[2], raw[3]
            if typ == 1:
                break
            if typ != 0:
                continue
            for i in range(n):
                mem[addr + i] = raw[4 + i]

    if not mem:
        sys.exit("ihx2com: empty image")
    bad = [x for x in mem if x < a.base or (a.top <= x < a.data) or x >= 0x10000]
    if bad:
        sys.exit("ihx2com: bytes outside %04Xh-%04Xh (first at %04Xh)" % (a.base, a.top - 1, min(bad)))
    if any(x >= a.data for x in mem):
        sys.exit("ihx2com: initialised bytes in the data area: use _INITIALIZER")
    end = max(mem) + 1
    out = bytes(mem.get(x, 0) for x in range(a.base, end))
    with open(a.com, "wb") as f:
        f.write(out)
    print("%s: %d bytes (%04Xh-%04Xh), %d free below %04Xh%s"
          % (a.com, len(out), a.base, end - 1, a.top - end, a.top,
             ", variables up to %04Xh" % (data_end - 1) if data_end else ""))


if __name__ == "__main__":
    main()
