# DeOSmsx SDK

Write applications for **DeOSmsx**, a graphical desktop operating system for MSX2 (in the
manner of GEOS and the Amiga Workbench).
- **The desktop:** windows, menus, icons, drag and drop, a Trash, a RAM disk, a file manager,
  a text editor with a clipboard and a Markdown reader.
- **Under it:** it runs on MSX-DOS 2 or Nextor, in SCREEN 6 (512×212, 4 colours).

Applications are `.DXA` files written in C with [SDCC](https://sdcc.sourceforge.net/).
DeOSmsx loads them, gives each its own memory segment and sends it events (draw, click, key,
timer). They draw with the API of DeOSmsx: windows, text, dialogs, files, the network.

**Try it in your browser:** [DeOSmsx in WebMSX](https://webmsx.org/?MACHINE=MSX2E&PRESETS=HARDDISKC,RAM512&MOUSE_MODE=1&DISKA_URL=https://raw.githubusercontent.com/giovannipozzobon/DeOSmsx-SDK/main/webmsx/DEOSMSX.DSK)
(a European MSX2 with Nextor and 512 KB of memory; click the emulator's screen to use the
mouse). The disk is [webmsx/DEOSMSX.DSK](webmsx/DEOSMSX.DSK): see [webmsx/README.md](webmsx/README.md).

This repository has everything needed to build them:

```
include/deos.h      the SDK: types, events, keys, colours, flags
include/deosapi.h   the API functions (a jump table at 0103h of DEOS.COM)
include/fpick.h     the file chooser (Open, Save as), built into an application
src/dxa_crt0.s      the header and start-up of an application
src/fpick.c         the file chooser's code
tools/ihx2com.py    SDCC's output -> .DXA (and a check of the memory limits)
tools/run.sh        DeOSmsx in openMSX
tools/img2msx.py    a JPG, PNG... picture -> .SC5/.SC6/.SC7/.SC8 for the Picture Viewer,
                    .SB5/.SB7/.SB8 (larger than the screen), WALL.SC6 (a wallpaper)
tools/zx0.py        ZX0 compressor (for d_unzx0) and the compressed pictures of img2msx.py
docs/API.md         the reference: memory, events, every function
examples/hello/     a window, drawing, clicks, keys, a timer
examples/dirlist/   a folder as a list: d_dir, d_open, d_fop, the File menu
examples/pick/      the file chooser (fpick): pick a file, see its size, open it
examples/form/      ready-made controls (d_ctl): a field, check boxes, radio buttons, a list, buttons
bin/                DeOSmsx itself, ready to run (see "Licences")
webmsx/             a disk that boots DeOSmsx, for WebMSX or openMSX
Makefile
```

The source of DeOSmsx is not part of the SDK and is not needed. An application does not link
any DeOSmsx code: it calls the functions through the jump table.

## What you need

- **SDCC** 4.2 or later (tested with 4.6.0), with `sdasz80`. **Python 3** and **make**.
- **To try things in the emulator:** [openMSX](https://openmsx.org/) (tested with 22.0). In
  `~/.openmsx/share/systemroms` it needs the ROMs of an MSX2 machine (the default is the
  Philips NMS 8250; set `MACHINE` for another) and `Nextor-2.1.1.SunriseIDE.ROM`
  ([Nextor releases](https://github.com/Konamiman/Nextor/releases)).
- **The system files of the boot disk:** `COMMAND2.COM` and `NEXTOR.SYS` (or `MSXDOS2.SYS`),
  copied into a folder `dos/` here, or `make disk DOS=...`. They are not in this repository.

## Quick start

```sh
make                    # build/HELLO.DXA, build/DIRLIST.DXA
make disk               # build/disk: DeOSmsx + the applications + dos/
make run                # openMSX: type DEOS, open Disk C:, double-click HELLO.DXA
```

`tools/run.sh --shot 20 shot.png` starts it without a window, types `DEOS` and saves a
screenshot 20 seconds later.

## Your application

Make a folder `apps/<name>/` (at most 8 letters: the file is `<NAME>.DXA`) with your `.c`
files and run `make`. The smallest application:

```c
#include "deos.h"

const dxa_info_t dxa_info = { 0, "Mine" };
static uint8_t win;

void dxa_init(void)
{
    win = d_win_open(100, 60, WIN_W(160), WIN_H(40), "Mine");
}

void dxa_event(void)
{
    if (EV.type == EV_DRAW) {
        d_fill(EV.x, EV.y, 160, 40, C_WHITE);
        d_text(EV.x + 8, EV.y + 16, "It works.", C_BLACK);
    }
}
```

The rules, in short (all of them in [docs/API.md](docs/API.md)):
- **Draw only on `EV_DRAW`.** On other events change your data and call `d_win_redraw`.
- **Memory:** code and constants up to 12 KB (`8000h–AFFFh`), variables up to 4 KB
  (`B000h–BFFFh`); the rest after the code (`dxa_free`) is yours. `make` says how much is left.
  From DeOSmsx 0.24 (API 16) the variables may start higher and the code go up to there, and
  part of the code may live in the `d_mem` segment (`docs/API.md`, "Code in the second segment").
- **Ending:** the application ends when its last window closes, or with `d_exit()`.
- **Opening files:** to have it open a type of file, write it in `apps/<name>/TYPES`
  (`LOG:TEXT`, see [docs/API.md](docs/API.md), 5): `make` puts it into the `.DXA`; it gets the
  file with `d_arg`.
- **Its icon:** draw it in `apps/<name>/<NAME>.DXI`, a text file of 16 lines of 32 characters:
  `make` puts it into the `.DXA` (see [docs/API.md](docs/API.md), 5b; `examples/hello/HELLO.DXI`).
- **Its help:** write it in Markdown in `<NAME>.DXH`, next to the `.DXA`: *Help* or F1 opens it
  in the Markdown reader (DeOSmsx 0.26; [docs/API.md](docs/API.md), 5c;
  `examples/hello/HELLO.DXH`).

## Pictures for the Picture Viewer

The Picture Viewer of DeOSmsx (`PICVIEW.DXA`) shows MSX2 pictures on the whole screen: a double
click on a `.SC5`, `.SC6`, `.SC7` or `.SC8` file opens it; the right arrow (or SPACE) shows the
next picture of the folder (in the order of their names), the left arrow the one before, ESC or
a click goes back to the desktop. From DeOSmsx 0.21: `S` starts a slide show, a picture every
5 seconds (`S` again stops it), `R` the same in random order, `1`–`9` a picture every 1–9
seconds; a picture saved without its palette takes the one of `NAME.PL5` (`.PL6`, `.PL7`) next to
it, 32 bytes as they are or saved with BSAVE. From DeOSmsx 0.22, `W` shows the picture in a window of the
desktop, in its 4 colours (dithered), with scroll bars; RETURN goes back to the whole screen, `Q`
closes it. From DeOSmsx 0.27 the window has buttons (before, next, Open..., Whole screen,
Options...), a click on the picture shows the next one, and `O` opens the options (the seconds of
the slide show, 1–250, random order, open in the window), kept in `PICVIEW.CFG`; an icon `.DXI`
chosen with Open... is shown four times as large. `tools/img2msx.py` makes these files from an ordinary picture (JPG, PNG, GIF, BMP:
whatever [Pillow](https://python-pillow.org/) reads).

**Once:** install Pillow.

```sh
python3 -m pip install pillow
```

**Then:**

```sh
python3 tools/img2msx.py photo.jpg                       # PHOTO.SC8
python3 tools/img2msx.py photo.jpg -m 7 -o HOLIDAY.SC7   # SCREEN 7, its name
python3 tools/img2msx.py logo.png -m 5 --no-dither       # flat colours, no dots
python3 tools/img2msx.py photo.jpg --preview look.png    # also a PNG to check on the PC
python3 tools/img2msx.py logo.png -m 5 --zx0             # LOGO.SZ5, compressed
python3 tools/img2msx.py PHOTO.SC8 --zx0                 # an existing BSAVE file -> PHOTO.SZ8
```

| Option | |
|---|---|
| `-m 8` (default) | SCREEN 8: 256 × 212, 256 fixed colours. Usually the best for photos (54 KB) |
| `-m 7` | SCREEN 7: 512 × 212, 16 colours chosen for the picture: sharper, fewer colours (63 KB) |
| `-m 5` | SCREEN 5: 256 × 212, 16 colours chosen for the picture: the smallest file (30 KB), the quickest to show |
| `-m 6` | SCREEN 6: 512 × 212, 4 colours: for drawings with few colours |
| `--fill` | cut the picture to fill the screen (the default keeps all of it, with black bars) |
| `--stretch` | stretch it to the screen |
| `--no-dither` | no dithering: better for drawings and logos with flat colours |
| `-o NAME.SC8` | the name of the file (the default: the picture's name in 8.3 capitals) |
| `--zx0` | a compressed picture `NAME.SZ5`–`NAME.SZ8` (DeOSmsx 0.19 or later): a block is compressed only when it then loads faster |
| `--preview file.png` | a 512 × 424 PNG that shows how it will look on the MSX |

Copy the file to the MSX disk, any folder: `PICVIEW.DXA`, next to `DEOS.COM`,
says the extensions to DeOSmsx. The name must be MSX-DOS 8.3 (up to 8 letters or
digits, a dot, the extension): `img2msx.py` says so when it is not. Into a disk image for
openMSX or WebMSX: `mcopy -i disk.dsk PHOTO.SC8 ::/` (mtools); for the emulator of this SDK,
copy it into `build/disk/` after `make disk`.
The files are the same as BASIC's `BSAVE "NAME.SC8",0,&HD3FF,S` writes, so they also load in
BASIC: `SCREEN 8: BLOAD "PHOTO.SC8",S`, or for SCREEN 5 and 7 `BLOAD "NAME.SC7",S:COLOR=RESTORE`
for the palette.

On the floppy of an NMS 8250 a picture takes about 6 s (SCREEN 5) to 10 s (SCREEN 7) to load:
nearly all of it is reading the disk. A compressed `.SZ?` file (`--zx0`) loads faster: drawings
with flat colours in about half the time (4–5 s), photos a little faster (the dots of dithering
compress badly). Compressed files need DeOSmsx 0.19 and do not load in BASIC.

### Pictures larger than the screen

From DeOSmsx 0.28 the Large Picture Viewer (`BIGVIEW.DXA`, next to `DEOS.COM`) shows pictures
larger than the screen on the whole screen: up and down move half a screen, left and right a
screen across, HOME goes back to the top left corner, ESC or a click to the desktop. `--big`
keeps the size of the picture (`--size WxH` scales it first):

```sh
python3 tools/img2msx.py map.png -m 5 --big              # MAP.SB5: SCREEN 5, 16 colours
python3 tools/img2msx.py map.png -m 7 --big --size 400x300 -o MAP.SB7
```

In SCREEN 7 each pixel of the picture is two pixels of the screen across (the pixels of
SCREEN 7 are half as wide). The width is filled up to whole screens (256 pixels in SCREEN 5
and 8, 512 in SCREEN 7) and the height to at least 212 lines, in black. A 700 × 500 picture
is 192 KB in SCREEN 5 and 384 KB in SCREEN 7 or 8: mind the 720 KB of a floppy. On the floppy
half a screen takes a few seconds: the half that stays is moved in the video memory, only the
new half is read.

### A wallpaper

From DeOSmsx 0.28 *Settings > Wallpaper* shows `WALL.SC6`, next to `DEOS.COM`, as the desktop.
`bin/WALL.SC6` is an example (a sun over hills): copy it next to `DEOS.COM`. Without the file
DeOSmsx says "WALL.SC6 is missing" on the task bar and keeps the plain desktop. Your own picture:

```sh
python3 tools/img2msx.py beach.jpg -m 6 --fill -o WALL.SC6
```

The picture is shown in the 4 colours of the desktop theme (SCREEN 6 has 4), so choose a
theme that suits it, or make your own with *Settings > Colours*. Only the first 200 lines are
used (the task bar is under them). With a wallpaper DeOSmsx draws straight on the screen
(windows may be seen half drawn for a moment) instead of off screen.

## On a real MSX

- **What it needs:** an MSX2 with MSX-DOS 2 or Nextor. With 128 KB of RAM one application runs
  at a time (DeOSmsx 0.17.1 or later) and the system is slower, because its modules are read
  from the disk more often; with a memory mapper expansion (Mega-Mapper, PicoVerse...) two
  applications run together and everything stays in memory.
- **Installing:** copy `bin/DEOS.COM`, `bin/DEOS.SYS`, `bin/*.DXA`, `bin/*.DXH`, `bin/TYPES.CFG`,
  `bin/LICENSE.txt` (it becomes `LICENSE.TXT` on the MSX disk) and your `.DXA` (and `.DXH`) files into the
  same folder of the disk. *DeOS > About* points to `LICENSE.TXT` next to `DEOS.COM`, and the
  licence asks that it goes with the binaries.
  `DEOS.COM` and `DEOS.SYS` go together: since 0.10 DeOSmsx refuses a `DEOS.SYS` of another
  version (*"DEOS.SYS is of another version than DEOS.COM"*).
- **Starting:** type `DEOS` there. *DeOS > Quit to MSX-DOS* goes back.
- **Italian:** copy `bin/LANGIT.CFG` next to `DEOS.COM` and choose *Settings > Language:
  Italiano* (DeOSmsx 0.28): menus, dialogs, Settings, the desktop and the applications change at
  once. Another language: a text file `LANGxx.CFG` (`xx` = the language code) with lines
  `English text=translation`, `#` for a comment, at most 63 characters a translation and 13 823
  bytes a file (see `LANGIT.CFG`; no accents, the font is ASCII). It needs a free memory
  segment: with 128 KB DeOSmsx stays in English.
- **Games:** `MINES.DXA` (Mines) is in `bin/` too.
- **Tools (DeOSmsx 0.32):** `SYSINFO.DXA` (About this MSX: processor, VDP, memory, DOS, drives),
  `DISKS.DXA` (mounts `.DSK` images with a double click on Nextor 2.1, makes and copies them,
  partitions) and `CHART.DXA` (the charts of DeXCEL, CTRL+P) are in `bin/` too.
- **Desktop keys (DeOSmsx 0.33):** TAB brings the next window to the front (CTRL+TAB with an
  application on top), BS goes up one folder in a disk window; *File > Open as text* and
  *Quick view* for a selected file.
- **Mouse:** a mouse in port 1 or 2, a joystick, or the cursor keys.

## Versions

`bin/VERSION` is the version of DeOSmsx in `bin/`; `API_VERSION` in `include/deos.h` the API.
The API only grows, so applications built with an older SDK keep working on a newer DeOSmsx.
An application built with this SDK needs DeOSmsx 0.28 or later. The history is in
[docs/API.md](docs/API.md#6-versions).

## Licences

- **The SDK** (everything in this repository except `bin/` and `webmsx/`) is under the **MIT licence**:
  see [LICENSE](LICENSE). Use it, change it, and distribute what you build with it, under any
  licence you like.
- **The DeOSmsx binaries in `bin/`** are free to use and to redistribute unmodified, at no
  cost. Their source code is not included: see [bin/LICENSE.txt](bin/LICENSE.txt).
- **The disk in `webmsx/`** holds the same binaries (under `LICENSE.TXT`) and the boot files
  of [Nextor](https://github.com/Konamiman/Nextor) 2.1 (`NEXTOR.SYS`, `COMMAND2.COM`), by
  Konamiman, under the Nextor licence (`NEXTOR.TXT` on the disk): free to redistribute,
  not for commercial use.

Copyright (c) 2026 Giovanni Pozzobon (Jobond).
