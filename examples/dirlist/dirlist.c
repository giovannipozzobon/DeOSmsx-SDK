/* dirlist.c -- the files of a folder, with API 5 (d_dir, d_fop, d_open).
 *
 * The folder of DEOS.COM, as a list. Click to select, double click (or
 * RETURN) to open: a folder opens in the list, a file with the
 * application of its type (TYPES.CFG). With DXA_FILES the File menu works
 * on the selection: Open, New folder, Rename, Move to Trash. BS goes to the
 * folder above, up/down move the selection.
 *
 * d_fop does not work during the call: DeOSmsx does the operation, with
 * its dialogs, right after this event. A one-frame timer then reads the
 * folder again.
 *
 * MIT licence, see LICENSE.
 */
#include <string.h>
#include "deos.h"

const dxa_info_t dxa_info = { DXA_TEXT | DXA_FILES, "Files" };

#define CW      220
#define ROWS    14
#define ROW_H   10
#define HEAD_H  12
#define CH      (HEAD_H + ROWS * ROW_H)
#define MAXE    100

static uint8_t win;
static char path[80];           /* "A:\DIR\" */
static char buf[80];
static dentry_t ent[MAXE];      /* 2000 bytes of the 4 KB of variables */
static uint8_t n, sel, top;
static uint8_t again;           /* read the folder on the next EV_TICK */

static void read_dir(void)
{
    uint16_t r = d_dir(path, ent, MAXE);
    n = r == 0xFFFF ? 0 : (uint8_t)r;
    sel = 0;
    top = 0;
    d_win_title(win, path);
    d_win_redraw(win, 0, 0, 0, 0);
}

static void draw(void)
{
    int16_t x = EV.x, y = EV.y;
    uint8_t i;

    d_fill(x, y, CW, HEAD_H - 1, C_DESK);
    d_text(x + 4, y + 2, n ? "Name" : "(empty)", C_BLACK);
    d_text(x + CW - 60, y + 2, "Size", C_BLACK);
    d_hline(x, y + HEAD_H - 1, CW, C_BLACK);
    for (i = 0; i < ROWS; i++) {
        uint8_t e = (uint8_t)(top + i);
        int16_t ry = y + HEAD_H + i * ROW_H;
        d_fill(x, ry, CW, ROW_H, e == sel && e < n ? C_ORANGE : C_WHITE);
        if (e >= n)
            continue;
        if (ent[e].attr & DA_DIR) {
            d_style(TS_BOLD);
            d_text(x + 4, ry + 1, ent[e].name, C_BLACK);
            d_style(0);
            d_text(x + CW - 60, ry + 1, "folder", C_BLACK);
        } else {
            char s[11], *p = s + sizeof(s) - 1;
            uint32_t v = ent[e].size;
            *p = 0;
            do {
                *--p = (char)('0' + (uint8_t)(v % 10));
                v /= 10;
            } while (v);
            d_text(x + 4, ry + 1, ent[e].name, C_BLACK);
            d_text(x + CW - 60, ry + 1, p, C_BLACK);
        }
    }
}

static void select(uint8_t e)
{
    if (e >= n)
        return;
    sel = e;
    if (sel < top)
        top = sel;
    else if (sel >= top + ROWS)
        top = (uint8_t)(sel - ROWS + 1);
    d_win_redraw(win, 0, HEAD_H, CW, ROWS * ROW_H);
}

/* buf = path + the selected name */
static uint8_t selected(void)
{
    if (sel >= n || strlen(path) + 14 > sizeof(buf))
        return 0;
    strcpy(buf, path);
    strcat(buf, ent[sel].name);
    return 1;
}

static void open(void)
{
    if (!selected())
        return;
    if (ent[sel].attr & DA_DIR) {
        strcpy(path, buf);
        strcat(path, "\\");
        read_dir();
    } else {
        d_open(buf);                /* after this event */
    }
}

static void up(void)
{
    uint8_t len = (uint8_t)strlen(path);
    char *s;
    if (len <= 3)
        return;                     /* "A:\" */
    path[len - 1] = 0;
    s = strrchr(path, '\\');
    s[1] = 0;
    read_dir();
}

static void fop(uint8_t op)
{
    if (op == DFOP_NEWDIR) {
        buf[0] = 0;
    } else {
        if (!selected())
            return;
        if (ent[sel].attr & DA_DIR)
            op |= DFOP_DIR;
    }
    d_fop(op, buf, path);
    again = 1;
    d_timer(win, 1);
}

static void key(uint8_t k)
{
    switch (k) {
    case K_UP:     if (sel) select((uint8_t)(sel - 1)); break;
    case K_DOWN:   select((uint8_t)(sel + 1)); break;
    case K_RETURN:
    case K_OPEN:   open(); break;
    case K_BS:     up(); break;
    case K_NEWDIR: fop(DFOP_NEWDIR); break;
    case K_RENAME: fop(DFOP_RENAME); break;
    case K_TRASH:  fop(DFOP_TRASH); break;
    }
}

void dxa_init(void)
{
    win = d_win_open(40, 30, WIN_W(CW), WIN_H(CH), "Files");
    if (win == WIN_NONE) {
        d_exit();
        return;
    }
    d_home(path);
    read_dir();
}

void dxa_event(void)
{
    switch (EV.type) {
    case EV_DRAW:
        draw();
        break;
    case EV_CLICK:
        if (EV.y >= HEAD_H) {
            uint8_t e = (uint8_t)(top + (EV.y - HEAD_H) / ROW_H);
            if (EV.dbl && e == sel)
                open();
            else
                select(e);
        }
        break;
    case EV_KEY:
        key(EV.key);
        break;
    case EV_TICK:
        if (again) {
            again = 0;
            d_timer(win, 0);
            read_dir();
        }
        break;
    }
}
