#ifndef GEODE_UI_H
#define GEODE_UI_H

#include "ui_data.h"

/*
 * The interface's drawing layer.
 *
 * Everything the player reads is drawn in software, from display lists:
 * short lists of rectangles, darkened "glass" panels, text, and icons. A
 * list for the 3D view is built by the game process every frame, published
 * with the frame, and drawn over the finished picture by the processes that
 * put the frame on the screen (parallel.c), before it gets there, so the
 * interface is composed with the picture and never tears or flickers against
 * it. The bar under the view belongs to the game process alone and is drawn
 * straight to the pixel framebuffer, with the same lists.
 *
 * Coordinates are framebuffer pixels (each is 2 x 2 on the display): the
 * view is 320 x VIEW_H with (0, 0) at its top left, and the screen surface
 * continues below it. Nothing here calls the operating system, so the host
 * harness draws the same lists to check the layouts.
 */

#define UI_CMDS 200
#define UI_TEXT_BYTES 3072

/* One drawing command. `arg` and `text` depend on `op` (ui.c). */
struct UiCmd {
  short x;
  short y;
  short w;
  short h;
  unsigned short color;             /* 0x0BGR */
  unsigned char op;
  unsigned char arg;
  unsigned short text;              /* offset of a string in the list's pool */
  unsigned short spare;
};

/* A display list: commands in drawing order and the strings they use. It
 * holds no pointers, so it can be copied between processes. */
struct UiList {
  int count;
  int text_used;
  unsigned anim;                    /* display frame counter, for things that twinkle */
  /* A number that whoever hands the list to ui_draw changes whenever the
   * list's commands or text do (and leaves alone when only `anim` does):
   * drawing keeps a record of the last list drawn, by this number. */
  unsigned stamp;
  struct UiCmd cmd[UI_CMDS];
  char text[UI_TEXT_BYTES];
};

/* Colors of the interface, 0x0BGR. */
#define UI_WHITE 0x0FFF
#define UI_TEXT 0x0EEE
#define UI_GREY 0x0AAA
#define UI_FAINT 0x0666
#define UI_BLACK 0x0000
#define UI_TEAL 0x0AC2              /* dioptase */
#define UI_GOLD 0x02DF
#define UI_GREEN 0x04D4
#define UI_RED 0x044F
#define UI_EDGE 0x0975              /* a panel's border */
#define UI_BAR 0x0211               /* the bar under the view */

/* How much ui_dim darkens. */
#define UI_DIM_HALF 1               /* half brightness */
#define UI_DIM_GLASS 2              /* a quarter, with a little blue: panels */
#define UI_DIM_WATER 3              /* half, shifted to blue: the view from under water */

/* ---- Building a list ---- */
/* Start filling `list`; the calls below append to it until the next
 * ui_begin. Commands past UI_CMDS, and text past the pool, are dropped. */
void ui_begin(struct UiList* list, unsigned anim);
/* Darken a rectangle of whatever is under it. Its sides move outward to
 * even pixels (ui.c says why). */
void ui_dim(int x, int y, int w, int h, int level);
void ui_fill(int x, int y, int w, int h, int color);
/* A one-pixel border just inside a rectangle. */
void ui_frame(int x, int y, int w, int h, int color);
/* A glass panel: darkened, with a border; widened like ui_dim. */
void ui_panel(int x, int y, int w, int h);
/* Text in the main font with a one-pixel shadow, its top left at (x, y).
 * Capitals are 7 pixels tall and a line 10. Returns the x just past it. */
int ui_text(int x, int y, char* text, int color);
/* The same at twice the size, for headings. */
int ui_heading(int x, int y, char* text, int color);
/* The same with a black outline instead of a shadow, for text that lies
 * straight on the view with no panel behind it. */
int ui_text_outlined(int x, int y, char* text, int color);
/* Text in the small font (capitals and digits, 5 pixels tall), no shadow. */
int ui_small(int x, int y, char* text, int color);
/* The small font, outlined. */
int ui_small_outlined(int x, int y, char* text, int color);
int ui_text_width(char* text);
int ui_small_width(char* text);
/* ui_text with its middle at `cx`. */
void ui_text_centered(int cx, int y, char* text, int color);
void ui_text_outlined_centered(int cx, int y, char* text, int color);
/* An icon (ICON_*, ui_data.h) with its top left at (x, y). */
void ui_icon(int x, int y, int icon);
/* A block type drawn as a little cube seen from above one corner,
 * UI_CUBE_W pixels wide and UI_CUBE_H tall, in its own textures. */
void ui_cube(int x, int y, int type);
#define UI_CUBE_W 18
#define UI_CUBE_H 19
/* Lettering built of beveled crystal blocks `size` pixels square, from the
 * main font's capitals: the logo. Some blocks glint as `anim` advances. */
void ui_blocks(int x, int y, char* text, int size);
int ui_blocks_width(char* text, int size);
/* A key cap with `label` in the small font. Returns the x just past it. */
int ui_keycap(int x, int y, char* label);
/* The symbol glyphs UI_GLYPH_* (ui_data.h) are codes 1 to 5: write them in
 * strings as hex escapes ("\x01"), which bcc reads; it does not read octal
 * ones. */

/* ---- Text ---- */
/* Append `text` to the string at `out`, or the decimal digits of `value`
 * padded with zeros to `digits` places. Each returns the string's new end,
 * where a 0 is kept, so calls chain. */
char* ui_put(char* out, char* text);
char* ui_put_number(char* out, int value, int digits);

/* Copy a list: only the commands and text in use. `stamp` is not copied. */
void ui_copy(struct UiList* to, struct UiList* from);
/* Whether two lists draw the same thing (`anim` and `stamp` aside). */
int ui_same(struct UiList* a, struct UiList* b);

/* ---- Drawing a list ---- */
#define UI_VIEW 0                   /* a picture of the view, set with ui_set_view */
#define UI_SCREEN 1                 /* the pixel framebuffer, set with ui_set_screen */
/* Where the UI_SCREEN surface is: `rows` rows of 320 pixels. g_ui_screen is
 * its first pixel (NULL until set), for code that draws there itself. */
void ui_set_screen(unsigned short* pixels, int rows);
extern unsigned short* g_ui_screen;
/* Where the UI_VIEW surface is: VIEW_H rows of 320 pixels, row 0 first.
 * Each process that draws on the view has its own (render_present fills
 * it), so each sets its own. */
void ui_set_view(unsigned short* pixels);
/* Set rows[y] to 1 for every view row y that `list` draws on (it may name a
 * row or two more). `rows` has VIEW_H entries. */
void ui_cover(struct UiList* list, unsigned char* rows);
/* Draw the part of `list` that falls in rows [y0, y1) of a surface. On the
 * view, rows are best asked for a whole group at a time (UI_GROUP_ROWS rows
 * from a multiple of that): what a list draws on a group is recorded, and
 * drawn again from the record for as long as the list's stamp stays the
 * same. */
void ui_draw(struct UiList* list, int surface, int y0, int y1);
#define UI_GROUP_ROWS 16
#define UI_GROUPS 13                /* VIEW_H / UI_GROUP_ROWS */

#endif
