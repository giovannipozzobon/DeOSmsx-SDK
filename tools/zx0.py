#!/usr/bin/env python3
"""zx0.py -- a ZX0 (format version 2) compressor and decompressor.

Written for DeOSmsx from the description of the format; the kernel
unpacks it with unzx0 (src/core/unzx0.s). Used by tools/mkmods.py
(DEOS.SYS) and by the SDK (img2msx.py: compressed pictures).

  zx0.py FILE OUT        compress FILE into OUT, check it unpacks
  zx0.py -d FILE OUT     unpack

The format: a stream of blocks, the first one always literals.
  literals:     Elias gamma length, the bytes; then a bit: 0 = copy from the
                last offset, 1 = copy from a new offset
  last offset:  Elias gamma length; then a bit: 0 = literals, 1 = new offset
  new offset:   Elias gamma of (offset - 1) / 128 + 1, data bits inverted
                (256 = the end of the stream); a byte: 127 - (offset - 1) % 128
                shifted left, its bit 0 the first control bit of the length;
                Elias gamma of length - 1; then a bit as after the last offset
Elias gamma ("interlaced"): the value starts at 1; a control bit 1 ends it,
0 is followed by a data bit shifted in. Bits come 8 at a time from bytes of
the stream, most significant first, each byte read when the previous 8 are
used up; the last offset starts at 1.

In place: unpacking data that ends at the end of the buffer it unpacks into
is safe when in_place_ok() says so (the output never reaches input not yet
read).
"""
import sys

MAX_OFFSET = 32640          # 255 * 128: the largest offset the format has
CHAIN = 48                  # positions tried for a new offset at each place
PENALTY = 0                 # bits added to each copy: fewer, longer pieces unpack faster


def gamma_bits(v):
    return 2 * (v.bit_length() - 1) + 1


class _Bits:
    def __init__(self):
        self.out = bytearray()
        self.pos = -1
        self.mask = 0

    def bit(self, b):
        if not self.mask:
            self.out.append(0)
            self.pos = len(self.out) - 1
            self.mask = 0x80
        if b:
            self.out[self.pos] |= self.mask
        self.mask >>= 1

    def gamma(self, v, invert=False, skip_first=False):
        bits = bin(v)[3:]               # after the leading 1
        first = True
        for b in bits:
            if not (first and skip_first):
                self.bit(0)
            first = False
            d = int(b)
            self.bit(d ^ 1 if invert else d)
        if not (first and skip_first):
            self.bit(1)

    def byte(self, b):
        self.out.append(b)


def _matches(data, i, heads, prev):
    """(offset, longest length) of earlier copies of data[i:], nearest first"""
    n = len(data)
    if i + 1 >= n:
        return []
    key = data[i] | data[i + 1] << 8
    j = heads.get(key, -1)
    found = []
    tries = CHAIN
    best = 1
    while j >= 0 and tries and i - j <= MAX_OFFSET:
        if data[j + best] == data[i + best] if i + best < n else False:
            k = 2
            while i + k < n and data[j + k] == data[i + k]:
                k += 1
            if k > best:
                best = k
                found.append((i - j, k))
        elif best == 1:
            found.append((i - j, 2))
            best = 2
        j = prev[j]
        tries -= 1
    return found


def _lengths(lmax, lmin):
    """the lengths worth trying for a copy up to lmax: where the gamma code
    grows, and lmax"""
    out = set()
    p = 2
    while p - 1 <= lmax:
        if p - 1 >= lmin:
            out.add(p - 1)
        p *= 2
    out.add(lmax)
    return [l for l in out if l >= lmin]


def compress(data):
    data = bytes(data)
    n = len(data)
    if not n:
        raise ValueError("nothing to compress")
    INF = float("inf")
    # best way to reach position i: (bits, kind, from, offset, length, last offset, run)
    # kind 'L' = ends with literals (run = their count), 'M' = ends with a copy
    lit = [None] * (n + 1)
    mat = [None] * (n + 1)
    lit[1] = (1 + gamma_bits(1) + 8, "L", 0, 0, 1, 1, 1)   # first block: no indicator bit
    heads, prev = {}, [-1] * n

    def put(arr, i, node):
        if arr[i] is None or node[0] < arr[i][0]:
            arr[i] = node

    for i in range(n):
        if i >= 1:
            key = data[i - 1] | data[i] << 8
            prev[i - 1] = heads.get(key, -1)
            heads[key] = i - 1
        cands = []
        if lit[i] is not None:
            cands.append(lit[i])
        if mat[i] is not None:
            cands.append(mat[i])
        if not cands:
            continue
        found = _matches(data, i, heads, prev) if i > 0 else []
        for node in cands:
            cost, kind, _, _, _, last, run = node
            if kind == "L":
                # one more literal
                if i < n:
                    put(lit, i + 1, (cost + 8 + gamma_bits(run + 1) - gamma_bits(run), "L", i,
                                     0, run + 1, last, run + 1))
                # a copy from the last offset
                if i >= last:
                    k = 0
                    while i + k < n and data[i + k] == data[i - last + k]:
                        k += 1
                    for l in _lengths(k, 1):
                        put(mat, i + l, (cost + PENALTY + 1 + gamma_bits(l), "R", i, last, l, last, 0))
            else:
                if i < n:
                    put(lit, i + 1, (cost + 1 + gamma_bits(1) + 8, "L", i, 0, 1, last, 1))
            for off, k in found:
                msb_bits = gamma_bits((off - 1) // 128 + 1)
                for l in _lengths(k, 2):
                    put(mat, i + l, (cost + PENALTY + 1 + msb_bits + 8 + gamma_bits(l - 1) - 1, "N", i,
                                     off, l, off, 0))
    # walk back
    end = lit[n] if (mat[n] is None or (lit[n] is not None and lit[n][0] <= mat[n][0])) else mat[n]
    steps = []
    node, i = end, n
    while i > 0:
        cost, kind, frm, off, l, last, run = node
        if kind == "L":
            # a run of literals: walk to where it started
            start = i - run
            steps.append(("L", start, run))
            i = start
            # the node before the run is the one the first literal came from
            node = _node_before_run(lit, mat, data, i, node)
            if i == 0:
                break
            continue
        steps.append((kind, frm, off if kind == "N" else last, l))
        i = frm
        node = _from(lit, mat, frm, node)
    steps.reverse()
    return _emit(data, steps)


def _from(lit, mat, i, node):
    """the node at i that the step ending in node came from"""
    kind = node[1]
    if kind == "R":
        return lit[i]                   # a copy from the last offset follows literals
    # a new offset: from literals or a copy, whichever made node
    cost = node[0]
    l = node[4]
    off = node[3]
    extra = PENALTY + 1 + gamma_bits((off - 1) // 128 + 1) + 8 + gamma_bits(l - 1) - 1
    for cand in (lit[i], mat[i]):
        if cand is not None and cand[0] + extra == cost:
            return cand
    return lit[i] if lit[i] is not None else mat[i]


def _node_before_run(lit, mat, data, start, node):
    if start == 0:
        return None
    # the literal run started after a copy (mat[start]); literals never follow literals
    return mat[start]


def _emit(data, steps):
    w = _Bits()
    first = True
    after = None                        # 'L' or 'M'
    for st in steps:
        if st[0] == "L":
            _, start, run = st
            if not first:
                w.bit(0)                # after a copy: literals
            w.gamma(run)
            for b in data[start:start + run]:
                w.byte(b)
            after = "L"
        elif st[0] == "R":
            _, frm, off, l = st
            w.bit(0)                    # after literals: the last offset
            w.gamma(l)
            after = "M"
        else:
            _, frm, off, l = st
            w.bit(1)
            w.gamma((off - 1) // 128 + 1, invert=True)
            w.byte(((127 - (off - 1) % 128) << 1) | (1 if l - 1 == 1 else 0))
            if l - 1 > 1:
                w.gamma(l - 1, skip_first=True)
            after = "M"
        first = False
    w.bit(1)                            # the end: a new offset of 256
    w.gamma(256, invert=True)
    return bytes(w.out)


def decompress(src, trace=None):
    """unpack; trace(out_len, in_pos) is called before each input byte is read"""
    src = bytes(src)
    out = bytearray()
    state = {"i": 0, "mask": 0, "byte": 0}

    def rbyte():
        if trace:
            trace(len(out), state["i"])
        b = src[state["i"]]
        state["i"] += 1
        return b

    def bit():
        if not state["mask"]:
            state["byte"] = rbyte()
            state["mask"] = 0x80
        b = 1 if state["byte"] & state["mask"] else 0
        state["mask"] >>= 1
        return b

    def gamma(v=1, invert=False):
        while not bit():
            v = v << 1 | (bit() ^ (1 if invert else 0))
        return v

    last = 1
    while True:
        n = gamma()                     # literals
        for _ in range(n):
            out.append(rbyte())
        if not bit():
            n = gamma()                 # the last offset
            for _ in range(n):
                out.append(out[-last])
            if not bit():
                continue
        while True:                     # a new offset
            g = gamma(invert=True)
            if g == 256:
                return bytes(out)
            lo = rbyte()
            last = (g - 1) * 128 + (127 - (lo >> 1)) + 1
            if lo & 1:
                n = 2
            else:
                n = 1
                n = n << 1 | bit()
                n = gamma(n) + 1
            for _ in range(n):
                out.append(out[-last])
            if not bit():
                break


# measured in openMSX (NMS 8250 and its floppy, MSX-DOS 2): reading a byte,
# unpacking a piece, copying a byte (seconds)
READ_S = 1 / 11000
PIECE_S = 0.00025
BYTE_S = 0.000006


def faster(packed, size, piece_s=PIECE_S):
    """packed data of size bytes: read and unpacked sooner than size bytes
    read as they are, on an MSX2 floppy? piece_s: what unpacking a piece
    costs (pictures; about 0.00014 for the code of DEOS.SYS, measured)"""
    return len(packed) * READ_S + pieces(packed) * piece_s + size * BYTE_S < size * READ_S


def pieces(packed):
    """how many pieces (literals and copies) the packed data has: unpacking
    costs about a quarter of a millisecond each on an MSX2"""
    n = [0]
    _count(packed, n)
    return n[0]


def _count(src, n):
    st = {"i": 0, "mask": 0, "byte": 0}

    def rbyte():
        b = src[st["i"]]
        st["i"] += 1
        return b

    def bit():
        if not st["mask"]:
            st["byte"] = rbyte()
            st["mask"] = 0x80
        b = 1 if st["byte"] & st["mask"] else 0
        st["mask"] >>= 1
        return b

    def gamma(v=1, invert=False):
        while not bit():
            v = v << 1 | (bit() ^ (1 if invert else 0))
        return v

    while True:
        k = gamma()
        st["i"] += k
        n[0] += 1
        if not bit():
            gamma()
            n[0] += 1
            if not bit():
                continue
        while True:
            if gamma(invert=True) == 256:
                return
            if not rbyte() & 1:
                gamma(2 | bit())
            n[0] += 1
            if not bit():
                break


def in_place_ok(packed, size, room):
    """unpacking packed (placed at the end of room bytes) into the start of
    the same room bytes, size bytes out: safe?"""
    start = room - len(packed)
    if start < size - len(packed) or start < 0:
        pass
    ok = [True]

    def trace(out_len, in_pos):
        if out_len > start + in_pos:
            ok[0] = False
    decompress(packed, trace)
    # the last bytes written may not go past where the input ends (room)
    return ok[0] and size <= room


def main(argv):
    if len(argv) == 4 and argv[1] == "-d":
        out = decompress(open(argv[2], "rb").read())
        open(argv[3], "wb").write(out)
        return
    if len(argv) != 3:
        sys.exit(__doc__)
    data = open(argv[1], "rb").read()
    packed = compress(data)
    if decompress(packed) != data:
        sys.exit("zx0.py: the packed data does not unpack right")
    open(argv[2], "wb").write(packed)
    print(f"zx0.py: {len(data)} -> {len(packed)} bytes")


if __name__ == "__main__":
    main(sys.argv)
