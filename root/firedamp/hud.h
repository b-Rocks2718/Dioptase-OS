#ifndef FIREDAMP_HUD_H
#define FIREDAMP_HUD_H
#include "ui.h"

/* Text, bars and icons on the layer over the picture: 80 x 60 cells of 8 x 8
 * screen pixels, and sprites. What is written here appears with the next
 * hud_flush, all at once. Main process only. */

#define HUD_COLS 80
#define HUD_ROWS 60

/* Colours of a cell: red in the upper 3 bits, then 3 of green, 2 of blue. */
#define INK(r, g, b) ((r) << 5 | (g) << 2 | (b))
#define INK_TEXT 0xFE                /* warm white */
#define INK_DIM 0x92                 /* grey */
#define INK_DARK 0x49
#define INK_GOLD 0xF9
#define INK_FIRE 0xEC
#define INK_BAD 0xE5
#define INK_BLOOD 0xE4               /* what is left of a great one */
#define INK_LOST 0xDA                /* pale */

/* Room for what is written; -1 if there is none. */
int hud_init(void);

/* Take over the layer, with the font and icons of a file (data/ui); give it
 * back. */
void hud_open(struct Ui* ui);
void hud_close(void);

/* Take away all text and all icons. */
void hud_wipe(void);

/* Text from a cell on: letters are 1 cell wide and 2 high. In the text, ~ stands
 * for a space that is not drawn, so that what is there stays. */
void hud_text(int col, int row, int ink, char* s);
void hud_text_center(int row, int ink, char* s);
void hud_text_right(int col, int row, int ink, char* s);   /* ends before col */
int hud_length(char* s);

/* Text broken into lines of at most `cols` letters. Returns the number of lines;
 * with draw 0 it only counts them. shown is how many letters are to be seen. */
int hud_wrap(int col, int row, int cols, int ink, char* s, int draw, int shown);

/* A text in the middle of the screen, parted between sentences or else into lines
 * of about the same length, that ends above row foot; shown as for hud_wrap. The picture is darker behind it.
 * Returns where the next one above it would have its foot. */
int hud_caption(int foot, int cols, int ink, char* s, int shown);

/* Darken the picture behind a rectangle of cells. */
void hud_veil(int col, int row, int cols, int rows);

/* Black bars along the upper and the lower edge of the picture, so many screen pixels high, as in the cinema. What is
 * written after that is written over them. */
void hud_curtain(int high);

/* A bar one cell high and `long_` pixels long, of which `full` are filled; from there to `was`
 * it is pale: that has just been lost. */
void hud_bar(int col, int row, int long_, int full, int was, int ink);

/* A stroke that hangs from a bar of the row above, x pixels from where that begins. */
void hud_notch(int col, int row, int x, int ink);

/* A drop of light, 2 x 2 cells large, with its upper left corner at a cell. */
void hud_drop(int col, int row, int ink);

/* Show an icon with its upper left corner at a screen pixel; NULL takes it
 * away. There are 16 places, later ones in front. */
#define HUD_ICONS 16
void hud_icon(int place, struct Icon* icon, int x, int y);
struct Icon* hud_find(char* name);

/* The pixels of a place, for icons that move by themselves. */
volatile unsigned short* hud_pixels(int place);

/* Is this icon the one whose pixels are at a place? What has been painted over them since
 * stays there for as long as it is. */
int hud_holds(int place, struct Icon* icon);

/* A key of the keyboard with its middle at a screen pixel: an ivory cap with its letter, a word of up to five letters, or one
 * of the arrows < > ^ v; or a mouse, with its left button (, its right one ) or its wheel = marked; down: somebody presses it. One with a word takes two places. Several of them, parted by spaces, stand
 * beside each other; there `down` has a bit for each. Both return how many places they have taken. */
int hud_key(int place, char* name, int x, int y, int down);
int hud_keys(int place, char* names, int x, int y, int down);

/* Put on the screen what has changed. Once per picture. */
void hud_flush(void);

#endif
