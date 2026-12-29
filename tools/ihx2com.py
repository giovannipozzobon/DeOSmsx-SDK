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

The overlay of the kernel (--ovl FILE, with --map; docs/02-design.md 4.1b):
area _INIT is linked at OVL_BASE (3800h) and goes in the .COM with the
rest; area _OVL is linked at 10000h + OVL_BASE and its bytes go in FILE.
Checked: the resident code ends by OVL_BASE, _INIT and _OVL fit in
OVL_BASE-3FFFh. The stamp, a CRC-16 of the .COM and of the overlay, is
written at _ovl_stamp in the .COM (with the length of the overlay) and as
the first 2 bytes of FILE (then the overlay): DEOS.COM loads only the
overlay of its own build.

An application with a part in its d_mem segment (--tail LO:HI, DeXCEL): the
bytes linked in LO-HI (area _OVL, at 6C00h for DeXCEL) leave the image; the
image is padded up to --top (where its variables start) and those bytes
follow. DeOSmsx loads only the image; the application reads its tail from
the offset top - base into its segment (d_read).

usage: ihx2com.py in.ihx out.com [--base 0x100] [--top 0x4000] [--data 0xC100]
                  [--map file.map] [--dataend 0x8000] [--ovl ovl.bin] [--tail LO:HI]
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


OVL_BASE = 0x3800
OVL_HIGH = 0x10000 + OVL_BASE


def crc16(data, crc=0xFFFF):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def areas(mapfile):
    """{name: (start, size)} of the areas in the map"""
    res = {}
    pat = re.compile(r"^(_\w+)\s+([0-9A-F]{8})\s+([0-9A-F]{8})")
    with open(mapfile) as f:
        for ln in f:
            m = pat.match(ln)
            if m:
                res[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return res


def symbol(mapfile, name):
    pat = re.compile(r"^\s+([0-9A-F]{8})\s+" + re.escape(name) + r"\s")
    with open(mapfile) as f:
        for ln in f:
            m = pat.match(ln)
            if m:
                return int(m.group(1), 16)
    sys.exit("ihx2com: no %s in %s" % (name, mapfile))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("ihx")
    ap.add_argument("com")
    ap.add_argument("--base", type=lambda s: int(s, 0), default=0x100)
    ap.add_argument("--top", type=lambda s: int(s, 0), default=0x4000)
    ap.add_argument("--data", type=lambda s: int(s, 0), default=0xC100)
    ap.add_argument("--map")
    ap.add_argument("--dataend", type=lambda s: int(s, 0), default=0x8000)
    ap.add_argument("--ovl")
    ap.add_argument("--tail")
    a = ap.parse_args()
    data_end = check_data(a.map, a.dataend) if a.map else None

    mem = {}
    upper = 0
    with open(a.ihx) as f:
        for ln in f:
            ln = ln.strip()
            if not ln.startswith(":"):
                continue
            raw = bytes.fromhex(ln[1:])
            n, addr, typ = raw[0], (raw[1] << 8) | raw[2], raw[3]
            if typ == 1:
                break
            if typ == 4:
                upper = ((raw[4] << 8) | raw[5]) << 16
                continue
            if typ != 0:
                continue
            for i in range(n):
                mem[upper + addr + i] = raw[4 + i]

    tail = None
    if a.tail:
        lo, hi = (int(x, 0) for x in a.tail.split(":"))
        over = [x for x in mem if x < a.base and not lo <= x < hi]
        if over:
            sys.exit("ihx2com: bytes at %04Xh, outside the tail %04Xh-%04Xh" % (min(over), lo, hi - 1))
        idx = [x for x in mem if lo <= x < hi]
        tail = bytes(mem.pop(x, 0) for x in range(lo, max(idx) + 1)) if idx else b""

    ovl = None
    if a.ovl:
        if not a.map:
            sys.exit("ihx2com: --ovl needs --map")
        ar = areas(a.map)
        init, ov = ar.get("_INIT", (OVL_BASE, 0)), ar.get("_OVL", (OVL_HIGH, 0))
        for name, (st, ln) in ar.items():
            if name not in ("_INIT", "_OVL") and ln and st < OVL_BASE < st + ln:
                sys.exit("ihx2com: %s ends at %04Xh, past %04Xh" % (name, st + ln, OVL_BASE))
            if name not in ("_INIT", "_OVL") and ln and OVL_BASE <= st < a.top:
                sys.exit("ihx2com: %s at %04Xh, in the overlay area" % (name, st))
        if init[0] + init[1] > a.top:
            sys.exit("ihx2com: _INIT ends at %04Xh, past %04Xh" % (init[0] + init[1], a.top))
        if ov[0] + ov[1] > 0x10000 + a.top:
            sys.exit("ihx2com: _OVL ends at %04Xh, past %04Xh" % ((ov[0] + ov[1]) & 0xFFFF, a.top))
        # api_tr() of the overlay and tr_boot() of the boot code share 3800h
        # (a text translated at boot is given back as it is)
        if symbol(a.map, "_api_tr") != OVL_HIGH or symbol(a.map, "_tr_boot") != OVL_BASE:
            sys.exit("ihx2com: _api_tr must be at %05Xh and _tr_boot at %04Xh" % (OVL_HIGH, OVL_BASE))
        ovl = bytes(mem.pop(x, 0) for x in range(OVL_HIGH, ov[0] + ov[1]))
        resident = max([x for x in mem if x < OVL_BASE] + [a.base]) + 1

    if not mem:
        sys.exit("ihx2com: empty image")
    bad = [x for x in mem if x < a.base or (a.top <= x < a.data) or x >= 0x10000]
    if bad:
        sys.exit("ihx2com: bytes outside %04Xh-%04Xh (first at %04Xh)" % (a.base, a.top - 1, min(bad)))
    if any(x >= a.data for x in mem):
        sys.exit("ihx2com: initialised bytes in the data area: use _INITIALIZER")
    end = max(mem) + 1
    out = bytearray(mem.get(x, 0) for x in range(a.base, end))
    if ovl is not None:
        stamp = crc16(ovl, crc16(out)) or 1
        at = symbol(a.map, "_ovl_stamp") - a.base
        out[at:at + 4] = stamp.to_bytes(2, "little") + len(ovl).to_bytes(2, "little")
        with open(a.ovl, "wb") as f:
            f.write(stamp.to_bytes(2, "little") + ovl)
        print("%s: %d bytes of overlay at %04Xh, stamp %04Xh; resident code up to %04Xh, "
              "%d free below %04Xh; start code %d bytes"
              % (a.ovl, len(ovl), OVL_BASE, stamp, resident - 1, OVL_BASE - resident,
                 OVL_BASE, init[1]))
    image = len(out)
    if tail is not None:
        out += bytes(a.top - a.base - len(out)) + tail
    with open(a.com, "wb") as f:
        f.write(out)
    print("%s: %d bytes (%04Xh-%04Xh), %d free below %04Xh%s"
          % (a.com, image, a.base, end - 1, a.top - end, a.top,
             ", variables up to %04Xh" % (data_end - 1) if data_end else ""))
    if tail is not None:
        print("%s: and %d bytes for %04Xh-%04Xh (%d free there), from offset %04Xh"
              % (a.com, len(tail), lo, lo + len(tail) - 1, hi - lo - len(tail), a.top - a.base))


if __name__ == "__main__":
    main()
