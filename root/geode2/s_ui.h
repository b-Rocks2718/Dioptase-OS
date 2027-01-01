#ifndef S_UI_H
#define S_UI_H
#include "game.h"
#include "sand.h"
#include "s_icons.h"

/* What all pages of the sandbox are made of: panes of dark glass, places for things in them,
 * and one pointer that the mouse and the keys move alike. A page says in every tick where it
 * can be clicked (ui_target) and is told what has been. */

#define UI_PITCH 19                  /* from one place for a thing to the next */
#define UI_GOLD 0x7DF                /* what is chosen */
#define UI_PALE 0xEFF
#define UI_RED 0x46F
#define UI_REST 0x655                /* lines that only divide */

struct Ui {
  int x;                             /* the pointer */
  int y;
  int over;                          /* the target under it, or -1 */
  int left;                          /* clicked in this tick */
  int by_key;                        /* not with the mouse */
  int right;
  int held;                          /* ticks the left button has been down */
  int shift;
  int scroll;
  int key;                           /* a key that a page may use for itself, or 0 */
  int mouse;                         /* the mouse was used last, not the keys */
};
extern struct Ui ui;

/* A page opens: what was clicked before means nothing any more. The pointer is where the mouse
 * is, or with `keys` stays where the page puts it until the mouse moves. */
void ui_open(int keys);
/* The targets of this tick: begin anew, then one after the other, the lower ones first. */
void ui_clear(void);
void ui_target(int x, int y, int w, int h, int id);
/* Move the pointer and find out what happens. With `typing` letters belong to the page. */
void ui_look(struct Input* in, int typing);
/* Put the pointer on a target. */
void ui_go(int id);

void ui_pane(struct Frame* f, int x, int y, int w, int h);
void ui_cells(struct Frame* f, int x, int y, int columns, int rows);
/* A frame of one pixel around a rectangle, outside of it. */
void ui_frame(struct Frame* f, int x, int y, int w, int h, int colour);
void ui_sign(struct Frame* f, int icon, int x, int y, int fade);
int ui_sign_width(int icon);
int ui_sign_height(int icon);
/* A small number: returns where it ends. `red`: it is not enough. */
int ui_number(struct Frame* f, int n, int x, int y, int red);
int ui_number_width(int n);
/* A number in the letters of the text: how far to the right it goes. */
int ui_large(struct Frame* f, int n, int x, int y, int fade);
/* Darker, paler: a thing that is not to be had. */
void ui_thing(struct Frame* f, int item, int count, int x, int y, int fade);
/* The pointer and what hangs on it. Last of all. */
void ui_pointer(struct Frame* f, struct Stack* carried);

#endif
