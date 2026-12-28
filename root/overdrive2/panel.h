#ifndef PANEL_H
#define PANEL_H
#include "hud.h"
#include "icons.h"

/* What the race's instruments (gp_hud.c) and the pages of the Grand Prix (gp_page.c) are drawn with, beyond the simple things
 * of hud.h: three faces that carry their own dark edge, leaning panes of glass, gauges, and the small arithmetic of things
 * that come and go.
 *
 * ICON_SPORT leans, capitals 11 high, small letters are capitals: names, numbers, rows. ICON_SPEED has only figures, 22 high.
 * ICON_NOTE is small and upright, whole ASCII: sentences. */

/* 0x0BGR. Amber is what is chosen and what is ours, green is good, red is a danger. */
#define INK_WHITE 0xFFF
#define INK_PALE 0xFEE
#define INK_SOFT 0xDBB
#define INK_DULL 0xA88
#define INK_AMBER 0x4CF
#define INK_GOLD 0x7EF
#define INK_GOOD 0x8F7
#define INK_BAD 0x45F
#define INK_COOL 0xFD8
#define GLASS_DUSK 0x311             /* the glass itself, */
#define GLASS_WARM 0x226             /* under what is chosen, */
#define GLASS_ALARM 0x116            /* and for a danger */

/* Words; each returns the end, or ends at a right edge, or stands round a middle. */
int ink_text(struct Frame* f, int face, int x, int y, char* text, int colour, int fade);
int ink_width(int face, char* text);
void ink_right(struct Frame* f, int face, int x, int y, char* text, int colour);
void ink_middle(struct Frame* f, int face, int x, int y, char* text, int colour);
void ink_number(struct Frame* f, int face, int x, int y, int n, int colour);

/* A pane whose sides lean (lean 1) or stand; `line`: the colour of its upper edge, 0 none. */
void pane_draw(struct Frame* f, int x, int y, int w, int h, int glass, int line, int lean);
/* The same as it opens from a line in its middle; 1 once it may be written on. */
#define OPENS 6
int pane_opens(struct Frame* f, int x, int y, int w, int h, int glass, int line, int lean, int since);
/* A bar of 0..256, and what it was a moment ago, with a notch every so many pixels. */
void gauge_draw(struct Frame* f, int x, int y, int w, int h, int value, int before, int colour, int notch);

/* The light behind the chosen row of a list: it glides there. `list` tells one list from another. Returns where it is. */
int row_light(struct Frame* f, int list, int x, int y, int w, int h, int glass, int line);
/* A name in ICON_SPORT that has to fit: its letters stand closer if it is wider than that. */
void ink_name(struct Frame* f, int x, int y, int wide, char* text, int colour);
/* Up to three lines of ICON_NOTE, broken to a width; how many there are. */
int ink_lines(struct Frame* f, int x, int y, int wide, char* text, int colour);
/* A figure before the eye: hundredths of a metre to the right, up and ahead, as large as `reach` hundredths, turned. */
struct FigureDraw* before_eye(struct Frame* f, int fig, int u, int v, int d, int reach, int yaw);

/* Text: a time as 1:23.45, a difference as +1.4, some words; each returns the end. */
char* time_text(char* to, int beats);
char* gap_text(char* to, int beats);
char* words_text(char* to, char* words);

/* Strips of paper in all colours that sail down, so many of them. */
void confetti_draw(struct Frame* f, int beats, int many);

/* 0..256 with a quick beginning and a soft end. */
int ease_in(int beats, int whole);
#endif
