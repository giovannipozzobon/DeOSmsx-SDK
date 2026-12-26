/* form.c -- ready-made controls (d_ctl, API 14): a small form.
 *
 * A text field, two check boxes, two radio buttons, a list and three
 * buttons, all described in one table and handled by DeOSmsx: the
 * application only says what each button does. OK writes the values to
 * FORM.OUT next to DEOS.COM (d_home) and says so on the task bar.
 *
 *   TAB      the next field or list          RETURN   OK
 *   click    on a control                    Q        (outside the field) the end
 *
 * MIT licence, see LICENSE.
 */
#include <string.h>
#include "deos.h"

/* DXA_TEXT: SPACE and the cursor keys come as keys (for the field and the list) */
const dxa_info_t dxa_info = { DXA_TEXT, "Form" };

#define CW  232                 /* the content of the window */
#define CH  132

static uint8_t win = WIN_NONE;   /* d_ctl: any window until d_win_open returns */
static char name[21] = "MSX";

static const char *const fruit[] = {
    "Apple", "Banana", "Cherry", "Grape", "Lemon", "Mango", "Orange", "Pear", "Plum"
};

static void ok(dctl_t *c);
static void clear(dctl_t *c);
static void quit(dctl_t *c);

/* the table: type, flags, x, y, h, w, text, fn, val, top, max, group */
static dctl_t form[] = {
    { CT_LABEL,  CF_BOLD,    8,   7, 10,  40, "Name:",  0, 0, 0, 0, 0 },
    { CT_EDIT,   CF_FOCUS,  52,   4, 14, 172, name,     0, 3, 0, sizeof(name) - 1, 0 },
    { CT_CHECK,  0,          8,  24, 12,  70, "Bold",   0, 0, 0, 0, 0 },
    { CT_CHECK,  0,         84,  24, 12,  90, "Underline", 0, 1, 0, 0, 0 },
    { CT_RADIO,  0,          8,  40, 12,  70, "Small",  0, 1, 0, 0, 1 },
    { CT_RADIO,  0,         84,  40, 12,  70, "Large",  0, 0, 0, 0, 1 },
    { CT_LIST,   0,          8,  58, 52, 120, (const char *)fruit, 0, 0, 0, 9, 0 },
    { CT_BUTTON, 0,        140,  58, 14,  84, "Clear",  clear, 0, 0, 0, 0 },
    { CT_BUTTON, CF_OFF,   140,  76, 14,  84, "Help",   0, 0, 0, 0, 0 },
    { CT_BUTTON, CF_DEFAULT, 140, 112, 14, 40, "OK",    ok, 0, 0, 0, 0 },
    { CT_BUTTON, 0,        184, 112, 14,  40, "Quit",   quit, 0, 0, 0, 0 },
    { CT_END }
};
#define F_EDIT   1
#define F_BOLD   2
#define F_UNDER  3
#define F_SMALL  4
#define F_LARGE  5
#define F_LIST   6

static void ok(dctl_t *c)
{
    char path[96], out[64], *p;
    (void)c;
    p = out;
    strcpy(p, name);
    p += strlen(p);
    *p++ = ';';
    *p++ = (char)('0' + form[F_BOLD].val);
    *p++ = (char)('0' + form[F_UNDER].val);
    *p++ = form[F_LARGE].val ? 'L' : 'S';
    *p++ = ';';
    strcpy(p, form[F_LIST].val < 9 ? fruit[form[F_LIST].val] : "-");
    p += strlen(p);
    *p++ = '\r';
    *p++ = '\n';
    d_home(path);
    strcat(path, "FORM.OUT");
    d_toast(d_save(path, out, (uint16_t)(p - out)) ? "FORM.OUT not saved" : "Saved FORM.OUT");
}

static void clear(dctl_t *c)
{
    (void)c;
    name[0] = 0;
    form[F_EDIT].val = 0;
    form[F_BOLD].val = form[F_UNDER].val = 0;
    form[F_SMALL].val = 1;
    form[F_LARGE].val = 0;
    form[F_LIST].val = 0xFF;
    form[F_LIST].top = 0;
    d_win_redraw(win, 0, 0, 0, 0);
}

static void quit(dctl_t *c)
{
    (void)c;
    d_exit();
}

void dxa_init(void)
{
    win = d_win_open(60, 30, WIN_W(CW), WIN_H(CH), "Form");
    if (win == WIN_NONE)
        d_exit();
}

void dxa_event(void)
{
    dctl_t *c = d_ctl(win, form);       /* the controls first */
    if (c && c->fn)
        (*c->fn)(c);
    if (EV.type == EV_KEY && (EV.key == 'q' || EV.key == 'Q'))
        d_exit();                       /* a key the controls did not take */
}
