#ifndef UI_H
#define UI_H
#include "frame.h"

/* What the display in flight (hud.c) and the pages (menu.c, pages.c) are drawn with: one set of colours, three faces, panes
 * of dark glass with cut corners, leaning bars. Everything becomes a command of the frame (struct Flat); more of them than
 * there is room for are dropped.
 *
 * Faces are named by the icon of their blank: ICON_SMALL (capitals 7 high, whole ASCII), ICON_HEAD (10), ICON_NAME (18,
 * leaning, for titles). All stand on a dark edge of their own and need no pane behind them. */

/* 0x0BGR. White and cyan are ours, orange-red is theirs, yellow is what is to be done, green is ready. */
#define UI_WHITE 0xFFF
#define UI_PALE 0xFED
#define UI_CYAN 0xFE6
#define UI_SOFT 0xDB8
#define UI_DULL 0x976
#define UI_RIM 0xB94
#define UI_FAINT 0x753
#define UI_FOE 0x36F
#define UI_GOAL 0x4DF
#define UI_READY 0x8F7
#define UI_DARK 0x210

/* An icon with its own colours, one that takes a colour, a box, a darker rectangle, a photograph. `fade` 0 all there .. 16
 * not at all; what is drawn with 0 is much cheaper. */
void hud_icon(struct Frame* f, int icon, int x, int y, int fade);
void hud_tinted(struct Frame* f, int icon, int x, int y, int colour, int fade);
void hud_box(struct Frame* f, int x, int y, int w, int h, int colour, int fade);
void hud_dim(struct Frame* f, int x, int y, int w, int h, int fade);
void hud_photo(struct Frame* f, int number, int x, int y, int large, int fade);

/* Words in one of the faces; colour 0: white. Returns where they end. */
int hud_text(struct Frame* f, int face, int x, int y, char* text, int colour, int fade);
int hud_width(int face, char* text);
/* The same round a middle, and up to a right edge. */
void ui_middle(struct Frame* f, int face, int x, int y, char* text, int colour, int fade);
void ui_right(struct Frame* f, int face, int x, int y, char* text, int colour, int fade);
/* A number up to a right edge. */
void ui_number(struct Frame* f, int face, int x, int y, int n, int colour, int fade);
/* Words in ICON_SMALL broken into lines of at most `wide` pixels, `high` apart; at most `most` letters of them (for words
 * that are being typed), 0: all. Breaks in the text are kept if `keep`. Returns the number of lines. */
int ui_words(struct Frame* f, int x, int y, int wide, int high, char* text, int most, int keep, int colour, int fade);
int ui_lines(int wide, char* text, int keep);

/* A pane of glass: GLASS_* of frame.h, a rim or 0. */
void ui_pane(struct Frame* f, int x, int y, int w, int h, int what, int rim);
/* The same as it unfolds from a line in its middle in UNFOLD_BEATS; 1 once it is open and may be written on. */
#define UNFOLD_BEATS 6
int ui_unfold(struct Frame* f, int x, int y, int w, int h, int what, int rim, int beats);
/* A leaning bar: `value` and what it was a moment ago, 0..256, a notch every `pitch` pixels (0: none). */
void ui_gauge(struct Frame* f, int x, int y, int w, int h, int value, int before, int ink, int pitch);

/* Append a number, or a time in beats as 1:23.45, or some words; each returns the end, where a 0 stands. */
char* number_text(char* to, int n);
char* time_text(char* to, int beats);
char* words_text(char* to, char* words);
/* Beats to 0..256 with a quick beginning and a soft end. */
int ui_ease(int beats, int whole);
/* A shown number on its way to the true one: a seventh of the rest with every beat. */
int ui_roll(int shown, int truth);
#endif
