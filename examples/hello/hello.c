/* hello.c -- the smallest DeOSmsx application worth the name.
 *
 * A window with a greeting, a counter of clicks and the time. It shows the
 * event model: draw only on EV_DRAW, change the data on the other events
 * and ask for the redrawing with d_win_redraw.
 *
 *   click in the window    +1 (a double click: +10)
 *   SPACE or RETURN        +1         C   back to 0
 *   Q                      the end (or the close box, or CTRL+W)
 *
 * MIT licence, see LICENSE.
 */
#include <string.h>
#include "deos.h"

/* DXA_TEXT: SPACE and the cursor keys come as keys while the window is on top */
const dxa_info_t dxa_info = { DXA_TEXT, "Hello" };

#define CW  200                 /* the content of the window */
#define CH  64

static uint8_t win;
static uint16_t count;
static dt_t now;

/* "nnnnn" */
static void num(char *s, uint16_t v)
{
    char t[6];
    uint8_t n = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (n)
        *s++ = t[--n];
    *s = 0;
}

static void two(char *s, uint8_t v)
{
    s[0] = (char)('0' + v / 10);
    s[1] = (char)('0' + v % 10);
}

/* EV_DRAW: EV.x, EV.y is the top left corner of the content on the screen */
static void draw(void)
{
    int16_t x = EV.x, y = EV.y;
    char s[24];

    d_fill(x, y, CW, CH, C_WHITE);
    d_style(TS_BOLD);
    d_text(x + 8, y + 6, "Hello, DeOSmsx!", C_BLACK);
    d_style(0);
    d_icon(ICON_APP, x + CW - 40, y + 4);

    strcpy(s, "Clicks: ");
    num(s + 8, count);
    d_fill(x + 8, y + 24, 120, 10, C_ORANGE);
    d_text(x + 12, y + 25, s, C_BLACK);

    strcpy(s, "00:00:00");
    two(s, now.hour);
    two(s + 3, now.min);
    two(s + 6, now.sec);
    d_text(x + 8, y + 44, s, C_BLACK);
    d_hline(x, y + CH - 4, CW, C_DESK);
}

static void add(uint16_t n)
{
    count += n;
    d_win_redraw(win, 8, 24, 120, 10);         /* only the counter */
}

static void key(uint8_t k)
{
    switch (k) {
    case ' ':
    case K_RETURN:
        add(1);
        break;
    case 'c':
    case 'C':
        count = 0;
        add(0);
        break;
    case 'q':
    case 'Q':
        d_exit();
        break;
    }
}

void dxa_init(void)
{
    win = d_win_open(150, 60, WIN_W(CW), WIN_H(CH), "Hello");
    if (win == WIN_NONE) {
        d_exit();
        return;
    }
    d_time(&now);
    d_timer(win, 25);                          /* EV_TICK twice a second (PAL) */
}

void dxa_event(void)
{
    switch (EV.type) {
    case EV_DRAW:
        draw();
        break;
    case EV_CLICK:
        d_beep(SND_CLICK);
        add(EV.dbl ? 10 : 1);
        break;
    case EV_KEY:
        key(EV.key);
        break;
    case EV_TICK: {
        uint8_t sec = now.sec;
        d_time(&now);
        if (now.sec != sec)
            d_win_redraw(win, 8, 44, 80, 10);  /* only the time */
        break;
    }
    case EV_CLOSE:
        break;                                 /* nothing to save */
    }
}
