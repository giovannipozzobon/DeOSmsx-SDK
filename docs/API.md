# DeOSmsx application API (API 25, DeOSmsx 0.33.0)

This is the reference for writing DeOSmsx applications (`.DXA` files) in C with SDCC.
The declarations are in [include/deos.h](../include/deos.h) and
[include/deosapi.h](../include/deosapi.h).

## 1. How an application works

- An application is a `.DXA` file next to `DEOS.COM`. DeOSmsx loads it at `8000h` of a 16 KB
  memory-mapper segment of its own. While the application's code runs, that segment is in
  page 2 (`8000h–BFFFh`).
- **Memory:**
  - code and constants go in `8000h–AFFFh` (12 KB, with the 16-byte header);
  - variables go in `B000h–BFFFh` (4 KB);
  - API 16 (DeOSmsx 0.24): DeOSmsx loads all of `8000h–BFFFh`, so a larger application may
    put its variables higher (`--data-loc 0xBE00`, for example) and its code up to there.
    Bytes of the file after that are not loaded: see [Code in the second segment](#code-in-the-second-segment-api-16);
  - the memory from `dxa_free` (the end of the code) up to `AFFFh` is free for the application
    (`DXA_FREE_END`);
  - API 7: `d_mem()` gives it 16 KB more, a second segment at `4000h–7FFFh` (page 1), see
    [The second segment](#the-second-segment-api-7).
- **Pages 0 and 3:** page 0 holds DeOSmsx, and the API jump table at `0103h`. Page 3 holds the
  event block `EV` at `C000h` and the stack. Keep local arrays small; put big buffers in
  variables or in `dxa_free`.
- **Two at a time:** at most two applications run together. On an MSX2 with only 128 KB of
  RAM (DeOSmsx 0.17.1 or later) there is room for one application, without `d_mem`; the
  second one gets "Not enough free memory", and the system modules are loaded from the disk
  more often (slower). A memory expansion gives room for both.
- **What it defines:** an application defines three things. `dxa_init` opens the windows;
  `dxa_event` gets every event.

```c
#include "deos.h"

const dxa_info_t dxa_info = { 0, "Hello" };     /* flags, name */

void dxa_init(void)  { /* open the windows (d_win_open) */ }
void dxa_event(void) { switch (EV.type) { case EV_DRAW: ...; } }
```

- **How it ends:** an application ends when its last window closes (the close box, CTRL+W) or
  when it calls `d_exit()`; its segment is freed.

### Flags (`dxa_info.flags`)

| Flag | Meaning |
|---|---|
| `DXA_DA` | a desk accessory (a small tool) |
| `DXA_TEXT` | it takes typing: while its window is on top, SPACE and the cursor keys are keys, not the pointer (hold CODE to move the pointer) |
| `DXA_FILES` | API 5: *File > Open*, *New folder*, *Rename* and *Move to Trash* come to it as the keys `K_OPEN`, `K_NEWDIR`, `K_RENAME`, `K_TRASH` while its window is on top, and are enabled |
| `DXA_DOC` | API 6: a document editor: *File > Open*, *Save* (and *Save as*, from DeOSmsx 0.9) and *Edit > Cut, Copy, Paste, Select all* come to it as the keys `K_OPEN`, `K_SAVE`, `K_SAVEAS`, `K_CUT`, `K_COPY`, `K_PASTE`, `K_SELALL` while its window is on top, and are enabled |

### The `.DXA` header (made by `src/dxa_crt0.s`)

```
8000h  "DXA1"
8004h  the API version it needs (refused by an older DeOSmsx)
8005h  0
8006h  start: clears the variables, copies the initialised ones, calls dxa_init
8008h  dxa_event
800Ah  dxa_info
```

## 2. Events

`EV` (at `C000h`) describes the event:

```c
typedef struct {
    uint8_t type;               /* EV_xxx */
    uint8_t win;                /* the window */
    int16_t x, y, w, h;
    uint8_t key;
    uint8_t dbl;
    int16_t cx, cy, cw, ch;
} ev_t;
```

| Event | When | Fields |
|---|---|---|
| `EV_DRAW` | part of a window's content must be drawn | `x, y, w, h`: the content, in **screen** coordinates; `cx, cy, cw, ch`: the part to draw (the clipping is already set to it) |
| `EV_CLICK` | a left press in the content | `x, y` **relative** to the content; `dbl` = 1 for a double click |
| `EV_KEY` | a key, while one of its windows is on top | `key`: a character, or `K_xxx` (ESC is not one: it closes menus and dialogs) |
| `EV_CLOSE` | window `win` is closing | save what must be saved |
| `EV_TICK` | its timer (`d_timer`) | `win`: the window given to `d_timer` |

**Draw only on `EV_DRAW`.** To change what a window shows, change your data and call
`d_win_redraw` for the part that changed; DeOSmsx sends the `EV_DRAW` after the event. Draw
only inside `cx, cy, cw, ch` if drawing is slow: the rest is clipped anyway.
When `EV_DRAW` comes, that part is **already white**: DeOSmsx fills it before. Do not fill it
again (a big fill makes the VDP busy, and the next drawing waits for it).
From DeOSmsx 0.15 what you draw on `EV_DRAW` goes to a hidden page of the video memory, and
DeOSmsx copies it to the screen when every window is drawn: the user never sees a half-drawn
window, and you need not do anything for it. Drawing outside `EV_DRAW` goes straight to the screen
(and the next `EV_DRAW` of that part draws over it).

**Keys:**

| Key | Code |
|---|---|
| `K_BS` | 8 |
| `K_TAB` | 9 |
| `K_HOME` | 0Bh |
| `K_CLS` | 0Ch |
| `K_RETURN` | 13 |
| `K_INS` | 12h |
| `K_RIGHT`, `K_LEFT`, `K_UP`, `K_DOWN` | 1Ch–1Fh |
| `K_DEL` | 7Fh |
| `K_ESC` | 1Bh. From API 24 ESC reaches the application in front (to leave what is being typed, to close a window); a menu or a dialog that is open takes it first. Before API 24 only after `d_full` |
| `K_OPEN`, `K_NEWDIR`, `K_RENAME`, `K_TRASH` | `DXA_FILES` only (CTRL+O, N, R, T) |
| `K_OPEN`, `K_SAVE`, `K_SAVEAS`, `K_CUT`, `K_COPY`, `K_PASTE`, `K_SELALL` | `DXA_DOC` only (CTRL+O, S, E, X, C, V, A); the SELECT key also gives `K_CUT`; `K_SAVEAS` comes from DeOSmsx 0.9 |
| `K_UNDO`, `K_FIND`, `K_FINDNEXT`, `K_REPLACE`, `K_DATE` | `DXA_DOC` only, from DeOSmsx 0.27: *Edit > Undo*, *Find...*, *Find next*, *Replace...*, *Date and time* (CTRL+Z, F, G, J, D) |
| `K_REDO` | CTRL+Y (API 23): Redo; it has no menu item, the key reaches the application as typed |

A CTRL+letter that is not the shortcut of an enabled menu item comes to the application as
its control code (1–26). SHIFT is not part of the key: read it from the keyboard matrix of the
BIOS, `!(*(volatile uint8_t *)0xFBEB & 1)` (NEWKEY row 6, bit 0), as Note Pad does to select.


The timer counts frames: 50 a second on a PAL MSX, 60 on an NTSC one. It stops while a menu
or a dialog is open.

## 3. Screen

- **Mode:** SCREEN 6, 512×212, 4 colours: `C_DESK` (grey-blue), `C_BLACK`, `C_WHITE`,
  `C_ORANGE`.
- **Room for windows:** from y = 11 (under the menu bar) to y = 200: from DeOSmsx 0.16 the
  bottom 12 lines are the task bar. A window that would end lower is moved up; the largest
  is `WIN_H(176)` high at y = 12. The user can minimize a window (it leaves the screen, its
  button stays on the task bar: it gets no `EV_DRAW` then) and maximize the windows of the
  system that can be resized.
- **Text:** proportional, 8 pixels high (`TEXT_H`). `d_textwidth` gives the width of a string;
  a row of 10 pixels is comfortable.
- **Window size:** a window of content `w × h` is `WIN_W(w) × WIN_H(h)` (1-pixel frame,
  11-pixel title bar). The menu bar takes the top 12 lines.

## 4. The functions

All functions are ordinary C functions; strings and buffers may be anywhere in the
application's memory. "Error" values are the MSX-DOS 2 error codes unless said otherwise.

### System

| Function | |
|---|---|
| `uint8_t api_version(void)` | the API version of the running DeOSmsx (8 for 0.12) |
| `void d_toast(const char *s)` | API 10: a short message (up to 31 characters) at the right of the task bar for 2–3 seconds, as "Saved": for news that needs no answer |
| `void d_busy(void)` | API 10: the pointer becomes an hourglass until the event ends (DeOSmsx puts the arrow back by itself). Call it before long work: loading a file, making a page |
| `uint8_t d_mem(void)` | API 7: a second segment of 16 KB at `4000h–7FFFh`; 1 = done, 0 = no free segment. See below |
| `void d_unzx0(const void *src, void *dst)` | API 13: unpack data packed with ZX0 (`tools/zx0.py`) from `src` to `dst`. In place too, when the packed data ends where the room ends and `zx0.in_place_ok` says so. About 13–30 KB a second (faster for drawings than for photos) |
| `void d_exit(void)` | end the application after this event |
| `void d_home(char *path)` | the folder of `DEOS.COM`, e.g. `"A:\DEOS\"` (ends with `\`; give 80 bytes) |
| `void d_arg(char *path)` | API 2: the document the application was started with (a double click on a file whose type, in `TYPES.CFG`, names this application), `""` if none (80 bytes) |
| `void d_beep(uint8_t sound)` | API 2: a system sound: `SND_CLICK`, `SND_ALERT`, `SND_ASK`, `SND_TRASH` (silent if sounds are off) |
| `void d_timer(uint8_t win, uint8_t frames)` | API 2: `EV_TICK` for `win` every `frames` frames; 0 stops it |
| `void d_time(dt_t *t)` | API 2: the date and time of the MSX clock |
| `uint8_t d_settime(const dt_t *t)` | API 2: set them; 0 = done |

### Drawing (screen coordinates, inside the clipping of `EV_DRAW`)

| Function | |
|---|---|
| `void d_fill(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t colour)` | a filled rectangle |
| `void d_frame(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t colour)` | a rectangle's outline |
| `void d_hline(int16_t x, int16_t y, int16_t w, uint8_t colour)` | a horizontal line |
| `void d_vline(int16_t x, int16_t y, int16_t h, uint8_t colour)` | a vertical line |
| `void d_xorframe(int16_t x, int16_t y, int16_t w, int16_t h)` | an outline drawn with XOR (drawn twice it goes away) |
| `int16_t d_text(int16_t x, int16_t y, const char *s, uint8_t colour)` | text at x, y (its top); returns the x after it |
| `uint16_t d_textwidth(const char *s)` | the width of s in pixels (with the current style) |
| `void d_style(uint8_t style)` | `TS_BOLD`, `TS_UNDERLINE`, `TS_TIGHT` (1 pixel between letters instead of 2: DeOSmsx 0.14, an older one ignores it), or them together; 0 = plain; set it back to 0 after use |
| `void d_icon(uint8_t icon, int16_t x, int16_t y)` | a 32×16 system icon: `ICON_FLOPPY`, `ICON_HARDDISK`, `ICON_RAMDISK`, `ICON_TRASH`, `ICON_TRASH_FULL`, `ICON_FOLDER`, `ICON_PARENT`, `ICON_FILE`, `ICON_TEXT`, `ICON_PROGRAM`, `ICON_APP`, `ICON_PICTURE` |

### Windows

| Function | |
|---|---|
| `uint8_t d_win_open(int16_t x, int16_t y, int16_t w, int16_t h, const char *title)` | a window (outer size: use `WIN_W`, `WIN_H`), fixed size, white content; its number, `WIN_NONE` if there is no room |
| `void d_win_close(uint8_t win)` | close it (the last one ends the application) |
| `void d_win_title(uint8_t win, const char *title)` | a new title (at most 23 characters) |
| `void d_win_redraw(uint8_t win, int16_t x, int16_t y, int16_t w, int16_t h)` | draw this part of the content again (relative to the content; w or h 0 = all of it) |
| `uint8_t d_win_scroll(uint8_t win, int16_t x, int16_t y, int16_t w, int16_t h, int16_t dy)` | API 8: move the pixels inside `x, y, w, h` (relative to the content) by `dy` (down if > 0) at once, with the VDP; then ask `d_win_redraw` for the rows uncovered. 1 = done; 0 = not moved (the window is not on top, not wholly on the screen there, or something waits to be drawn): draw it all again |

A window opened in `dxa_init` is drawn whole. A window opened later, during an event, is
drawn only where `d_win_redraw` asks: call `d_win_redraw(win, 0, 0, 0, 0)` after opening it.

Scrolling a few lines (API 8): move what is on the screen with `d_win_scroll` and ask for only
the new lines. The damage is one rectangle: two `d_win_redraw` in the same event become the
rectangle around both, so ask for the rest (a scroll bar) in a later event, e.g. on `EV_TICK`.

```c
/* the text moves up one row: the last row is new */
if (d_win_scroll(win, 0, 0, TEXT_W, ROWS * ROW_H, -ROW_H))
    d_win_redraw(win, 0, (ROWS - 1) * ROW_H, TEXT_W, ROW_H);
else
    d_win_redraw(win, 0, 0, 0, 0);
```
Every event names its window in `EV.win`: an application with two windows looks at it first.

### Dialogs (they wait for the user)

| Function | |
|---|---|
| `void d_message(const char *title, const char *text)` | a message with OK |
| `uint8_t d_confirm(const char *title, const char *text)` | Cancel / OK: 1 = OK |
| `uint8_t d_ask(const char *title, const char *text, char *field)` | a name to type (up to 12 characters, `NAME.EXT`), starting with `field`; 1 = OK and `field` holds it (give 16 bytes) |
| `uint8_t d_askline(const char *title, const char *text, char *field)` | API 17: a line of any text (up to 48 characters), starting with `field`; 1 = OK and `field` holds it (give 49 bytes) |
| `dtext_p d_tr(const char *text)` | API 19: `text` (English) in the language chosen in *Settings*, or `text` itself; see "Languages" below |
| `uint16_t d_undo(uint8_t op, void *buf, uint16_t n)` | API 23: the history for Undo and Redo, 8 KB for the application in a segment of the system. `DUNDO_ADD`, `DUNDO_BACK`, `DUNDO_KEEP` put `n` bytes of `buf` on a list (0 = done, `0xFFFF` = no memory); `DUNDO_UNDO`, `DUNDO_REDO` take the last step of a list into `buf` (at most `n` bytes): its length, 0 = none; `DUNDO_CLEAR` empties both. See "Undo and Redo" below |
| `uint16_t d_clip(uint8_t op, void *buf, uint16_t n)` | API 22: the clipboard in memory. `DCLIP_PUT`: `n` bytes of `buf` into it (at most 16 KB), 0 = done. `DCLIP_GET`: at most `n` bytes of it into `buf`: how many (0 = empty), `0xFFFF` = error. `buf` anywhere in `4000h–BFFFh` (also the `d_mem` segment); see "The clipboard" below |

### Files (paths like `"A:\DIR\NAME.EXT"`)

| Function | |
|---|---|
| `uint16_t d_load(const char *path, void *buf, uint16_t max)` | the file (at most `max` bytes) into `buf`: the bytes read, `0xFFFF` = error |
| `uint8_t d_save(const char *path, const void *buf, uint16_t len)` | `len` bytes as the file (made again if it exists): 0 or the error |
| `uint16_t d_read(const char *path, void *buf, uint16_t max, dfile_t *f)` | API 4: part of a file, from `f->pos`; `f->size` comes back with the size of the file. 0 = at the end, `0xFFFF` = error. For files larger than the memory |
| `uint16_t d_dir(const char *folder, dentry_t *buf, uint16_t max)` | API 5: the files and folders of `folder` (`"A:\DIR\"`, ending with `\`) into `buf`, at most `max`: how many, `0xFFFF` = error. Not `.`, `..` and hidden files (API 18: `max \| DDIR_HIDDEN` lists the hidden ones too). API 20: `max \| DDIR_TYPES` lists the folders and only the files whose extension is in `buf->name` on entry (`"DXL CSV"`: up to 3 extensions of 3 letters), so that a small buffer holds what matters. Unsorted |
| `void d_fop(uint8_t op, const char *src, const char *dst)` | API 5: a file operation, see below |
| `void d_open(const char *path)` | API 5: open a file as a double click on the desktop would: with the application of its type (`TYPES.CFG`); a `.DXA` starts; an MSX-DOS program asks first. Done after the event |
| `uint8_t d_fopen(const char *path, dfile_t *f)` | API 12: open a file for reading and keep it open: the number for `d_fread` and `d_fclose` (0 or 1), `0xFF` = it cannot be opened, or two are open already. With `f`: `f->pos` = 0, `f->size` = the size of the file |
| `uint16_t d_fread(uint8_t fd, void *buf, uint16_t max, dfile_t *f)` | API 12: at most `max` bytes of file `fd`: from `f->pos`, which moves on by what was read; with `f` = 0, from where the last read ended. 0 = at the end, `0xFFFF` = error |
| `void d_fclose(uint8_t fd)` | API 12: close it. DeOSmsx closes the files still open when the application ends |

- **`d_read` or `d_fread`?** `d_read` opens and closes the file at every call; `d_fread` keeps
  it open. For a large file read in many pieces `d_fread` is much faster: the Picture Viewer
  shows a SCREEN 7 picture (64 KB) in 9.6 s instead of 15 s. Two files at a time; an open file
  cannot be moved or deleted (MSX-DOS 2: "File is already in use"), so close it when it is no
  longer needed.

```c
typedef struct { uint32_t pos; uint32_t size; } dfile_t;
typedef struct {
    char name[13];              /* "NAME.EXT" */
    uint8_t attr;               /* DA_DIR = a folder; API 18: DA_RO read-only, DA_HIDDEN hidden */
    uint32_t size;
    uint16_t date;              /* year-1980 << 9 | month << 5 | day */
} dentry_t;
```

**`d_fop`.** `src` is a full path, `dst` a folder ending with `\`. Add `DFOP_DIR` to `op` when
`src` is a folder.

| op | What it does |
|---|---|
| `DFOP_COPY` | copy `src` into `dst` (a folder with all it holds) |
| `DFOP_MOVE` | move `src` into `dst` (the same drive) |
| `DFOP_RENAME` | rename `src` (asks the new name) |
| `DFOP_NEWDIR` | a new folder in `dst` (asks its name; `src` is not used) |
| `DFOP_TRASH` | `src` to the Trash |
| `DFOP_DELETE` | delete `src` for ever (asks first) |
| `DFOP_DELETE \| DFOP_NOASK` | API 9: delete `src` for ever without asking: for an application that has asked once for many files (`d_confirm`) |
| `DFOP_DUP` | API 18: a copy of `src` in its own folder (asks the new name; `dst` is not used) |
| `DFOP_DRIVES` | API 24: after a drive came or went (Nextor `_MAPDRV`), the drive icons on the desktop again; the windows of a drive that is not there any more close. `src` and `dst` are `""` |
| `DFOP_ATTR` | API 18: the attributes of `src`: `dst` is `"0"` plus `DA_RO` and/or `DA_HIDDEN` (e.g. `"\x30"` none, `"\x31"` read-only; build it as `c[0] = '0' + bits, c[1] = 0`) |

Many files: call `d_fop` for one, `d_timer(win, 1)`, and the next on the `EV_TICK`, one per
event: each call replaces the operation before it if the event has not ended.

The operation is **not** done during the call. DeOSmsx does it right after the event, as it
does a drop on the desktop, with its own dialogs (questions, progress, errors). To see the
result, read the folder again on a later event: for example call `d_timer(win, 1)` and do it
on the `EV_TICK` (see [examples/dirlist](../examples/dirlist)).

### Network (API 3: a TCP/IP UNAPI driver, e.g. GR8NET, Obsonet, SM-X WiFi)

| Function | |
|---|---|
| `uint8_t d_net_state(void)` | `NET_NONE` (no driver), `NET_DOWN` (no network), `NET_READY` |
| `void d_net_info(char *s)` | e.g. `"TCP/IP: NAME, 192.168.1.50"` (give 41 bytes) |
| `uint8_t d_dns(const char *name, uint8_t *ip)` | `name` → `ip[4]` (waits): `NET_OK` or an error |
| `uint8_t d_tcp_open(const uint8_t *ip, uint16_t port)` | a TCP connection (waits until it is open): its number, 0 = none |
| `uint8_t d_tcp_send(uint8_t conn, const void *data, uint16_t len)` | send: `NET_OK` or an error |
| `uint16_t d_tcp_recv(uint8_t conn, void *buf, uint16_t max)` | what came, **without waiting**: the bytes, 0 = nothing yet, `NET_CLOSED` = the other side closed and all was read. Call it on `EV_TICK` |
| `void d_tcp_close(uint8_t conn)` | close it (DeOSmsx closes the ones left open when the application ends) |
| `uint8_t d_ntp(void)` | set the MSX clock from an internet time server |

Errors: 1–15 are the TCP/IP UNAPI codes (`NET_NO_NETWORK` = 2), plus `NET_NO_DRIVER`,
`NET_TIMEOUT`, `NET_NOT_FOUND`.

### The second segment (API 7)

`d_mem()` gives the application a second 16 KB mapper segment, seen at `4000h–7FFFh` (page 1)
whenever its code runs: in `dxa_init`, in every event, and right after the call. The first
call takes it and clears it to zeros; later calls only return 1. It returns 0 when no segment
is free (an MSX with 128 KB, or the expansion full): have a smaller fallback. It is freed when
the application ends.

```c
static char *text;
static uint16_t text_max;

void dxa_init(void)
{
    if (d_mem()) {
        text = (char *)0x4000;          /* 16 KB of its own */
        text_max = 0x4000;
    } else {
        text = dxa_free;                /* what is left after the code */
        text_max = DXA_FREE_END - dxa_free;
    }
    ...
}
```

- **Pointers into it** may go to the drawing and text functions, the dialogs, `d_win_open`,
  `d_win_title`, `d_load`, `d_read` and `d_save`.
- **Not** to `d_dir`, `d_askline` and the network functions (`d_dns`, `d_net_info`,
  `d_tcp_send`, `d_tcp_recv`): parts of DeOSmsx run in page 1 there. Give those buffers in
  `8000h–BFFFh`, or copy them to a local variable (the stack is in page 3) and back.
  The file chooser uses `d_dir`: its buffer too.
- Note Pad keeps its text there (up to 16 383 characters) and gives the file chooser all
  the memory after its code.

### The whole screen (API 11)

An application can take the whole screen in SCREEN 5, 6, 7 or 8 (16 colours, or 256 in
SCREEN 8) while it shows something, a picture for example; the desktop stays in SCREEN 6.

| Function | |
|---|---|
| `uint8_t d_full(uint8_t mode)` | the screen in SCREEN `mode` (5–8), the page shown cleared to colour 0; 1 = done, 0 = not now (another application has it, or this one has no window). Call it again to change mode |
| `void d_full_end(void)` | the desktop again (SCREEN 6, its colours, the pointer, everything drawn again after the event) |
| `void d_vwrite(const void *buf, uint16_t len, uint16_t vaddr)` | `len` bytes to VRAM address `vaddr` of the page shown (0000h–FFFFh, as `BSAVE`/`BLOAD ,S` see it) |
| `void d_palette(const uint8_t *pal)` | the 16 colours: 2 bytes each, `0RRR0BBB`, `00000GGG` (as at 7680h or FA80h in a BSAVE file); SCREEN 8 does not use it |
| `void d_vfill(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)` | a rectangle of colour `c` (a byte in SCREEN 8), with the VDP, in the coordinates of the mode |

- **While the application has the screen** DeOSmsx draws nothing (no menus, clock, task bar,
  messages, `EV_DRAW`), the pointer is hidden, and the keys and clicks go to the window of the
  application nearest the top: `EV_CLICK` has `EV.x`, `EV.y` in the coordinates of the mode
  (0–255 across in SCREEN 5 and 8, 0–511 in 6 and 7). The timers go on. Set `DXA_TEXT` if the
  cursor keys and SPACE should come as keys.
- **The desktop comes back by itself** with ESC (then the application gets `EV_KEY` with
  `K_ESC`), with a dialog (`d_message`, `d_ask`, ...: call `d_full_end` first if you want the
  desktop under it to be whole), and when the application ends. Windows opened meanwhile (the
  file chooser) are not drawn until then.
- **Outside the whole screen** `d_vwrite`, `d_palette` and `d_vfill` do nothing.
- **Memory:** `d_vwrite` takes its data from anywhere, the `d_mem` segment too: read a picture
  16 KB at a time there with `d_fread`, then `d_vwrite` it. On the floppy of an NMS 8250 a
  SCREEN 7 picture (64 KB) takes about 10 s; nearly all of it is reading.
- The **Picture Viewer** of DeOSmsx (`PICVIEW.DXA`) works this way: `.SC5`, `.GE5`, `.SC6`,
  `.SC7`, `.SC8` files of `BSAVE ...,S` (a 7-byte header FEh, start, end, run address).
  `tools/img2msx.py` makes them from a JPG, PNG... (see the README, "Pictures for the Picture
  Viewer"). From DeOSmsx 0.19 it also opens compressed pictures `.SZ5`–`.SZ8`
  (`img2msx.py --zx0`): `ZP1` and the mode, then blocks of a 6-byte header {VRAM address,
  length, packed length (0 = stored)} and their bytes, each block at most 16 128 bytes. The
  viewer reads a block at the end of the `d_mem` segment with `d_fread`, unpacks it in place
  to 4000h with `d_unzx0`, then `d_vwrite`s it. Drawings show in about half the time.

```c
void show(const char *path)             /* a SCREEN 8 picture of BSAVE; d_mem() done */
{
    dfile_t f;
    uint16_t n, addr = 0;
    uint8_t fd = d_fopen(path, &f);
    if (fd == 0xFF)
        return;
    f.pos = 7;                          /* after the header */
    if (d_full(8))
        while ((n = d_fread(fd, (void *)0x4000, 0x4000, &f)) != 0 && n != 0xFFFF) {
            d_vwrite((void *)0x4000, n, addr);
            addr += n;                  /* d_fread moved f.pos on */
        }
    d_fclose(fd);
}
```

### Pixels in a window (API 15)

| Function | |
|---|---|
| `void d_bits(int16_t x, int16_t y, int16_t w, int16_t h, const uint8_t *data)` | on `EV_DRAW`: `h` rows of `w` pixels at `x, y` (screen coordinates), clipped like `d_fill`. 4 pixels a byte, the first in bits 7-6, the colours `C_DESK`, `C_BLACK`, `C_WHITE`, `C_ORANGE`; a row is `(w + 3) / 4` bytes |
| `void d_vread(void *buf, uint16_t len, uint16_t vaddr)` | the other way of `d_vwrite`, only while the application has the whole screen: `len` bytes of VRAM from `vaddr` of the page shown |

- **The data** of both must be in the application's own memory (8000h–BFFFh), **not** in the
  `d_mem` segment: copy a row from there to a buffer first.
- **Speed:** DeOSmsx keeps a window at an x that is a multiple of 4, and its content starts one
  pixel after it (`EV.x` is 1 more than a multiple of 4). Where your rows cover whole bytes of the
  screen, 4 pixels go to the VDP at a time (HMMC); the 0–3 pixels at each end go one at a time
  (LMMC, much slower). Draw from `EV.x - 1` (the first pixel under the frame) and scroll in steps
  of 4 pixels, and only the ends cost more. The Picture Viewer draws its 495 × 164 view in about
  1.9 s in openMSX, one `d_bits` a row.
- **From the whole screen to a window:** a window opened while the application has the whole
  screen is not drawn until `d_full_end`, which draws everything once (from DeOSmsx 0.22).

```c
static uint8_t row[128];                    /* 512 pixels */

void draw(void)                             /* EV_DRAW: stripes in the window */
{
    int16_t y;
    uint8_t i;
    for (i = 0; i < 128; i++)
        row[i] = (i & 4) ? 0x55 : 0xAA;     /* black, white */
    for (y = EV.cy; y < EV.cy + EV.ch; y++)
        d_bits(EV.x - 1, y, 512, 1, row);
}
```

- The **Picture Viewer** of DeOSmsx uses them: `W` on the whole screen reads the picture back
  with `d_vread`, turns it into the 4 colours of the desktop (the nearest colour with a 2 × 2
  ordered dithering, a 256-byte table for a byte at a time) in the `d_mem` segment, and shows it
  in a window with scroll bars.

### Ready-made controls (API 14)

Buttons, check boxes, radio buttons, text fields and lists: describe them in a table of
`dctl_t` that ends with `CT_END`, and give **every event** of the window to `d_ctl`. DeOSmsx
draws them on `EV_DRAW` and handles the clicks and keys on them; it returns the control the
user acted on, and you call your function for it.

| Function | |
|---|---|
| `dctl_p d_ctl(uint8_t win, dctl_t *table)` | handle the event `EV` for the controls of window `win` (`WIN_NONE`: any window). Returns the control the user acted on, or 0. An event a control took comes back with `EV.type = 0` |
| `d_ctl_redraw(win, c)` | (a macro) draw control `c` again after you changed it |

`dctl_t` (16 bytes): `type, flags, x, y, h, w, text, fn, val, top, max, group`

| `type` | `text` | `val` | the others | `d_ctl` returns it when |
|---|---|---|---|---|
| `CT_LABEL` | the words (`CF_BOLD`: bold) | | | never |
| `CT_BUTTON` | its label (`CF_DEFAULT`: RETURN presses it) | | | clicked, or RETURN on the default one |
| `CT_CHECK` | its label | 0 / 1 | | clicked (`val` has changed) |
| `CT_RADIO` | its label | 0 / 1 | `group`: choosing one unchooses the others of its group | clicked |
| `CT_EDIT` | its buffer (`char *`) | the cursor | `max`: the size of the buffer − 1; `top`: the first character shown | RETURN with no default button |
| `CT_LIST` | the items, `(const char *)items` where `items` is a `const char *const[]` | the selected item, `0xFF` = none | `max`: how many items (up to 255); `top`: the first row shown | an item clicked (`EV.dbl`: a double click), or UP, DOWN, HOME |

- **Position and size:** `x`, `y` in the content of the window; `w`, `h` in pixels. A button
  or a field looks right 14 high, a check box or a radio button 12, a list 2 + 10 a row. A list
  with more items than rows gets a scroll bar: a click in its upper or lower half shows the page
  before or after.
- **Background:** a button fills its inside white before its frame, so it reads on any
  background, for example on a bar of `C_DESK` (from DeOSmsx 0.23).
- **`flags`:** `CF_OFF` draws it grey and it takes no clicks; `CF_FOCUS` is the field or list
  that takes the keys (set it on one at the start). TAB moves the focus to the next field or list.
- **Keys in a field:** characters, BS, DEL, LEFT, RIGHT, HOME. Set `DXA_TEXT` in `dxa_info`, so
  SPACE and the cursor keys come as keys.
- **Memory:** the table and its texts must be in the application's own memory (8000h–BFFFh),
  not in the `d_mem` segment.
- **The first `EV_DRAW` comes while `d_win_open` has not returned yet:** start with
  `win = WIN_NONE`, so `d_ctl` draws the table then too.
- **SDCC:** `text` is `const char *`, not `const void *`, because SDCC 4.6 gets a string wrong
  in a `const void *` field of an initialized table. `d_ctl` returns `dctl_p`, a `typedef` of
  `dctl_t *`, because SDCC 4.6 cannot call through a cast to a function returning `dctl_t *`;
  call `fn` as `(*c->fn)(c)`.

```c
static uint8_t win = WIN_NONE;
static char name[21] = "MSX";
static void ok(dctl_t *c);

static dctl_t form[] = {
    /* type, flags, x, y, h, w, text, fn, val, top, max, group */
    { CT_LABEL,  CF_BOLD,     8,  7, 10,  40, "Name:", 0,  0, 0, 0, 0 },
    { CT_EDIT,   CF_FOCUS,   52,  4, 14, 120, name,    0,  3, 0, sizeof(name) - 1, 0 },
    { CT_CHECK,  0,           8, 24, 12,  70, "Bold",  0,  0, 0, 0, 0 },
    { CT_BUTTON, CF_DEFAULT, 132, 44, 14,  40, "OK",    ok, 0, 0, 0, 0 },
    { CT_END }
};

void dxa_event(void)
{
    dctl_t *c = d_ctl(win, form);       /* the controls first */
    if (c && c->fn)
        (*c->fn)(c);
    /* here EV.type is 0 if a control took the event */
}
```

`examples/form` is a whole form: a field, check boxes, radio buttons, a list and buttons.

### Languages (API 19)

The user picks a language in *Settings > Language*: a file `LANGxx.CFG` next to `DEOS.COM`
(lines `English text=translation`). DeOSmsx translates by itself the titles, texts and buttons
of its dialogs (`d_message`, `d_confirm`, `d_ask`, `d_askline`), window titles, `d_toast`
messages and `d_ctl` labels. For the texts an application draws itself, call `d_tr`:

```c
d_text(x, y, d_tr("Total:"), C_BLACK);
```

- `d_tr` returns the translation, or `text` itself when there is none (English, a text not in
  the file, 128 KB without a free segment, DeOSmsx older than 0.28: check `api_version()`).
- The result lives in one of 4 buffers of 64 bytes, used in turn: copy it if you need it after
  the next four calls. Texts longer than 63 characters are not translated.
- Translate whole words or phrases, without trailing spaces, and compose the rest:
  `strcpy(b, d_tr("Delete")); strcat(b, " "); strcat(b, name);`.
- `dtext_p` is `const char *`: SDCC 4.6 does not compile a call to a function returning
  `const char *` declared directly.
- Add your texts to a `LANGxx.CFG` (one line each); `LANGIT.CFG` in `bin/` has those of
  DeOSmsx and its applications.

### The clipboard (API 22)

The clipboard is plain text with CR LF at the end of the lines, shared by every application.
From DeOSmsx 0.30 (API 22) it is in memory: Copy puts the text with
`d_clip(DCLIP_PUT, buf, n)`, Paste takes it with `d_clip(DCLIP_GET, buf, max)`. DeOSmsx keeps it
in a 16 KB segment of its own, so it is much faster than a file on a floppy; it is lost when
DeOSmsx ends. Without a free segment (128 KB) `d_clip` uses the file `CLIP.TXT` next to
`DEOS.COM`, as before; on a write-protected disk Copy then fails: say so.

```c
if (d_clip(DCLIP_PUT, text + from, len))
    d_message("My app", "The clipboard could not be written.");
n = d_clip(DCLIP_GET, buf, room);          /* 0xFFFF = error, 0 = empty */
```

Before API 22 the clipboard was the file `CLIP.TXT` (`CLIP_FILE`, in `d_home`), written with
`d_save` and read with `d_load`: an application that must also run on an older DeOSmsx checks
`api_version()` and does that.

### MSX-DOS and Nextor functions (API 24)

`uint16_t d_dos(DDOS_CALL, dregs_t *r, uint16_t function)` calls a function of MSX-DOS 2 or of
Nextor (the BDOS at `0005h`, `C` = `function`) with the registers in `r`, which come back with
what the function gave. The result is the error code (`A`), 0 = done; a disk error does not
stop DeOSmsx with its own "Abort/Retry" question, it comes back as its code.

```c
dregs_t r;
static uint8_t buf[64];
memset(&r, 0, sizeof r);
r.af = 0x0200;                       /* A = drive 2 (B:) */
r.hl = (uint16_t)buf;
if (d_dos(DDOS_CALL, &r, 0x79) == 0) /* _GDLI: what drive B: is */
    status = buf[0];                 /* 0 free, 1 a device, 3 a mounted file ... */
```

- **Pointers** in `r` (a path, the transfer address, a buffer) must be in `8000h–BFFFh`, the
  application's memory; not in the `d_mem` segment.
- **Nextor functions `78h–7Ch`** (`_GDRVR`, `_GDLI`, `_GPART`, `_CDRVR`, `_MAPDRV`) reach only
  the primary mapper, while the application may be in an expansion: DeOSmsx passes the 64 bytes
  at `HL` through a buffer of its own. Give at most 64 bytes there.
- **IX and IY** may not come back from MSX-DOS. To tell Nextor from MSX-DOS 2, call `_GDRVR`
  (`78h`): MSX-DOS 2 does not know it (error `DCh`).
- **A drive mounted or unmounted** (`_MAPDRV`): call `d_fop(DFOP_DRIVES, "", "")` so the desktop
  shows it. The apps *About this MSX* and *Disks* of DeOSmsx are made this way.
- Do not use it for files: `d_load`, `d_fopen`, `d_dir`, `d_fop` show the hourglass, ask for a
  missing disk and keep the windows up to date.

### Forms, questions, drawing lists, other applications (API 25)

`uint16_t d_ext(uint8_t op, void *p, uint16_t n)` groups several services under one entry.

**A form** (`DX_FORM`): up to 6 fields in a dialog, with OK and Cancel. TAB and the cursor keys
move between the fields, RETURN is OK, ESC is Cancel. The result is 1 (OK) or 0; the variables
of the application get the new values only with OK.

```c
static char name[21] = "MSX", num[9] = "42", date[11] = "01/01/2027";
static uint8_t colour = 1, bold = 1;
static dform_t form = { "Options", 5, {
    { DF_NAME,   12, "Name:",   name,    0 },     /* max characters, label, value */
    { DF_NUM,     8, "Number:", num,     0 },     /* digits and - . , */
    { DF_DATE,   10, "Date:",   date,    0 },     /* digits and / : space */
    { DF_CHOICE,  0, "Colour:", &colour, "Red|Green|Blue" },  /* SPACE or a click: the next */
    { DF_CHECK,   0, "Bold:",   &bold,   0 },     /* 0 or 1 */
} };
if (d_ext(DX_FORM, &form, 0)) { /* OK: name, num, date, colour, bold changed */ }
```

`DF_TEXT` takes any character, `DF_NAME` the characters of a file name (letters, made capital,
digits and `. _ - ! $`). A text field holds up to 40 characters.

**The standard questions**, in the language chosen in *Settings*:
- `d_ext(DX_SAVEASK, "A:\LETTER.TXT", 0)`: "Save the changes to LETTER.TXT?" with *Save* (2,
  RETURN), *Don't save* (1) and *Cancel* (0, ESC). Ask it before closing a changed document.
- `d_ext(DX_REPLACE, "README.TXT", 0)`: "README.TXT already exists. Replace it?" with *Replace*
  (1, RETURN) and *Cancel* (0, ESC).

**A drawing list** (`DX_DRAW`): a list of `ddraw_t` (`op, c, x, y, w, h, s`) drawn in one call,
clipped like the other drawing functions (call it in `EV_DRAW`). `n` is the number of items, or
0 to stop at `DD_END`. Coordinates are relative to the origin, which is 0,0 (the screen) at the
start and which `DD_ORIGIN` moves by its `x`, `y`.

```c
static ddraw_t pic[] = {
    { DD_ORIGIN,  0,        0,  0,  0,  0, 0 },  /* x, y set from EV.x, EV.y below */
    { DD_BOX,     C_WHITE,  4,  4, 212, 92, 0 }, /* filled, with a black frame */
    { DD_DISC,    C_ORANGE, 10, 10, 60, 40, 0 }, /* a filled ellipse in the box x,y,w,h */
    { DD_ELLIPSE, C_BLACK,  80, 10, 60, 40, 0 },
    { DD_LINE,    C_BLACK, 150, 10, 60, 40, 0 }, /* from x,y to x+w,y+h (w, h may be < 0) */
    { DD_FILL,    C_DESK,   10, 60, 40, 20, 0 },
    { DD_FRAME,   C_BLACK,  60, 60, 40, 20, 0 },
    { DD_TEXT,    C_BLACK, 110, 66,  0,  0, "Hello" },
    { DD_END }
};
/* in EV_DRAW */
pic[0].x = EV.x; pic[0].y = EV.y;
d_ext(DX_DRAW, pic, 0);
```

**Another application:**
- `d_ext(DX_RUN, "NOTEPAD.DXA\tA:\NOTES.TXT", 0)` starts it now, with the file as its
  argument (`d_arg`), as a double click on the file would. Without a drive the `.DXA` is looked
  for next to `DEOS.COM`; the tab and the file may be left out. Two applications run at once at
  most: DeOSmsx says so if there is no room.
- `d_ext(DX_CHAIN, "PAINT.DXA\tA:\PIC.SC5", 0)` starts it when this application ends (call
  `d_exit` after it, or let the user close it). The second application may send the user back
  the same way, with its own `DX_CHAIN`.

### Undo and Redo (API 23)

From DeOSmsx 0.31 the system keeps the history: `d_undo` holds up to 8 KB of steps for each
application, in a segment taken the first time (shared by the applications, half of it for the
Undo list and half for the Redo list); the lists are emptied when the application ends. What a
step holds is up to the application (at most 8188 bytes): Note Pad keeps where, how many
characters to take away and the characters to put back; DeXCEL the column, the row and what
the cell held. Applying a step gives its opposite, which goes to the other list:

```c
/* a change was made: its opposite (what puts things back) in step, n bytes */
if (d_undo(DUNDO_ADD, step, n) == 0xFFFF)
    keep_one_level_yourself();              /* no free segment (128 KB) */

/* CTRL+Z (K_UNDO) and CTRL+Y (K_REDO) */
n = d_undo(k == K_UNDO ? DUNDO_UNDO : DUNDO_REDO, step, room);
if (n && n != 0xFFFF) {
    make_opposite(step, n, opp, &m);        /* before applying it */
    apply(step, n);
    d_undo(k == K_UNDO ? DUNDO_BACK : DUNDO_KEEP, opp, m);
}

d_undo(DUNDO_CLEAR, 0, 0);                  /* a new document */
```

`DUNDO_ADD` empties the Redo list and forgets the oldest steps when the 8 KB are full;
`DUNDO_BACK` and `DUNDO_KEEP` keep the other list. `buf` anywhere in `4000h–BFFFh` (the
`d_mem` segment too).

### The file chooser (`fpick`, DeOSmsx 0.9)

A window where the user goes through the drives and folders and picks a file to open, or a
folder and a name to save as. It is not part of DeOSmsx: it is C code of the SDK
([src/fpick.c](../src/fpick.c), [include/fpick.h](../include/fpick.h), about 3 KB) built into
the application. To use it, put in the application's folder a `.c` file with the one line
`#include "fpick.c"` (the Makefile looks in `src/`), and give the application `DXA_TEXT`.

- **The window:** the folder on top, then its folders (first, in bold, with `\`; `..` goes up)
  and files, with a scroll bar. Under them are the name field and the buttons *Drive*,
  *Cancel* and *Open* or *Save*.
- **The mouse:** a click picks an entry; a double click opens a folder or takes a file.
- **The keys:** the cursor keys move, HOME goes to the first entry and CLS to the last; RETURN
  opens the folder or takes the name. Typing writes the name: it replaces a name the chooser
  put there.
- **Only some types** (API 20, DeOSmsx 0.28.1): set `fp_types = "DXL CSV";` before `fp_open`
  and the chooser lists the folders and only those files (`0`, the default: all of them). A
  folder that holds more than the buffer has room for (21 bytes an entry) shows only the first
  ones: with a small buffer, list only the types the application opens.

```c
#include "fpick.h"

/* File > Open: the entries of the folder go in a buffer (21 bytes each) */
fp_open(FP_OPEN, "Open", "A:\\", "", buf, sizeof(buf));

void dxa_event(void) {
    if (fp_win != WIN_NONE && EV.win == fp_win) {
        if (fp_event() == FP_DONE) {
            /* fp_path: "A:\DIR\NAME.EXT"; if it is right: */
            fp_close();
        }
        return;
    }
    ...
}
```

| Function | |
|---|---|
| `uint8_t fp_open(uint8_t mode, const char *title, const char *folder, const char *name, void *buf, uint16_t size)` | opens the chooser on `folder` (`"A:\DIR\"`) with `name` in the field. Mode `FP_OPEN` or `FP_SAVE`, which names the button. The entries go in `buf` (`size` bytes, 21 each; a folder with more shows the first ones). 0 = no window |
| `uint8_t fp_event(void)` | every event of `fp_win`: `FP_NONE`, `FP_DONE` (the file is in `fp_path`) or `FP_CANCEL` (the window has closed) |
| `void fp_close(void)` | closes it. After `FP_DONE` the window stays open, so the application can say what is wrong (no such file, too long) and let the user choose again |

The chooser does not check that the file is there, and it adds no extension: the application
does both (Note Pad adds `.TXT` and asks before it replaces a file). The buffer is used only
while the chooser is open: it may be memory the application uses for something else, such as
the room after a text.

## 5. File types: the application says them

From DeOSmsx 0.29 (API 21) an application says itself which files it opens: they are written
in the **information block** of its `.DXA` (5a). At start DeOSmsx reads the block of every
`.DXA` next to `DEOS.COM`, so to install an application it is enough to copy its `.DXA`: a
double click on one of its files opens it, and the file gets the icon of its kind.

In this SDK, write them in a file `TYPES` in the folder of your application, one line:

```
# extension:kind ...
LOG:TEXT CFG:TEXT
```

The kind gives the icon: `FILE, TEXT, PROGRAM, APP, PICTURE, SHEET`, and from DeOSmsx 0.32 `DISK` (a disk image). Up to 16 types; an
extension has up to 3 letters. `make` passes them to `tools/ihx2com.py --types "LOG:TEXT CFG:TEXT"`.
The application gets the file with `d_arg`.

`TYPES.CFG` (next to `DEOS.COM`, plain text) still exists and wins over the applications: a
line there changes the icon or the application of a type, or adds one for an application
without a block (built for DeOSmsx older than 0.29):

```
# extension  icon      application
TXT          text      NOTEPAD.DXA
DXA          app       *
COM          program   DOS
```

The icon is one of `file, text, program, app, picture, sheet, disk`. The application is a `.DXA`
next to `DEOS.COM`, `*` (it is an application itself) or `DOS` (an MSX-DOS program, run after
DeOSmsx quits, and back after it). DeOSmsx keeps up to 28 types in all. When two applications
say the same extension, the first `.DXA` in the folder gets it.

## 5a. The information block of a .DXA (API 21)

A `.DXA` built with this SDK starts with 256 bytes that DeOSmsx reads but does not load:

| Bytes | |
|---|---|
| 0–3 | `DXA2` |
| 4 | 1, the layout of the block |
| 5 | bit 0: there is an icon |
| 6 | how many types (0–16) |
| 7 | the API of the image |
| 32–159 | the icon: 16 rows of 8 bytes, 2 bits a pixel (the leftmost in bits 7–6): 0 transparent, 1 black, 2 white, 3 orange |
| 160–223 | the types, 4 bytes each: the extension (3 letters, 0 after a shorter one) and the kind (0 `FILE`, 1 `TEXT`, 2 `PROGRAM`, 3 `APP`, 4 `PICTURE`, 5 `SHEET`) |

The image the application runs follows, at offset `DXA_HEAD` (256). `tools/ihx2com.py --info`
writes the block (`--icon NAME.DXI` and `--types` fill it); `make` always passes `--info`.

- DeOSmsx older than 0.29 cannot read such a `.DXA`: as the header asks for API 21 it would
  refuse it anyway.
- A `.DXA` without the block (built by an older SDK) still starts: it has the icon `app` and
  only the types of `TYPES.CFG`.
- An application that reads its own file (the tail, "Code in the second segment") adds
  `DXA_HEAD` to the offset.

## 5b. The icon of an application

In this SDK, draw the icon in `NAME.DXI` in the folder of your application (`apps/<name>/`):
`make` puts it into the information block of `NAME.DXA`, so the icon goes with the file.
Without it the application has the icon `app`.

A `.DXI` next to a `.DXA` on the MSX disk still wins over the icon in the block (DeOSmsx 0.14
or later): that is how to change the icon of an application without building it again. A
`.DXI` that is not a good icon gives the icon `app`. The disk windows do not show `.DXI`
files (Commander does).

A `.DXI` is a text file, so you can draw it with any editor, also Note Pad on the MSX:
16 lines of pixels of 32 characters each (an icon is 32 x 16 pixels, 4 colours):

| Character | Colour |
|---|---|
| `.` | transparent (the window shows through) |
| `#` | black |
| `o` | white |
| `*` | orange |

```
# HELLO.DXI -- the icon of HELLO.DXA
................................
.......##################.......
.......#oooooooooooooooo#.......
.......#o**************o#.......
.......#oooooooooooooooo#.......
.......#o#o#o###o#oo#ooo#.......
.......#o###o##oo#oo#ooo#.......
.......#o#o#o###o##o##oo#.......
.......#oooooooooooooooo#.......
.......##################.......
................................
................................
................................
................................
................................
................................
```

- Shorter lines are filled with `.`; any other character is transparent too.
- Empty lines, lines starting with `# ` (comments) and lines starting with `=` are skipped.
- A file with fewer than 16 lines of pixels is not an icon. Lines after the 16th are ignored.
- End of line: CR LF or LF.
- DeOSmsx reads an icon once and keeps it in video memory, with the size, date and time of
  the file: change the `.DXA` or the `.DXI` and the window shows the new icon the next time
  it reads the folder. It keeps up to 32 icons of applications at a time.

## 5c. The help of an application: NAME.DXH

From DeOSmsx 0.26 the menu bar has **Help**: its item (or **F1**, or CTRL+U) opens
`NAME.DXH`, next to `NAME.DXA`, in the Markdown reader, for the application whose window is
on top. Without a window of an application on top it opens `DEOS.DXH`, the help of DeOSmsx.
When `NAME.DXH` is not there the item is grey, and F1 reaches the application as the key
`15h` (CTRL+U): ignore it.

- A `.DXH` is a Markdown file (as a `.MD`): headings, lists, **bold**, `code`, tables.
  Write it in English, short: a window shows about 17 lines.
- DeOSmsx looks for it when the application starts: a `.DXH` copied later counts from the
  next start.
- The disk windows do not show `.DXH` files (Commander does; a double click there opens it in
  the reader).
- In this SDK, put `NAME.DXH` in the folder of your application (`apps/<name>/`): `make disk`
  copies it next to the `.DXA`. `bin/` has the help of DeOSmsx and of its applications;
  `examples/hello/HELLO.DXH` is an example.

```
# Hello

The first example of the DeOSmsx SDK: a greeting, a counter of clicks and
the time.

| Key or click | What it does |
|---|---|
| a click in the window | +1 (a double click: +10) |
| SPACE or RETURN | +1 |
| C | back to 0 |
| Q, CTRL+W, the close box | the end |
```

### Code in the second segment (API 16)

An application larger than page 2 can keep part of its code in its `d_mem` segment, which is at
`4000h–7FFFh` whenever the application's code runs (DeXCEL, the spreadsheet of DeOSmsx, keeps
the file chooser there):

1. compile those C files with `#pragma codeseg OVL` at the top (only the code moves: constants
   and variables stay in `8000h–BFFFh`, where `d_ctl` and the dialogs read them);
2. link with `-Wl-b_OVL=0x6C00` (or another address in the segment);
3. build the `.DXA` with `tools/ihx2com.py ... --top <data> --tail 0x6C00:0x7C00`: the image
   is padded up to where the variables start, then the bytes of `_OVL` follow;
4. in `dxa_init`, after `d_mem()`, read them into the segment with `d_read`, from the offset
   `<data> - 8000h + DXA_HEAD` of your `.DXA` (next to `DEOS.COM`: `d_home`), `l__OVL` bytes
   (`DXA_HEAD`, the information block, from API 21: 0 before).

Calls between the two parts are ordinary calls. Keep the records of `d_dir` in
`8000h–BFFFh` as always.

## 6. Versions

- **Compatibility:** the API only grows: new functions are added at the end of the jump table,
  and the old ones never change. An application built with this SDK has API 25 in its header,
  so it needs DeOSmsx 0.33.0 or later; an older DeOSmsx refuses it with a message. An application
  built for an older API keeps working on newer versions.

| API | DeOSmsx | Added |
|---|---|---|
| 1 | 0.2 | drawing, text, windows, dialogs, `d_load`, `d_save`, `d_home`, `d_exit` |
| 2 | 0.3 | `d_beep`, `d_timer`, `d_time`, `d_settime`, `d_arg` |
| 3 | 0.4 | the network |
| 4 | 0.6 | `d_read` |
| 5 | 0.7 | `d_dir`, `d_fop`, `d_open`, `DXA_FILES` |
| 6 | 0.8 | *File > Save*, `DXA_DOC` (File and Edit menus as keys), the clipboard `CLIP.TXT` |
| 6 | 0.9 | *File > Save as* (`K_SAVEAS`); in the SDK, the file chooser `fpick` |
| 7 | 0.11 | `d_mem`: a second 16 KB segment in page 1 |
| 8 | 0.12 | `d_win_scroll`: part of a window moved by the VDP |
| 9 | 0.13 | no new function: `d_fop` takes `DFOP_NOASK` with `DFOP_DELETE` |
| 9 | 0.14 | no new function: `d_style` takes `TS_TIGHT`; the icon `NAME.DXI` of an application (5b) |
| 9 | 0.15 | no new function: `EV_DRAW` is drawn off screen and copied to the screen in one go |
| 10 | 0.16 | `d_busy`: the hourglass pointer until the event ends; `d_toast`: a message on the task bar. The task bar takes the bottom 12 lines: a window should end by y = 200 (DeOSmsx moves it up otherwise) |
| 11 | 0.17 | the whole screen: `d_full`, `d_full_end`, `d_vwrite`, `d_palette`, `d_vfill`; `K_ESC` after `d_full` |
| 12 | 0.18 | files kept open: `d_fopen`, `d_fread`, `d_fclose`. The header of a `.DXA` says the API of the SDK again (from DeOSmsx 0.8 to 0.17 it said 6 by mistake, so an application could start on a DeOSmsx too old for it) |
| 13 | 0.19 | `d_unzx0`: ZX0 unpacking (`tools/zx0.py`); the Picture Viewer opens compressed pictures `.SZ5`–`.SZ8` |
| 14 | 0.20 | `d_ctl`: ready-made controls (buttons, check boxes, radio buttons, text fields, lists) |
| 15 | 0.22 | `d_bits`: pixels of the application in a window; `d_vread`: the VRAM read back on the whole screen |
| 15 | 0.23 | no new function: a `CT_BUTTON` is filled white |
| 16 | 0.24 | no new function: a `.DXA` is loaded up to `BFFFh` (16 KB; 12 KB before), so code may go up to its variables; bytes after that in the file may be read into the `d_mem` segment |
| 16 | 0.25 | no new function: the last applications started stay in memory (a second start reads nothing from the disk) |
| 16 | 0.26 | no new function: *Help* (F1) opens `NAME.DXH` in the Markdown reader (5c); F1 is the key `15h` for an application without help |
| 17 | 0.27 | `d_askline` (a line of text); *Edit* has Undo, Find, Find next, Replace, Date and time for `DXA_DOC` (`K_UNDO`, `K_FIND`, `K_FINDNEXT`, `K_REPLACE`, `K_DATE`); the right button (GRAPH) opens the *Edit* menu on an application's window (the application gets no click) |
| 18 | 0.28 | no new function: `d_dir` with `DDIR_HIDDEN`, `dentry_t.attr` with `DA_RO` and `DA_HIDDEN`, `d_fop` with `DFOP_DUP` and `DFOP_ATTR` |
| 19 | 0.28 | `d_tr`: a text in the language chosen in *Settings* (`LANGxx.CFG`); dialog titles and buttons, window titles, `d_toast` and `d_ctl` labels are translated by DeOSmsx itself |
| 20 | 0.28.1 | no new function: `d_dir` with `DDIR_TYPES` (only some extensions); in the SDK, `fp_types` of the file chooser. DeOSmsx shows the hourglass by itself while an application reads or writes a file (`d_load`, `d_read`, `d_fopen`, `d_save`, `d_dir`) |
| 21 | 0.29 | no new function: the information block of a `.DXA` (5a) with its icon and the types of files it opens; `TYPES.CFG` only for what it changes; `DXA_HEAD` |
| 22 | 0.30 | `d_clip`: the clipboard in memory (`DCLIP_PUT`, `DCLIP_GET`), shared by all applications; `CLIP.TXT` only without a free segment |
| 23 | 0.31 | `d_undo`: a history of 8 KB for each application, Undo and Redo of several steps (`DUNDO_*`); `K_REDO` (CTRL+Y) |
| 24 | 0.32 | `d_dos`: a function of MSX-DOS 2 or Nextor (`DDOS_CALL`, `dregs_t`); `d_fop(DFOP_DRIVES)`; ESC reaches the application as `K_ESC`; the kind `DISK` |
| 25 | 0.33 | `d_ext`: forms (`DX_FORM`), the questions "Save the changes?" and "Replace it?" (`DX_SAVEASK`, `DX_REPLACE`), drawing lists (`DX_DRAW`), other applications (`DX_RUN`, `DX_CHAIN`). On the desktop: *File > Open as text* and *Quick view*, TAB for the next window, BS to go up a folder, the items and the free room in the title of a disk window |

- **Checking the version:** an application that can do without a newer function may check
  `api_version()` before calling it.

## 7. Advice

### Background music

DeOSmsx reads the mouse and the joystick through the PSG in the interrupt (`H.TIMI`). An
application that plays music while it runs must share both:
- **The hook:** to play from the interrupt, save the 5 bytes of `H.TIMI` (`FD9Fh`), put a jump
  to your player there, and end your player with a jump to the saved bytes, so the DeOSmsx
  handler still runs. Put the 5 bytes back before `d_exit` (and before the application could
  be closed: in the event that ends it), and keep the player in the application's memory
  (`8000h–BFFFh`), which stays in page 2 only while the application runs: test that it is
  there, or play from `d_timer` events instead, which is simpler and safe.
- **Register 7 of the PSG** (the mixer): write it with **bit 7 = 1 and bit 6 = 0** (port B an
  output, port A an input), for example `value & 0x3F | 0x80`. Other values stop the mouse.
- **Registers 14 and 15** (the joystick ports): never write them.
- **At the end** leave the PSG silent: volumes (registers 8, 9, 10) at 0.

- Use the SDCC options of the [Makefile](../Makefile) (`-mz80 --opt-code-size`, the code at
  `8010h`, the data at `B000h`). Avoid `printf`, `malloc` and floating point: they are large.
- Short of room? `--max-allocs-per-node 200000` makes SDCC try harder: about 6% less code
  (Note Pad: 500 bytes), and a build of about a minute. Origins kept in static variables
  (`ox + x`) make drawing code shorter than `EV.x + x` in every call.
- With SDCC 4.6, `memmove` and `strncpy` expanded in line were seen to compute a wrong
  length in some functions: write a small loop instead. A binary search over a global array
  pointer also went wrong (the index was kept in IY, then IY was reused): copy the pointer to a
  local first.
- Keep `EV_DRAW` fast. Redraw only what changed (`d_win_redraw` with a rectangle).
- Loops over every character (widths, copies, searches) are where an application spends its
  time: SDCC makes them 3-5 times slower than assembly. A small `__naked` function with
  `__asm ... __endasm;` is worth it for the hottest ones (the Markdown reader: 0.11 s less a
  page). Parameters: an 8-bit one in `A`, a 16-bit one in `HL`; results in `A` or `DE`; pass
  any more in global variables.
- The pointer may also be a joystick or the cursor keys: make everything work with the keys
  too.
