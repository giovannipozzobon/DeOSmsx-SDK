/* pick.c -- the file chooser of the SDK (include/fpick.h) in use.
 *
 * A window with the file last chosen and its size. RETURN (or a click in
 * the window) opens the chooser on the folder of DEOS.COM; a double click
 * on a file, or Open, shows it here; D opens the file as a double click on
 * the desktop would (d_open). Q quits.
 *
 * MIT licence, see LICENSE.
 */
#include <string.h>
#include "deos.h"
#include "fpick.h"

const dxa_info_t dxa_info = { DXA_TEXT, "Pick" };

#define CW  260
#define CH  40

static uint8_t win;
static char path[80];
static char info[40];
static char buf[1024];          /* the chooser's entries: 48 of them */

static void choose(void)
{
    char home[80];
    d_home(home);
    if (!fp_open(FP_OPEN, "Pick a file", home, "", buf, sizeof(buf)))
        d_message("Pick", "No room for another window.");
}

/* the size of the file chosen, into info */
static void describe(void)
{
    char one, t[8];
    uint8_t n = 0;
    dfile_t f;
    uint32_t v;

    f.pos = 0;
    if (d_read(path, &one, 1, &f) == 0xFFFF) {
        strcpy(info, "It cannot be read.");
        return;
    }
    v = f.size;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    strcpy(info, "Size: ");
    while (n) {
        char c[2] = { t[--n], 0 };
        strcat(info, c);
    }
    strcat(info, " bytes. D opens it.");
}

void dxa_init(void)
{
    strcpy(info, "RETURN or a click: choose a file.");
    win = d_win_open(120, 60, WIN_W(CW), WIN_H(CH), "Pick");
    if (win == WIN_NONE)
        d_exit();
}

void dxa_event(void)
{
    if (fp_win != WIN_NONE && EV.win == fp_win) {
        if (fp_event() == FP_DONE) {
            strcpy(path, fp_path);
            describe();
            fp_close();
            d_win_redraw(win, 0, 0, 0, 0);
        }
        return;
    }
    switch (EV.type) {
    case EV_DRAW:                       /* the content is white already */
        d_style(TS_BOLD);
        d_text(EV.x + 6, EV.y + 6, path[0] ? path : "(no file yet)", C_BLACK);
        d_style(0);
        d_text(EV.x + 6, EV.y + 22, info, C_BLACK);
        break;
    case EV_CLICK:
        choose();
        break;
    case EV_KEY:
        if (EV.key == K_RETURN)
            choose();
        else if ((EV.key | 0x20) == 'd' && path[0])
            d_open(path);
        else if ((EV.key | 0x20) == 'q')
            d_exit();
        break;
    case EV_CLOSE:
        fp_close();
        break;
    }
}
