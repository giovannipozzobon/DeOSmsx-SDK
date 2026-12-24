#!/usr/bin/env python3
"""img2msx.py -- a picture (JPG, PNG, GIF, BMP...) to an MSX2 picture file
for the Picture Viewer of DeOSmsx (PICVIEW.DXA), or for BASIC's
BLOAD "NAME.SC8",S.

    python3 tools/img2msx.py photo.jpg                 -> PHOTO.SC8
    python3 tools/img2msx.py photo.jpg -m 7 -o CAT.SC7
    python3 tools/img2msx.py logo.png -m 5 --fill --preview logo-msx.png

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

Needs Python 3 and Pillow (pip install pillow). MIT licence, as the SDK.
"""
import argparse
import os
import re
import sys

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


def pack(pixels, width, bits):
    """the pixels to bytes, the leftmost pixel in the high bits"""
    per = 8 // bits
    out = bytearray()
    for y in range(H):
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
    a = ap.parse_args()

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
    head = bytes([0xFE, 0, 0, end & 255, end >> 8, 0, 0])
    with open(out, "wb") as f:
        f.write(head + vram)
    if a.preview:
        preview(a.preview, pixels, cols, width)
    base = os.path.basename(out)
    if not re.fullmatch(r"[A-Za-z0-9_$&#%'()@^{}~!-]{1,8}\.[A-Za-z0-9]{3}", base):
        print(f"img2msx: note: {base} is not an MSX-DOS 8.3 name: rename it on the MSX disk")
    print(f"img2msx: {out}: SCREEN {mode}, {width} x {H}, {len(head) + len(vram)} bytes")


main()
