/* fpick.h -- the file chooser of the SDK of DeOSmsx: a window of the
 * application where the user moves through the drives and folders and picks
 * a file to open, or a folder and a name to save as. It is C code compiled
 * into the application (src/fpick.c, about 3 KB of code), not part of
 * DeOSmsx: put in the application's folder a .c file with the one line
 * #include "fpick.c" (Note Pad: apps/notepad/fpick_np.c). The entries of the folder go in a buffer of the application,
 * 21 bytes each (a buffer of 2 KB: 97 entries; a folder that has more shows
 * the first ones), used only while the chooser is open.
 *
 *     fp_open(FP_SAVE, "Save as", folder, name, buf, size);  // the window
 *     ...
 *     void dxa_event(void) {
 *         if (EV.win == fp_win) {
 *             uint8_t r = fp_event();
 *             if (r == FP_DONE) { ... fp_path ...; fp_close(); }
 *             return;
 *         }
 *         ...
 *     }
 *
 * The chooser lists the folder (folders first, in bold, with a "\" after
 * them; ".." goes up), a field with the name and the buttons Drive, Cancel
 * and Open or Save. A click picks an entry, a double click opens a folder or
 * picks a file; the cursor keys move, RETURN opens the folder or takes the
 * name, typing writes the name. The application needs DXA_TEXT (SPACE and
 * the cursor keys as keys). FP_DONE leaves the window open: close it with
 * fp_close() when the file was right, or leave it open (after a message).
 */
#ifndef FPICK_H
#define FPICK_H
#include <stdint.h>

#define FP_OPEN     0           /* mode: a file that is there */
#define FP_SAVE     1           /* mode: a folder and any name */

#define FP_NONE     0           /* fp_event: nothing yet */
#define FP_DONE     1           /* fp_path is the file */
#define FP_CANCEL   2           /* Cancel, or the window was closed */

extern uint8_t fp_win;          /* the chooser's window, WIN_NONE = closed */
extern char fp_path[80];        /* FP_DONE: "A:\DIR\NAME.EXT" */
extern const char *fp_types;    /* 0: all the files; "DXL CSV": folders and only
                                   these (API 20, DeOSmsx 0.28.1), set before fp_open */

/* opens the chooser on folder ("A:\DIR\"), with name in the field (or ""),
   the entries in buf (size bytes): 0 = no window could be opened */
uint8_t fp_open(uint8_t mode, const char *title, const char *folder, const char *name,
                void *buf, uint16_t size);
/* every event of fp_win goes here */
uint8_t fp_event(void);
void fp_close(void);

#endif
