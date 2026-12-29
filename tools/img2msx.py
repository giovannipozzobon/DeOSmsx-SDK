#!/usr/bin/env python3
"""img2msx.py -- a picture (JPG, PNG, GIF, BMP...) to an MSX2 picture file
for the Picture Viewer of DeOSmsx (PICVIEW.DXA), or for BASIC's
BLOAD "NAME.SC8",S.

    python3 tools/img2msx.py photo.jpg                 -> PHOTO.SC8
    python3 tools/img2msx.py photo.jpg -m 7 -o CAT.SC7
    python3 tools/img2msx.py logo.png -m 5 --fill --preview logo-msx.png
    python3 tools/img2msx.py photo.jpg -m 7 --zx0         -> PHOTO.SZ7
    python3 tools/img2msx.py OLD.SC5 --zx0                -> OLD.SZ5
    python3 tools/img2msx.py map.png -m 5 --big           -> MAP.SB5

Modes (-m):
    5   SCREEN 5, 256 x 212, 16 colours of 512: a palette made for the picture
    6   SCREEN 6, 512 x 212,  4 colours of 512 (pixels half as wide)
    7   SCREEN 7, 512 x 212, 16 colours of 512 (pixels half as wide)
    8   SCREEN 8, 256 x 212, 256 fixed colours (3 bits red and green, 2 blue)
        the default: usually the best for photos

The picture is scaled to the screen keeping its proportions, with black
bars (--fit, the default), or cut to fill it (--fill), or stretched
(--stretch). Floyd-Steinberg dithering is on; --no-dither turns it off
(better for drawings with flat colours).

The file is what BSAVE "NAME",0,end,S writes: a 7-byte header (FEh, start
0000h, end, run address 0000h) and the video memory: the picture, and for
SCREEN 5, 6, 7 the palette (at 7680h, or FA80h in SCREEN 7), so the Picture
Viewer and COLOR=RESTORE in BASIC show its colours.

With --zx0 the file is compressed (.SZ5-.SZ8, DeOSmsx 0.19 or later): the
Picture Viewer reads less from the disk, often a third or less of a BSAVE
file. BASIC cannot load it. The format: "ZP1" and the SCREEN (5-8), then
blocks: VRAM address, length (at most 16128), packed length (2 bytes each,
little endian), the packed bytes (ZX0, tools/zx0.py; stored as they are
when the packed length is the length); a block of length 0 ends. A block
is packed only when that loads faster: unpacking a photo with dithering
(many short pieces) can take longer than reading it, so such a block is
stored as it is and the file is never slower than a BSAVE one. Drawings
and flat colours load two or three times faster. An
existing BSAVE picture (.SC5-.SC8, .GE5) can be given instead of an image:
--zx0 compresses it as it is.

With --big (DeOSmsx 0.28 or later) the picture keeps its size, larger than
the screen, for the Large Picture Viewer (BIGVIEW.DXA), which scrolls it
(.SB5, .SB7, .SB8; --size WxH scales it first). In SCREEN 7 each pixel of
the picture is two pixels of the screen across. The width is filled up to
whole screens (strips of 256 pixels in SCREEN 5 and 8, 512 in SCREEN 7)
and the height to at least 212 lines, in black. The format: "DXB" and the
SCREEN, width, height and strips (2 bytes each, little endian), 6 bytes of
0, the palette (32 bytes as in the VRAM; 0 in SCREEN 8), then the strips
one after the other, each a line after the other (128 bytes a line in
SCREEN 5, 256 in SCREEN 7 and 8).

Needs Python 3 and Pillow (pip install pillow). MIT licence, as the SDK.
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zx0  # noqa: E402

try:
    from PIL import Image
except ImportError:
    sys.exit("img2msx: Pillow is needed: pip install pillow")

H = 212
# mode: width, bits a pixel, end of the file (BSAVE), palette address (None: none)
MODES = {
    5: (256, 4, 0x769F, 0x7680),
    6: (512, 2, 0x769F, 0x7680),
    7: (512, 4, 0xFA9F, 0xFA80),
    8: (256, 8, 0xD3FF, None),
}
EXT = {5: "SC5", 6: "SC6", 7: "SC7", 8: "SC8"}
ROOM = 16384                    # the second segment of the Picture Viewer
BLOCK = ROOM - 256              # a block unpacked in place needs a little room more


def packed(mode, vram):
    """the compressed file (.SZ5-.SZ8) of a picture: vram from VRAM 0000h"""
    out = bytearray(b"ZP1" + bytes([mode]))
    for at in range(0, len(vram), BLOCK):
        part = vram[at:at + BLOCK]
        p = zx0.compress(part)
        if zx0.decompress(p) != part:
            sys.exit("img2msx: ZX0 does not unpack right")
        # packed only when that loads faster (zx0.faster: measured times)
        if not zx0.faster(p, len(part)) or not zx0.in_place_ok(p, len(part), ROOM):
            p = part                    # stored as it is: as fast as a BSAVE file
        out += at.to_bytes(2, "little") + len(part).to_bytes(2, "little")
        out += len(p).to_bytes(2, "little") + p
    return bytes(out + bytes(6))


def to8(v3):
    """a 0-7 level of the V9938 to 0-255"""
    return (v3 * 255 + 3) // 7


def to3(v8):
    """0-255 to the nearest 0-7 level"""
    return (v8 * 7 + 127) // 255


def place(img, mode, how):
    """the picture as it will be shown (width x 212 pixels, RGB), the picture
    alone (scaled) and whether there are black bars around it"""
    width = MODES[mode][0]
    wide = width == 512                 # SCREEN 6 and 7: pixels half as wide
    box_w = width // 2 if wide else width   # the screen in square pixels
    sw, sh = img.size
    if how == "stretch":
        nw, nh = box_w, H
    else:
        pick = min if how == "fit" else max
        scale = pick(box_w / sw, H / sh)
        nw, nh = max(1, round(sw * scale)), max(1, round(sh * scale))
    xs = 2 if wide else 1
    scaled = img.resize((nw * xs, nh), Image.LANCZOS)
    out = Image.new("RGB", (width, H), (0, 0, 0))
    out.paste(scaled, ((width - nw * xs) // 2, (H - nh) // 2))
    return out, scaled, nw < box_w or nh < H


def palette_for(img, n, black):
    """n colours of the 512 of the V9938 for img: (r, g, b) 0-7, the darkest
    first; black: one of them is black (the bars around the picture)"""
    k = n - 1 if black else n
    q = img.quantize(colors=k, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    flat = q.getpalette()[:3 * k]
    cols = {tuple(to3(v) for v in flat[i:i + 3]) for i in range(0, len(flat), 3)}
    if black:
        cols.add((0, 0, 0))
    cols = sorted(cols, key=lambda c: (2 * c[0] + 4 * c[1] + c[2], c))
    while len(cols) < n:
        cols.append(cols[0])            # fewer colours in the picture: repeat one
    return cols[:n]


def sc8_colours():
    """the 256 colours of SCREEN 8: the byte is GGGRRRBB"""
    blue = (0, 2, 5, 7)                 # 2 bits of blue as the V9938 shows them
    return [((i >> 2) & 7, i >> 5, blue[i & 3]) for i in range(256)]


def map_to(img, cols, dither):
    """the index of the nearest colour of cols for each pixel"""
    pal = []
    for c in cols:
        pal += [to8(v) for v in c]
    pal += pal[:3] * (256 - len(cols))  # the unused entries: the first colour
    p = Image.new("P", (1, 1))
    p.putpalette(pal)
    q = img.quantize(palette=p, dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
    n = len(cols)
    data = q.get_flattened_data() if hasattr(q, "get_flattened_data") else q.getdata()
    return [i if i < n else 0 for i in data]


def pack(pixels, width, bits, lines=H):
    """the pixels to bytes, the leftmost pixel in the high bits"""
    per = 8 // bits
    out = bytearray()
    for y in range(lines):
        row = pixels[y * width:(y + 1) * width]
        for x in range(0, width, per):
            b = 0
            for k in range(per):
                b = (b << bits) | row[x + k]
            out.append(b)
    return out


def preview(path, pixels, cols, width):
    """a PNG of 512 x 424 that looks like the MSX screen"""
    img = Image.new("RGB", (width, H))
    img.putdata([tuple(to8(v) for v in cols[i]) for i in pixels])
    img.resize((512, 2 * H), Image.NEAREST).save(path)


def big(a):
    """--big: the picture at its size, in strips a screen wide (BIGVIEW.DXA)"""
    mode = a.mode
    if mode == 6:
        sys.exit("img2msx: --big is for SCREEN 5, 7 or 8")
    sw, bits = MODES[mode][0], MODES[mode][1]
    img = Image.open(a.image).convert("RGB")
    if a.size:
        m = re.fullmatch(r"(\d+)[xX](\d+)", a.size)
        if not m:
            sys.exit("img2msx: --size WIDTHxHEIGHT, e.g. --size 800x600")
        img = img.resize((int(m.group(1)), int(m.group(2))), Image.LANCZOS)
    w, h = img.size
    if mode == 7:                       # pixels half as wide
        img = img.resize((w * 2, h), Image.LANCZOS)
        w *= 2
    strips = -(-w // sw)
    lines = max(h, H)
    if strips * lines * sw * bits // 8 > 4 * 1024 * 1024:
        sys.exit("img2msx: too large (more than 4 MB): --size makes it smaller")
    canvas = Image.new("RGB", (strips * sw, lines), (0, 0, 0))
    canvas.paste(img, (0, 0))
    bars = strips * sw > w or lines > h
    cols = sc8_colours() if mode == 8 else palette_for(img, 1 << bits, bars)
    pixels = map_to(canvas, cols, not a.no_dither)
    head = bytearray(b"DXB" + bytes([mode]))
    for v in (strips * sw, lines, strips):
        head += v.to_bytes(2, "little")
    head += bytes(6)
    pal = bytearray()
    if mode != 8:
        for r, g_, b in (cols + [(0, 0, 0)] * 16)[:16]:
            pal += bytes([(r << 4) | b, g_])
    head += pal + bytes(32 - len(pal))
    data = bytearray(head)
    cw = strips * sw
    for s in range(strips):
        strip = []
        for y in range(lines):
            strip += pixels[y * cw + s * sw:y * cw + (s + 1) * sw]
        data += pack(strip, sw, bits, lines)
    out = a.output or msx_name(a.image, mode)[:-3] + "SB" + str(mode)
    with open(out, "wb") as f:
        f.write(data)
    if a.preview:
        p = Image.new("RGB", (cw, lines))
        p.putdata([tuple(to8(v) for v in cols[i]) for i in pixels])
        p.resize((cw if mode != 7 else cw // 2, lines), Image.NEAREST).save(a.preview)
    print(f"img2msx: {out}: SCREEN {mode}, {strips} strips of {sw} x {lines}, {len(data)} bytes")


def msx_name(src, mode):
    stem = re.sub(r"[^A-Z0-9_]", "", os.path.splitext(os.path.basename(src))[0].upper())
    return (stem[:8] or "PICTURE") + "." + EXT[mode]


def main():
    ap = argparse.ArgumentParser(description="a picture to an MSX2 BSAVE picture for DeOSmsx's Picture Viewer")
    ap.add_argument("image", help="the picture: JPG, PNG, GIF, BMP... (whatever Pillow reads)")
    ap.add_argument("-m", "--mode", type=int, choices=sorted(MODES), default=8,
                    help="SCREEN 5, 6, 7 or 8 (default 8)")
    ap.add_argument("-o", "--output", help="the MSX file (default: the name in 8.3, e.g. PHOTO.SC8)")
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--fill", action="store_const", dest="how", const="fill",
                   help="cut the picture to fill the screen")
    g.add_argument("--stretch", action="store_const", dest="how", const="stretch",
                   help="stretch the picture to the screen")
    ap.add_argument("--no-dither", action="store_true", help="no dithering (flat colours)")
    ap.add_argument("--preview", metavar="PNG", help="also a PNG that shows how it will look")
    ap.add_argument("-z", "--zx0", action="store_true",
                    help="compressed (.SZ5-.SZ8): faster to load, for the Picture Viewer only")
    ap.add_argument("--big", action="store_true",
                    help="larger than the screen (.SB5, .SB7, .SB8), for the Large Picture Viewer")
    ap.add_argument("--size", metavar="WxH", help="with --big: scale the picture to W x H pixels first")
    a = ap.parse_args()
    if a.big:
        if a.zx0 or a.how:
            sys.exit("img2msx: --big keeps the size: no --zx0, --fill or --stretch")
        big(a)
        return

    raw = open(a.image, "rb").read()
    ext = os.path.splitext(a.image)[1].upper()
    if raw[:1] == b"\xFE" and ext in (".SC5", ".SC6", ".SC7", ".SC8", ".GE5"):
        # a BSAVE picture already: compressed as it is
        if not a.zx0:
            sys.exit("img2msx: this is an MSX picture already: --zx0 compresses it")
        mode = 5 if ext == ".GE5" else int(ext[3])
        start = raw[1] | raw[2] << 8
        if start:
            sys.exit("img2msx: a BSAVE picture that starts at 0000h is needed")
        out = a.output or (os.path.splitext(os.path.basename(a.image))[0][:8].upper() + ".SZ" + str(mode))
        data = packed(mode, raw[7:])
        with open(out, "wb") as f:
            f.write(data)
        print(f"img2msx: {out}: SCREEN {mode}, {len(raw)} -> {len(data)} bytes")
        return

    mode = a.mode
    width, bits, end, pal_at = MODES[mode]
    img, alone, bars = place(Image.open(a.image).convert("RGB"), mode, a.how or "fit")

    cols = sc8_colours() if mode == 8 else palette_for(alone, 1 << bits, bars)
    pixels = map_to(img, cols, not a.no_dither)
    vram = pack(pixels, width, bits)

    if pal_at is not None:
        pal = bytearray()
        for r, g_, b in (cols + [(0, 0, 0)] * 16)[:16]:
            pal += bytes([(r << 4) | b, g_])
        vram += bytes(pal_at - len(vram)) + pal
    assert len(vram) == end + 1

    out = a.output or msx_name(a.image, mode)
    if a.zx0 and not a.output:
        out = out[:-3] + "SZ" + str(mode)
    head = bytes([0xFE, 0, 0, end & 255, end >> 8, 0, 0])
    data = packed(mode, bytes(vram)) if a.zx0 else head + vram
    with open(out, "wb") as f:
        f.write(data)
    if a.preview:
        preview(a.preview, pixels, cols, width)
    base = os.path.basename(out)
    if not re.fullmatch(r"[A-Za-z0-9_$&#%'()@^{}~!-]{1,8}\.[A-Za-z0-9]{3}", base):
        print(f"img2msx: note: {base} is not an MSX-DOS 8.3 name: rename it on the MSX disk")
    print(f"img2msx: {out}: SCREEN {mode}, {width} x {H}, {len(data)} bytes")


main()
