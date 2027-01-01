/* deos.h -- the SDK of DeOSmsx: what a DeOSmsx application (.DXA) uses
 * (docs/API.md).
 *
 * An application is written in C for SDCC (-mz80) and linked after
 * src/dxa_crt0.s with --code-loc 0x8010 --data-loc 0xB000. It defines:
 *
 *     const dxa_info_t dxa_info = { DXA_DA, "Name" };
 *     void dxa_init(void)  { ... d_win_open(...) ... }
 *     void dxa_event(void) { switch (EV.type) { ... } }
 *
 * dxa_init runs once after loading (open the windows there). dxa_event runs
 * for every event, described in EV. Draw only on EV_DRAW, inside EV.x, y,
 * w, h (the content of the window, in screen coordinates; DeOSmsx has set
 * the clipping); to change what is shown call d_win_redraw and draw it on
 * the EV_DRAW that follows. The application ends with its last window, or
 * with d_exit().
 * The API functions (deosapi.h, made from src/core/api.txt) are called
 * through a jump table at 0103h; their strings and buffers may be anywhere
 * in the application's memory. API 2 (DeOSmsx 0.3) added d_beep, d_timer
 * (EV_TICK), d_time, d_settime and d_arg (the document to open: an
 * application named in TYPES.CFG starts with the file double-clicked).
 * API 3 (DeOSmsx 0.4) added the network (a TCP/IP UNAPI driver): d_net_state,
 * d_net_info, d_dns, d_tcp_open/send/recv/close and d_ntp. They wait (DNS,
 * opening) but d_tcp_recv does not: call it on EV_TICK. The connections of
 * an application that ends are closed by DeOSmsx.
 * API 4 (DeOSmsx 0.6) added d_read: part of a file, from f->pos (f->size
 * comes back), for files larger than the application's memory.
 * API 5 (DeOSmsx 0.7) added d_dir (the entries of a folder), d_fop (copy,
 * new folder, rename, Trash, delete: done with the dialogs of DeOSmsx right
 * after the event; see the result with a later event, e.g. d_timer) and
 * d_open (a file opened as a double click opens it). With DXA_FILES the
 * commands Open, New folder, Rename and Move to Trash of the File menu
 * come as keys (K_OPEN...) while the application's window is on top.
 * API 6 (DeOSmsx 0.8) added File > Save and DXA_DOC: File > Open, Save
 * and Edit > Cut, Copy, Paste, Select all come as keys (K_SAVE, K_CUT...);
 * the clipboard is the text file CLIP.TXT next to DEOS.COM. DeOSmsx 0.9
 * added File > Save as (K_SAVEAS), for DXA_DOC too; and the file chooser,
 * C code of the SDK compiled into the application (fpick.h).
 * API 7 (DeOSmsx 0.11) added d_mem: a second segment of 16 KB for the
 * application, at 4000h-7FFFh (page 1) whenever its code runs (dxa_init,
 * every event), cleared the first time; it returns 0 if no segment is free
 * (a 128 KB MSX). It stays until the application ends. Pointers into it may
 * go to the drawing functions, the dialogs, d_load, d_read and d_save; not
 * to d_dir and the network (d_dns, d_net_info, d_tcp_send, d_tcp_recv):
 * modules of DeOSmsx run in page 1 there, so give those buffers in
 * 8000h-BFFFh.
 * API 8 (DeOSmsx 0.12) added d_win_scroll: part of a window's content moved
 * up or down at once by the VDP (only when the window is on top and wholly
 * on the screen: 0 = not moved, draw it again); then ask d_win_redraw for
 * the rows uncovered. One d_win_redraw per event is best: the damage is one
 * rectangle around all that is asked.
 * API 9 (DeOSmsx 0.13) added no function: d_fop(DFOP_DELETE | DFOP_NOASK, ...)
 * deletes without asking, for an application that asked once for many
 * files (Commander's marked files); an older DeOSmsx does nothing with it.
 * A window opened during an event (not in dxa_init) is drawn only where
 * d_win_redraw asks: ask for all of it.
 * API 10 (DeOSmsx 0.16) added d_busy (the hourglass pointer until the
 * event ends) and d_toast (a short message on the task bar).
 * API 11 (DeOSmsx 0.17) added the whole screen: d_full(mode) puts the
 * screen in SCREEN 5, 6, 7 or 8 for the application (1 = done), page 0
 * cleared; d_vwrite writes bytes to VRAM 00000h-0FFFFh, d_palette sets the
 * 16 colours (2 bytes each, as in a BSAVE file), d_vfill fills a rectangle
 * with the VDP; d_full_end gives the desktop back. While the application
 * has the screen DeOSmsx draws nothing, the pointer is hidden, and the
 * keys and clicks (EV.x, EV.y in the coordinates of the mode) go to the
 * window it had on top. ESC, a dialog (d_message, d_ask...) or the end of
 * the application bring the desktop back by themselves; after ESC the
 * application gets EV_KEY with K_ESC. Call d_full again to change mode.
 * API 12 (DeOSmsx 0.18) added files kept open while they are read:
 * d_fopen(path, f) opens one for reading (the number to give the others,
 * 0xFF = it cannot; f may be 0, else f->pos = 0 and f->size = its size);
 * d_fread(fd, buf, max, f) reads from f->pos (and moves f->pos on), or,
 * with f = 0, from where the last read ended: the bytes read, 0 at the
 * end, 0xFFFF on an error; d_fclose(fd). Two files at a time; DeOSmsx
 * closes what is still open when the application ends. On a floppy every
 * opening costs about half a second: d_fread saves it, d_read does not.
 * buf may be in the d_mem segment, as with d_read.
 * API 13 (DeOSmsx 0.19) added d_unzx0(src, dst): data packed with ZX0
 * (tools/zx0.py of the SDK) unpacked from src to dst. Data that ends at the
 * end of the room it unpacks into may be unpacked in place when zx0.py says
 * so (in_place_ok). Speed: about 13-30 KB a second, faster for data with
 * fewer, longer matches (drawings) than for photos; a floppy reads about
 * 10 KB a second, so packing pays when it saves more than it costs.
 * API 14 (DeOSmsx 0.20) added d_ctl(win, table): ready-made controls
 * (buttons, check boxes, radio buttons, text fields, lists), see dctl_t.
 * API 15 (DeOSmsx 0.22) added d_bits(x, y, w, h, data): pixels of the
 * application in its window, on EV_DRAW: h rows of w pixels of SCREEN 6,
 * 4 a byte (the first in bits 7-6; colours C_DESK, C_BLACK, C_WHITE,
 * C_ORANGE), a row (w + 3) / 4 bytes, clipped like d_fill. data must be in
 * the application's own memory (8000h-BFFFh), not in the d_mem segment.
 * Fast where the rows cover whole bytes of the screen (the content of a
 * window starts at a multiple of 4 plus 1: draw from EV.x - 1); about 12 ms
 * a row of 500 pixels in all. d_vread(buf, len, vaddr): the other
 * way of d_vwrite, while the application has the whole screen (buf in the
 * application's own memory too).
 * API 16 (DeOSmsx 0.24) added no function: DeOSmsx loads all of 8000h-BFFFh
 * of a .DXA (12 KB, 8000h-AFFFh, before), so the code may go up to where
 * the variables start (--data-loc, e.g. 0xBE00); an older DeOSmsx refuses
 * the application. Bytes after that in the file are not loaded: the
 * application may keep there code for its d_mem segment and read it with
 * d_read (DeXCEL: its file chooser, linked at 6C00h).
 * API 17 (DeOSmsx 0.27) added d_askline(title, text, field): a line of any
 * characters (up to 48, spaces and lower case too) in a dialog, Cancel /
 * OK; field (49 bytes) starts the line and holds it after OK (Note Pad:
 * Find and Replace).
 * API 18 (DeOSmsx 0.28) added no function: d_fop does DFOP_DUP (a copy in
 * the same folder, the name asked) and DFOP_ATTR (read-only and hidden,
 * dst[0] = '0' + DA_RO | DA_HIDDEN); d_dir with DDIR_HIDDEN in max lists
 * the hidden entries too (Commander).
 * API 19 (DeOSmsx 0.28) added d_tr(s): s in the language chosen in
 * Settings (LANGxx.CFG next to DEOS.COM), or s itself; a copy, good until
 * 4 more texts are translated. Titles, dialogs and d_ctl labels are
 * translated by DeOSmsx; d_tr is for the texts an application draws with
 * d_text and for the parts of a text it puts together.
 * API 20 (DeOSmsx 0.28.1) added no function: d_dir with DDIR_TYPES in max
 * lists the folders and only the files whose extension is in buf->name
 * on entry ("DXL CSV": up to 3 of 3 letters), so that a small buffer holds
 * what matters (the file chooser: fp_types).
 * API 21 (DeOSmsx 0.29) added no function: a .DXA starts with an
 * information block of DXA_HEAD (256) bytes, made by tools/ihx2com.py
 * --info, that DeOSmsx reads but does not load: the icon of the
 * application (--icon NAME.DXI) and the document types it opens (--types
 * "DXL:SHEET CSV:SHEET", up to 16). DeOSmsx reads the types of the .DXA
 * next to DEOS.COM at start-up: copying the .DXA installs the application,
 * without a .DXI or a line in TYPES.CFG (which still wins). An application
 * that reads its own file (a tail, d_read) adds DXA_HEAD to the offset.
 * API 22 (DeOSmsx 0.30) added d_clip: the clipboard in a 16 KB segment of
 * its own, shared by all applications and much faster than CLIP.TXT (which
 * it still uses without a free segment, on 128 KB). Lost when DeOSmsx ends.
 * API 23 (DeOSmsx 0.31) added d_undo: a history of changes for Undo and
 * Redo, 8 KB for each application in a segment of the system, freed when
 * the application ends. The application decides what a step holds.
 * API 24 (DeOSmsx 0.32) added d_dos (a function of MSX-DOS or Nextor with
 * the registers in a dregs_t, a disk error comes back as its code) and
 * d_fop(DFOP_DRIVES): the drive icons again after a drive came or went.
 * Since API 24 the application on top gets ESC too, as K_ESC (before, only
 * after d_full); a menu or a dialog still takes it first.
 * API 25 (DeOSmsx 0.33) added d_ext: standard dialogs (a form of up to 6
 * fields, "Save the changes?", "Replace it?"), starting another
 * application now or when this one ends, drawing from a list (lines,
 * ellipses, boxes, texts).
 */
#ifndef DEOS_H
#define DEOS_H

#include <stdint.h>

#define API_VERSION 25
#define DXA_HEAD    256         /* API 21: the information block before the image */

/* d_time, d_settime (API 2) */
typedef struct {
    uint16_t year;              /* 1980-2079 */
    uint8_t month, day;         /* 1-12, 1-31 */
    uint8_t wday;               /* 0 = Sunday */
    uint8_t hour, min, sec;
} dt_t;

/* d_read (API 4), d_fopen and d_fread (API 12): where to read; the size of
   the file comes back */
typedef struct {
    uint32_t pos;
    uint32_t size;
} dfile_t;

/* d_dir (API 5): an entry of a folder */
typedef struct {
    char name[13];              /* "NAME.EXT" */
    uint8_t attr;               /* DA_DIR = a folder */
    uint32_t size;
    uint16_t date;              /* MSX-DOS: year-1980 << 9 | month << 5 | day */
} dentry_t;
#define DA_DIR      0x10
#define DA_RO       0x01        /* read-only (API 18: DFOP_ATTR) */
#define DA_HIDDEN   0x02        /* hidden: d_dir lists it only with DDIR_HIDDEN */
#define DDIR_HIDDEN 0x8000      /* | max of d_dir: the hidden entries too (API 18) */
#define DDIR_TYPES  0x4000      /* | max of d_dir: folders, and files with an extension
                                   in buf->name on entry, e.g. "DXL CSV" (API 20) */

/* d_fop (API 5): src is a full path (A:\DIR\NAME), dst a folder that ends
   with a backslash (A:\DIR\ ) */
#define DFOP_MOVE   1           /* src into folder dst (the same drive) */
#define DFOP_COPY   2           /* src into folder dst (a folder with all it holds) */
#define DFOP_TRASH  3           /* src to the Trash */
#define DFOP_RENAME 5           /* src: asks the new name */
#define DFOP_NEWDIR 6           /* a new folder in dst: asks its name */
#define DFOP_DELETE 9           /* src deleted for ever: asks first */
#define DFOP_DUP    10          /* a copy of src in its folder: asks the name (API 18) */
#define DFOP_ATTR   11          /* src's attributes: dst = "0"-"3", '0' + DA_RO | DA_HIDDEN (API 18) */
#define DFOP_DIR    0x80        /* | the op: src is a folder */
#define DFOP_NOASK  0x40        /* | DFOP_DELETE: without its question (API 9) */

/* d_ctl (API 14): ready-made controls. The application describes them in a
   table that ends with CT_END, in its own memory (not the d_mem segment),
   and passes every event of the window to d_ctl(win, table): it draws them
   on EV_DRAW and handles the clicks and keys on them. It returns the
   control the user acted on (or 0): call its fn. An event a control took
   comes back with EV.type = 0. x, y: in the content of the window.
   win = WIN_NONE: the events of any window (the first EV_DRAW comes while
   d_win_open has not yet returned: start with win = WIN_NONE). */
typedef struct dctl {
    uint8_t type;               /* CT_xxx */
    uint8_t flags;              /* CF_xxx */
    int16_t x;
    uint8_t y;
    uint8_t h;                  /* height in pixels (a button: 14, a field: 14, a list: 2 + 10 a row) */
    int16_t w;
    const char *text;           /* the label; CT_EDIT: its buffer (char *); CT_LIST: the items, a
                                   const char *const items[] given as (const char *)items.
                                   Not const void *: SDCC 4.6 gets a string there wrong in a table */
    void (*fn)(struct dctl *c); /* yours: what to do (d_ctl does not call it) */
    uint8_t val;                /* CHECK, RADIO: 0/1; LIST: the selected item (0xFF = none); EDIT: the cursor */
    uint8_t top;                /* LIST: the first row shown; EDIT: the first character shown */
    uint8_t max;                /* LIST: number of items; EDIT: size of the buffer - 1 */
    uint8_t group;              /* RADIO: its group */
} dctl_t;
/* what d_ctl returns (SDCC 4.6 cannot call through a cast to a function
   that returns "dctl_t *", it can with a typedef) */
typedef dctl_t *dctl_p;
/* what d_tr returns (API 19), for the same reason */
typedef const char *dtext_p;
#define CT_END      0
#define CT_LABEL    1
#define CT_BUTTON   2
#define CT_CHECK    3           /* a check box and its label */
#define CT_RADIO    4           /* one of a group (group): choosing it unchooses the others */
#define CT_EDIT     5           /* a text field */
#define CT_LIST     6           /* a list of items, with a scroll bar when they do not fit */
#define CF_DEFAULT  1           /* BUTTON: RETURN presses it (a double frame) */
#define CF_OFF      2           /* drawn grey, takes no clicks */
#define CF_FOCUS    4           /* EDIT, LIST: takes the keys (TAB moves it) */
#define CF_BOLD     8           /* LABEL: bold */
/* the part of a window a control takes, drawn again (after you changed it) */
#define d_ctl_redraw(win, c) d_win_redraw((win), (c)->x, (c)->y, (c)->w, (c)->h)

#include "deosapi.h"

/* the memory after the application's code, free up to AFFFh (src/dxa_crt0.s) */
extern char dxa_free[];
#define DXA_FREE_END ((char *)0xB000)

/* dxa_info.flags */
#define DXA_DA      0x01        /* a desk accessory */
#define DXA_TEXT    0x02        /* takes typing: SPACE and the cursor keys are keys
                                   while its window is on top, not the pointer */
#define DXA_FILES   0x04        /* takes File > Open, New folder, Rename and Move to
                                   Trash as the keys K_OPEN... (API 5) */
#define DXA_DOC     0x08        /* takes File > Open, Save and Edit > Cut, Copy, Paste,
                                   Select all as the keys K_OPEN, K_SAVE, K_CUT... (API 6) */

typedef struct {
    uint8_t flags;
    const char *name;
} dxa_info_t;

extern const dxa_info_t dxa_info;
void dxa_init(void);
void dxa_event(void);

/* events: EV.type */
#define EV_DRAW     1           /* draw inside EV.x, y, w, h (the content, screen coordinates) */
#define EV_CLICK    2           /* left press at EV.x, y (relative to the content); EV.dbl */
#define EV_KEY      3           /* EV.key typed: a character, 8 BS, 13 RETURN, 1Ch-1Fh cursor */
#define EV_CLOSE    4           /* window EV.win is closing */
#define EV_TICK     5           /* the timer of window EV.win (d_timer, API 2) */

typedef struct {
    uint8_t type;
    uint8_t win;
    int16_t x, y, w, h;
    uint8_t key;
    uint8_t dbl;
    int16_t cx, cy, cw, ch;     /* EV_DRAW: the part to draw again (inside x, y, w, h) */
} ev_t;

#define EV (*(volatile ev_t *)0xC000)

/* keys */
#define K_BS        8
#define K_ESC       0x1B        /* ESC (API 24; before, only after d_full: ESC gave
                                   the desktop back) */
#define K_RETURN    13
#define K_RIGHT     0x1C
#define K_LEFT      0x1D
#define K_UP        0x1E
#define K_DOWN      0x1F
#define K_HOME      0x0B
#define K_CLS       0x0C
#define K_INS       0x12
#define K_DEL       0x7F
#define K_TAB       0x09
/* the File menu for a DXA_FILES application (CTRL + the letter of the item) */
#define K_OPEN      0x0F        /* File > Open (CTRL+O) */
#define K_NEWDIR    0x0E        /* File > New folder... (CTRL+N) */
#define K_RENAME    0x12        /* File > Rename... (CTRL+R; also INS) */
#define K_TRASH     0x14        /* File > Move to Trash (CTRL+T) */
/* a DXA_DOC application (API 6) */
#define K_SAVE      0x13        /* File > Save (CTRL+S) */
#define K_SAVEAS    0x05        /* File > Save as... (CTRL+E) */
#define K_CUT       0x18        /* Edit > Cut (CTRL+X; the SELECT key too) */
#define K_COPY      0x03        /* Edit > Copy (CTRL+C) */
#define K_PASTE     0x16        /* Edit > Paste (CTRL+V) */
#define K_SELALL    0x01        /* Edit > Select all (CTRL+A) */
#define K_UNDO      0x1A        /* Edit > Undo (CTRL+Z), API 17 */
#define K_REDO      0x19        /* Redo (CTRL+Y), API 23: no menu item */
#define K_FIND      0x06        /* Edit > Find... (CTRL+F), API 17 */
#define K_FINDNEXT  0x07        /* Edit > Find next (CTRL+G), API 17 */
#define K_REPLACE   0x0A        /* Edit > Replace... (CTRL+J), API 17 */
#define K_DATE      0x04        /* Edit > Date and time (CTRL+D), API 17 */
/* the clipboard: plain text with CR LF (Note Pad). API 22: d_clip keeps it
   in memory, the same for every application (DCLIP_PUT, DCLIP_GET); before,
   and on 128 KB, the file CLIP.TXT next to DEOS.COM (d_home) */
#define CLIP_FILE   "CLIP.TXT"
#define DCLIP_PUT   1
#define DCLIP_GET   0

/* d_undo (API 23): op, buf, n. A step is up to 8188 bytes the application
   chooses (for example where, what to take away, what to put back).
   DUNDO_ADD   a new change: onto the Undo list, the Redo list emptied;
               the oldest steps go when 8 KB are full. 0, or 0xFFFF (no
               memory: keep a simpler Undo of your own)
   DUNDO_UNDO  the last step of the Undo list into buf (n = its size);
               returns its length, 0 when the list is empty
   DUNDO_REDO  the same with the Redo list
   DUNDO_BACK  onto the Redo list (the opposite of a step just undone)
   DUNDO_KEEP  onto the Undo list, the Redo list kept (after a Redo)
   DUNDO_CLEAR both lists emptied (a new document) */
#define DUNDO_ADD   2
#define DUNDO_KEEP  3
#define DUNDO_BACK  4
#define DUNDO_UNDO  5
#define DUNDO_REDO  6
#define DUNDO_CLEAR 7

/* d_dos (API 24): d_dos(DDOS_CALL, &r, function): an MSX-DOS 2 or Nextor
   function (BDOS, C = function) with the registers in r, which come back
   with what the function gave. The result is the error code (A), 0 =
   done; a disk error does not stop DeOSmsx, it comes back as its code.
   Pointers in r (a path, the transfer address) must be in 8000h-BFFFh, not
   in the d_mem segment. For the functions of Nextor 78h-7Ch (_GDRVR, _GDLI,
   _GPART, _CDRVR, _MAPDRV) the 64 bytes at HL go through a buffer of the
   system (Nextor reaches only the primary mapper): give at most 64 bytes
   there. IX and IY may not come back from MSX-DOS: to tell Nextor, call
   _GDRVR (78h), which MSX-DOS 2 does not know (error DCh). After a drive came or went (Nextor _MAPDRV, the RAM
   disk), d_fop(DFOP_DRIVES, "", "") shows the drive icons again and closes
   the windows of a drive that is not there any more. */
typedef struct {
    uint16_t af, bc, de, hl, ix, iy;
} dregs_t;
#define DDOS_CALL   8
#define DFOP_DRIVES 16

/* d_ext (API 25): d_ext(op, p, n)
   DX_FORM     p = dform_t: a dialog with up to 6 fields, OK / Cancel (RETURN
               / ESC); TAB and the arrows move between the fields. 1 = OK:
               the values are written back; 0 = Cancel: nothing changes.
   DX_SAVEASK  p = the document: "Save the changes to NAME?" Save / Don't
               save / Cancel: 2, 1, 0 (RETURN = Save, ESC = Cancel).
   DX_REPLACE  p = the file: "NAME already exists. Replace it?" 1 / 0.
   DX_RUN      p = "APP.DXA\tFILE" (or "APP.DXA"): that application starts
               with the file (its d_arg) after this event; a name without a
               drive is next to DEOS.COM. Two applications run at once at
               most.
   DX_CHAIN    p = the same: it starts when this application ends (for
               example an application that handed a picture to another
               says where to come back).
   DX_DRAW     p = ddraw_t[], n = how many (0 = up to DD_END): drawn in the
               clipping of EV_DRAW, the coordinates from DD_ORIGIN (give the
               window's content x, y first). The strings and the list in
               8000h-BFFFh. The result: the elements drawn.
   The texts of the dialogs and the labels go through d_tr (LANGxx.CFG). */
#define DX_FORM     1
#define DX_SAVEASK  2
#define DX_REPLACE  3
#define DX_RUN      4
#define DX_CHAIN    5
#define DX_DRAW     6
typedef struct {
    uint8_t type;               /* DF_xxx */
    uint8_t max;                /* TEXT, NAME, NUM, DATE: most characters (up to 40) */
    const char *label;
    void *val;                  /* TEXT...: char buffer (max + 1); CHOICE, CHECK: uint8_t */
    const char *items;          /* CHOICE: "One|Two|Three" */
} dfield_t;
typedef struct {
    const char *title;
    uint8_t n;                  /* fields, up to 6 */
    dfield_t f[6];
} dform_t;
#define DF_TEXT     1
#define DF_NAME     2           /* a file name: upper case, no spaces */
#define DF_NUM      3           /* digits, - . , */
#define DF_DATE     4           /* digits, / : and space */
#define DF_CHOICE   5           /* a click, SPACE or the arrows: the next item */
#define DF_CHECK    6           /* a click or SPACE */
typedef struct {
    uint8_t op;                 /* DD_xxx */
    uint8_t c;                  /* the colour (DD_BOX: the fill) */
    int16_t x, y, w, h;         /* from the origin; DD_LINE: to x + w, y + h */
    const char *s;              /* DD_TEXT */
} ddraw_t;
#define DD_END      0
#define DD_FILL     1
#define DD_FRAME    2
#define DD_BOX      3           /* white or c inside, a black frame */
#define DD_LINE     4
#define DD_TEXT     5
#define DD_ELLIPSE  6           /* in the box x, y, w, h */
#define DD_DISC     7           /* a filled ellipse */
#define DD_ORIGIN   8           /* x, y: added to the ones after */

/* the 4 colours of SCREEN 6 */
#define C_DESK      0           /* grey-blue */
#define C_BLACK     1
#define C_WHITE     2
#define C_ORANGE    3

/* d_style */
#define TS_BOLD     1
#define TS_UNDERLINE 2
#define TS_TIGHT    4           /* 1 pixel between letters (DeOSmsx 0.14; before: ignored) */

#define TEXT_H      8           /* height of the system font */
#define WIN_NONE    0xFF

/* d_icon: the system icons (32 x 16) */
#define ICON_FLOPPY     0
#define ICON_HARDDISK   1
#define ICON_RAMDISK    2
#define ICON_TRASH      3
#define ICON_TRASH_FULL 4
#define ICON_FOLDER     5
#define ICON_PARENT     6
#define ICON_FILE       7
#define ICON_TEXT       8
#define ICON_PROGRAM    9
#define ICON_APP        10
#define ICON_PICTURE    11

/* d_beep: the system sounds (nothing when they are off in the settings) */
#define SND_CLICK   1
#define SND_ALERT   2
#define SND_ASK     3
#define SND_TRASH   4

/* the network (API 3). d_net_state: */
#define NET_NONE        0       /* no TCP/IP UNAPI driver */
#define NET_DOWN        1       /* a driver, no network */
#define NET_READY       2
/* the results of d_dns, d_tcp_send, d_ntp: 0 = done, 1-15 = the TCP/IP
   UNAPI error codes, or */
#define NET_OK          0
#define NET_NO_NETWORK  2
#define NET_NO_DRIVER   0x80
#define NET_TIMEOUT     0x81
#define NET_NOT_FOUND   0x82
/* d_tcp_recv: the other side closed and everything was read */
#define NET_CLOSED      0xFFFF

/* the window around a content of w x h (frame 1, title bar 11) */
#define WIN_W(w)    ((w) + 2)
#define WIN_H(h)    ((h) + 12)

#endif
