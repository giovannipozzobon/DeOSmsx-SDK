/* fpick.c -- the file chooser of the SDK of DeOSmsx (fpick.h): compiled
 * into the application that uses it. MIT licence.
 */
#include <stdint.h>
#include <string.h>
#include "deos.h"
#include "fpick.h"

#define CW      280             /* content */
#define PATH_H  13              /* the folder, on top */
#define ROW_H   10
#define ROWS    10
#define LIST_Y  (PATH_H + 2)    /* the first row; its frame is 1 above */
#define LIST_H  (ROWS * ROW_H)
#define SB_W    10              /* the scroll bar, on the right of the list */
#define LW      (CW - SB_W)     /* the rows: 1..LW-1 */
#define FIELD_Y (LIST_Y + LIST_H + 5)
#define FIELD_X 36
#define FIELD_W 110
#define BTN_Y   (FIELD_Y + 17)
#define BTN_H   14
#define CH      (BTN_Y + BTN_H)
#define NOCUR   0xFF

uint8_t fp_win = WIN_NONE;
char fp_path[80];
const char *fp_types;            /* 0: all the files (variables start at 0) */

static uint8_t mode;
static uint8_t n;               /* entries read */
static uint8_t up;              /* 1: row 0 is ".." */
static uint8_t cur = NOCUR;     /* the row picked */
static uint8_t top;             /* the first row shown */
static uint8_t err;             /* the folder could not be read */
static char folder[80];         /* "A:\DIR\" */
static char name[13];           /* the field */
static uint8_t fresh;           /* the name was put there: typing replaces it */
static char tmp[16];
static uint8_t maxe;            /* entries the buffer holds */
static dentry_t *ent;           /* the buffer of fp_open: maxe entries, */
static uint8_t *idx;            /* then their order (folders first, by name) */

/* the buttons: Drive, Cancel, Open/Save */
static const int16_t btn_x[3] = { 3, CW - 131, CW - 65 };
static const int16_t btn_w[3] = { 56, 60, 62 };

/* ------------------------------------------------------------------------ */

static uint8_t rows(void)
{
    return (uint8_t)(up + n);
}

static dentry_t *entry(uint8_t r)
{
    return &ent[idx[r - up]];
}

/* row r is a folder (or "..") */
static uint8_t is_dir(uint8_t r)
{
    return (up && !r) || (entry(r)->attr & DA_DIR);
}

static uint8_t before(const dentry_t *a, const dentry_t *b)
{
    uint8_t da = (a->attr & DA_DIR) != 0, db = (b->attr & DA_DIR) != 0;
    if (da != db)
        return da;
    return strcmp(a->name, b->name) < 0;
}

static void sort(void)
{
    uint8_t i, j;
    for (i = 0; i < n; i++) {
        j = i;
        while (j && before(&ent[i], &ent[idx[j - 1]])) {
            idx[j] = idx[j - 1];
            j--;
        }
        idx[j] = i;
    }
}

static void redraw(int16_t y, int16_t h)
{
    d_win_redraw(fp_win, 0, y, CW, h);
}

static void redraw_list(void)
{
    redraw(LIST_Y, LIST_H);
}

static void redraw_field(void)
{
    redraw(FIELD_Y, 12);
}

/* the cursor on row r (NOCUR: none), scrolled into view */
static void set_cur(uint8_t r)
{
    cur = r;
    if (r == NOCUR)
        return;
    if (r < top)
        top = r;
    else if (r >= top + ROWS)
        top = (uint8_t)(r - ROWS + 1);
}

/* the folder read; the cursor on the entry named sel (if not 0) */
static void read(const char *sel)
{
    uint16_t k;
    if (fp_types) {
        strncpy(ent->name, fp_types, 12);       /* API 20: DDIR_TYPES */
        ent->name[12] = 0;
        k = d_dir(folder, ent, maxe | DDIR_TYPES);
    } else {
        k = d_dir(folder, ent, maxe);
    }
    uint8_t r;

    err = k == 0xFFFF;
    n = err ? 0 : (uint8_t)k;
    up = folder[3] != 0;                        /* not "A:\" */
    sort();
    top = 0;
    cur = NOCUR;
    if (sel)
        for (r = up; r < rows(); r++)
            if (!strcmp(entry(r)->name, sel)) {
                set_cur(r);
                break;
            }
    redraw(0, LIST_Y + LIST_H);
}

/* into the folder of row r */
static void enter(uint8_t r)
{
    uint8_t l = (uint8_t)strlen(folder);
    if (up && !r) {
        /* up: "A:\X\Y\" -> "A:\X\", the cursor on Y */
        uint8_t i = (uint8_t)(l - 1);
        while (i > 2 && folder[i - 1] != '\\')
            i--;
        strcpy(tmp, folder + i);
        tmp[strlen(tmp) - 1] = 0;
        folder[i] = 0;
        read(tmp);
        return;
    }
    if (l + strlen(entry(r)->name) + 2 > sizeof(folder)) {
        d_message("Folder", "The path of this folder is too long.");
        return;
    }
    strcat(folder, entry(r)->name);
    strcat(folder, "\\");
    read(0);
}

static void set_name(const char *s)
{
    strcpy(name, s);
    fresh = 1;
    redraw_field();
}

/* the name taken: FP_DONE, or FP_NONE (no name) */
static uint8_t accept(void)
{
    if (!name[0]) {
        d_beep(SND_ALERT);
        return FP_NONE;
    }
    strcpy(fp_path, folder);
    strcat(fp_path, name);
    return FP_DONE;
}

static void drive(void)
{
    tmp[0] = folder[0];
    tmp[1] = 0;
    if (!d_ask("Drive", "The drive to show (A-H):", tmp))
        return;
    tmp[0] &= 0xDF;                             /* upper case */
    if (tmp[0] < 'A' || tmp[0] > 'H')
        return;
    strcpy(fp_path, folder);
    folder[0] = tmp[0];
    folder[3] = 0;
    read(0);
    if (err) {
        d_message("Drive", "That drive cannot be read.");
        strcpy(folder, fp_path);
        read(0);
    }
}

/* row r picked (a click, or the cursor keys) */
static void pick(uint8_t r)
{
    set_cur(r);
    redraw_list();
    if (r != NOCUR && !is_dir(r))
        set_name(entry(r)->name);
}

/* RETURN, or a double click on row r */
static uint8_t activate(uint8_t r)
{
    if (r != NOCUR && is_dir(r)) {
        enter(r);
        return FP_NONE;
    }
    return accept();
}

/* ------------------------------------------------------------------------ */
/* drawing                                                                   */
/* ------------------------------------------------------------------------ */

/* the content's origin while drawing: the helpers below add it (shorter
   calls than d_fill(EV.x + ...)) */
static int16_t ox, oy;

static void fill(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)
{
    d_fill(ox + x, oy + y, w, h, c);
}

static void frame(int16_t x, int16_t y, int16_t w, int16_t h)
{
    d_frame(ox + x, oy + y, w, h, C_BLACK);
}

/* black text, bold or not: the x after it (relative) */
static int16_t text(int16_t x, int16_t y, const char *t, uint8_t bold)
{
    d_style(bold);
    x = d_text(ox + x, oy + y, d_tr(t), C_BLACK) - ox;    /* API 19: the language */
    d_style(0);
    return x;
}

/* the thumb of the scroll bar: its top (relative to the list) and height */
static int16_t th;
static int16_t thumb(uint8_t m)
{
    th = LIST_H * ROWS / m;
    if (th < 6)
        th = 6;
    return (int16_t)((uint16_t)(LIST_H - th) * top / (uint8_t)(m - ROWS));
}

static void button(uint8_t b)
{
    static const char * const label[3] = { "Drive", "Cancel", 0 };
    const char *t = d_tr(label[b] ? label[b] : (mode == FP_SAVE ? "Save" : "Open"));
    int16_t x = btn_x[b], w = btn_w[b];
    fill(x, BTN_Y, w, BTN_H, C_WHITE);
    frame(x, BTN_Y, w, BTN_H);
    if (b == 2)
        frame(x + 1, BTN_Y + 1, w - 2, BTN_H - 2);
    text(x + (w - (int16_t)d_textwidth(t)) / 2, BTN_Y + 3, t, 0);
}

static void draw(void)
{
    int16_t ty;
    uint8_t i, r, m = rows();
    const char *p = folder;

    ox = EV.x;
    oy = EV.y;
    fill(0, 0, CW, CH, C_WHITE);
    /* the folder: its end, if it is too long */
    d_style(TS_BOLD);
    while (d_textwidth(p) > CW - 4 && p[1])
        p++;
    text(2, 2, p, TS_BOLD);
    fill(0, PATH_H - 1, CW, 1, C_BLACK);

    /* the list */
    frame(0, LIST_Y - 1, CW, LIST_H + 2);
    fill(LW, LIST_Y, 1, LIST_H, C_BLACK);
    if (err)
        text(4, LIST_Y + 1, "This folder cannot be read.", 0);
    for (i = 0, ty = LIST_Y; i < ROWS; i++, ty += ROW_H) {
        r = (uint8_t)(top + i);
        if (r >= m)
            break;
        if (r == cur)
            fill(1, ty, LW - 1, ROW_H, C_ORANGE);
        if (is_dir(r)) {
            strcpy(tmp, up && !r ? ".." : entry(r)->name);
            strcat(tmp, "\\");
            text(4, ty + 1, tmp, TS_BOLD);
        } else {
            text(4, ty + 1, entry(r)->name, 0);
        }
    }
    /* the scroll bar: a black thumb when the list is longer */
    if (m > ROWS) {
        ty = thumb(m);
        fill(LW + 2, LIST_Y + ty + 1, SB_W - 4, th - 2, C_BLACK);
    }

    /* the name */
    text(3, FIELD_Y + 2, "Name:", 0);
    frame(FIELD_X, FIELD_Y, FIELD_W, 12);
    if (fresh && name[0])
        fill(FIELD_X + 2, FIELD_Y + 2, (int16_t)d_textwidth(name) + 2, 8, C_ORANGE);
    ty = text(FIELD_X + 3, FIELD_Y + 2, name, 0);
    fill(ty + 1, FIELD_Y + 2, 1, 8, C_ORANGE);

    for (i = 0; i < 3; i++)
        button(i);
}

/* ------------------------------------------------------------------------ */
/* input                                                                     */
/* ------------------------------------------------------------------------ */

/* a character a name of MSX-DOS may have */
static uint8_t name_char(uint8_t c)
{
    return c > ' ' && c < 127 && !strchr("\\/:*?\"<>|+,;=[]", c);
}

static uint8_t key(uint8_t k)
{
    uint8_t m = rows(), l = (uint8_t)strlen(name);

    switch (k) {
    case K_UP:
        pick(cur == NOCUR || !cur ? (m ? m - 1 : NOCUR) : cur - 1);
        return FP_NONE;
    case K_DOWN:
        pick(cur == NOCUR || cur + 1 >= m ? (m ? 0 : NOCUR) : cur + 1);
        return FP_NONE;
    case K_HOME:
        pick(m ? 0 : NOCUR);
        return FP_NONE;
    case K_CLS:
        pick(m ? m - 1 : NOCUR);
        return FP_NONE;
    case K_RETURN:
        return activate(cur);
    case K_BS:
        if (l) {
            name[fresh ? 0 : l - 1] = 0;
            fresh = 0;
            redraw_field();
        }
        return FP_NONE;
    }
    if (fresh && name_char(k)) {
        name[0] = 0;
        l = 0;
        fresh = 0;
    }
    if (name_char(k) && l < sizeof(name) - 1) {
        if (k >= 'a' && k <= 'z')
            k -= 32;
        name[l] = (char)k;
        name[l + 1] = 0;
        redraw_field();
        if (cur != NOCUR) {                     /* the name, not the row */
            cur = NOCUR;
            redraw_list();
        }
    }
    return FP_NONE;
}

static uint8_t click(void)
{
    int16_t x = EV.x, y = EV.y;
    uint8_t i, m = rows();

    if (y >= LIST_Y && y < LIST_Y + LIST_H) {
        if (x < LW) {
            i = (uint8_t)(top + (y - LIST_Y) / ROW_H);
            if (i >= m)
                return FP_NONE;
            if (EV.dbl && i == cur)
                return activate(i);
            pick(i);
        } else if (m > ROWS) {
            /* the scroll bar: a page up or down */
            if (y - LIST_Y < thumb(m))
                top = top > ROWS ? (uint8_t)(top - ROWS) : 0;
            else
                top = top + 2 * ROWS < m ? (uint8_t)(top + ROWS) : (uint8_t)(m - ROWS);
            redraw_list();
        }
        return FP_NONE;
    }
    if (y >= BTN_Y)
        for (i = 0; i < 3; i++)
            if (x >= btn_x[i] && x < btn_x[i] + btn_w[i]) {
                if (i == 0)
                    drive();
                else if (i == 1)
                    return FP_CANCEL;
                else
                    return accept();
            }
    return FP_NONE;
}

/* ------------------------------------------------------------------------ */

uint8_t fp_open(uint8_t md, const char *title, const char *dir, const char *nm,
                void *buf, uint16_t size)
{
    uint16_t k = size / (sizeof(dentry_t) + 1);
    if (fp_win != WIN_NONE)
        return 1;
    maxe = k > 255 ? 255 : (uint8_t)k;
    ent = (dentry_t *)buf;
    idx = (uint8_t *)buf + maxe * sizeof(dentry_t);
    mode = md;
    strcpy(folder, dir);
    strcpy(name, nm);
    fresh = 1;
    fp_win = d_win_open((512 - WIN_W(CW)) / 2, 36, WIN_W(CW), WIN_H(CH), title);
    if (fp_win == WIN_NONE)
        return 0;
    read(name);
    redraw(0, CH);
    return 1;
}

void fp_close(void)
{
    if (fp_win != WIN_NONE)
        d_win_close(fp_win);
    fp_win = WIN_NONE;
}

uint8_t fp_event(void)
{
    uint8_t r = FP_NONE;
    switch (EV.type) {
    case EV_DRAW:
        draw();
        break;
    case EV_KEY:
        r = key(EV.key);
        break;
    case EV_CLICK:
        r = click();
        break;
    case EV_CLOSE:
        fp_win = WIN_NONE;
        return FP_CANCEL;
    }
    if (r == FP_CANCEL)
        fp_close();
    return r;
}
